/*
 * mod-dungeon-bosses, Sunken Temple D6H: the hard mode Wake the Dreamer (the Shade of Eranikus, heroic only, human
 * only; handoff section 3.7), the package on D6's hooks (ShadeFight.h). Build spec
 * docs/dungeons/sunken-temple-rework.md "Hard mode" (S:1419-1465); the pure half and every number is
 * WakeTheDreamerLogic.h; the trigger is go_essence_font_wake.cpp (the instance arms, lights the loot bit at the pull
 * and writes SLOT_HM_SHADE at the kill).
 *
 *   OnEngage   his health 400,000 (a wipe restores the old body), 20 s clouds; every other heroic value is D6's.
 *   OnUpdate   the brood waves on the fight's clock (30 / 75 / 120 / 165 s, with his sleeps and after them) from the
 *              west opening, each with "Come, my children!"; stage 2 at 40%: no clouds rise, he no longer sleeps, the
 *              solid body (CDI 2717 at 0.8), his yell, and the holds (P4): the bed givers held at 20% until 14 s
 *              before the next Nightmare (HoldEntry::Attacks on a BeatClock fed from NextNightmareAtMs).
 *   OnAddDied  stage 2: every dead whelp, personal Nightmare or brood add in the room leaves a one-sleeper bed for 15 s
 *              (AddCloud with TAG_HM_BED: the next Waking Nightmare's Soak covers it like any cloud and posts 1530; a
 *              bed raised during the Nightmare's bar gets its own Soak when it arms in time).
 *   OnEnd      the body and look back, his health on a wipe, the armor cut off the players, the summary (rule 156).
 *
 * The brood (302175-302177) runs its own AI; every shape is the boss's (the registry owner) and tracked by D6:
 *   Wyrmkin    Lull, a 2.5 s kickable bar every 12 s (the interrupt list, priority 3); landed, a random player sleeps
 *              2 s (D6's PutToSleep: Restless after); a Lull that would shelter its target from a Nightmare waits
 *              until a tick after the landing (LullStartAt). Tag 1531.
 *   Wanderer   walks (5 yd/s) to the nearest cloud and drinks it (D6's RemoveCloud), then the next. Tag 1533.
 *   Scalebane  Cleave every 8 s: a 2 s warned 90 degree 8 yd Frontal on its tank, 50% Weakened (tag 1532); landed,
 *              its tank's armor -8% a stack (ceiling 5, logged).
 *
 * Every firing logs "sunken-temple-build shade <mechanic> hp=<pct> t=<s> ..." through D6's Log (mechanics "hm-...").
 * `.dbtest sunk shadehm info|state|wave|stage2|bed|font`.
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The brood's looks are the stock Nightmare Wyrmkin 5280, Nightmare
 * Wanderer 5283 and Nightmare Scalebane 5277 (displays only).
 */

#include "BossMechanics.h"
#include "Chat.h"
#include "Containers.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "ShadeFight.h"
#include "ShadeOfEranikusLogic.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "WakeTheDreamerLogic.h"
#include <algorithm>
#include <cmath>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using namespace WakeTheDreamer;
using BossMechanics::MechanicRef;
using ShadeRework::ShadeFight;

class WakeTheDreamerPackageImpl;

namespace
{
    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    // The exact body health of a hard mode unit (the Maraudon theradras_hard_mode.cpp precedent).
    void SetBodyHealth(Creature* creature, uint32 health)
    {
        if (!creature || !health || !creature->IsAlive())
            return;
        creature->SetCreateHealth(health);
        creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
        creature->UpdateMaxHealth();
        creature->SetHealth(creature->GetMaxHealth());
    }

    void LogUnit(char const* mechanic, std::string const& detail)
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    bool InsideRoom(WorldObject const* unit)
    {
        return unit && ArenaFor(kSlot).Contains({ unit->GetPositionX(), unit->GetPositionY() },
            unit->GetPositionZ());
    }

    char const* BroodName(uint32 entry)
    {
        switch (entry)
        {
            case NPC_HM_WYRMKIN: return "wyrmkin";
            case NPC_HM_WANDERER: return "wanderer";
            case NPC_HM_SCALEBANE: return "scalebane";
            case ShadeOfEranikus::NPC_SH_WHELP: return "whelp";
            case ShadeOfEranikus::NPC_SH_NIGHTMARE: return "nightmare";
            default: return "add";
        }
    }

    std::mutex& PackagesLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::unordered_map<Map const*, WakeTheDreamerPackageImpl*>& Packages()
    {
        static std::unordered_map<Map const*, WakeTheDreamerPackageImpl*> packages;
        return packages;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The package
// ---------------------------------------------------------------------------------------------------------------------

class WakeTheDreamerPackageImpl final : public ShadeRework::WakeTheDreamerPackage
{
public:
    explicit WakeTheDreamerPackageImpl(ShadeFight& fight) : _map(fight.Boss() ? fight.Boss()->GetMap() : nullptr)
    {
        std::lock_guard<std::mutex> guard(PackagesLock());
        if (_map)
            Packages()[_map] = this;
    }

    ~WakeTheDreamerPackageImpl() override
    {
        std::lock_guard<std::mutex> guard(PackagesLock());
        auto it = Packages().find(_map);
        if (it != Packages().end() && it->second == this)
            Packages().erase(it);
    }

    // The package on `map` (nullptr between pulls): the brood's AIs and `.dbtest` (the map's own thread).
    static WakeTheDreamerPackageImpl* On(Map const* map)
    {
        std::lock_guard<std::mutex> guard(PackagesLock());
        auto it = Packages().find(map);
        return it == Packages().end() ? nullptr : it->second;
    }

    // ---- WakeTheDreamerPackage -------------------------------------------------------------------------------------

    void OnEngage(ShadeFight& fight) override
    {
        Creature* boss = fight.Boss();
        if (!boss || !fight.Heroic())
        {
            // The pull is heroic only (ShadeHardModeCheck); a normal pull reaching here is the instance's bug.
            _inert = true;
            fight.Log("hm-inert", "not heroic: the plain fight runs");
            return;
        }
        _baseHealth = boss->GetCreateHealth();
        SetBodyHealth(boss, Tune::kHealth);
        fight.SetCloudLifeMs(Tune::kCloudLifeMs);
        fight.Log("hm-engage", Acore::StringFormat("health={} base={} cloud-life={}ms stage2-at={:.0f}% "
            "waves={}/{}/{}/{}s hold={:.0f}%/{}ms players={}", boss->GetMaxHealth(), _baseHealth, Tune::kCloudLifeMs,
            Tune::kStage2Pct, WaveAt(0) / 1000, WaveAt(1) / 1000, WaveAt(2) / 1000, WaveAt(3) / 1000, Tune::kHoldPct,
            Tune::kHoldReleaseMs, fight.FightPlayers().size()));
    }

    void OnUpdate(ShadeFight& fight, uint32 /*diff*/) override
    {
        if (_inert)
            return;
        Creature* boss = fight.Boss();
        if (!boss || !boss->IsInWorld() || !boss->IsAlive())
            return;
        uint64 const now = fight.ClockMs();
        while (_wave < Tune::kWaveCount && now >= WaveAt(_wave))
            SummonWave(fight, "clock");
        if (Stage2Due(_stage2, boss->GetHealthPct()))
            EnterStage2(fight, "health");
        if (_stage2)
            UpdateHolds(fight, now);
    }

    void OnEnd(ShadeFight& fight, bool won) override
    {
        Creature* boss = fight.Boss();
        if (boss && boss->IsInWorld())
        {
            if (_stage2)
            {
                boss->RestoreDisplayId();
                if (boss->IsAlive() && !boss->HasAura(ShadeOfEranikus::SPELL_STOCK_PASSIVE_VISUAL))
                    boss->CastSpell(boss, ShadeOfEranikus::SPELL_STOCK_PASSIVE_VISUAL, true);
            }
            if (!won && _baseHealth)
                SetBodyHealth(boss, _baseHealth);
            boss->GetMap()->DoForAllPlayers([](Player* player)
            {
                player->RemoveAurasDueToSpell(SPELL_HM_SUNDER);
            });
        }
        _clock.Clear();
        if (!_inert && boss)
            LogSummary(boss, kKey, Acore::StringFormat("won={} {}", won ? 1 : 0, Describe()));
    }

    void OnNightmareCast(ShadeFight& fight, uint32 k, uint64 landsAtMs) override
    {
        if (_inert || !_stage2)
            return;
        uint32 beds = 0;
        for (ShadeFight::CloudView const& c : fight.Clouds())
            if (c.expiresAtMs >= landsAtMs + ShadeOfEranikus::Tune::kCloudAliveMarginMs)
                ++beds;
        fight.Log("hm-beds-at-cast", Acore::StringFormat("nightmare={} beds={} players={} tag={}", k, beds,
            fight.FightPlayers().size(), uint32(TAG_HM_BED)));
    }

    void OnNightmareLanded(ShadeFight& fight, uint32 k, std::vector<ObjectGuid> const& sleepers) override
    {
        if (_inert)
            return;
        if (_stage2)
        {
            uint32 unused = 0;
            for (ShadeFight::CloudView const& c : fight.Clouds())
                if (c.sleeper.IsEmpty())
                    ++unused;
            _bedsUnused += unused;
            fight.Log("hm-beds", Acore::StringFormat("nightmare={} sleepers={} unused={} tag={}", k, sleepers.size(),
                unused, uint32(TAG_HM_BED)));
        }
        LogStanding(fight, "nightmare");
    }

    void OnAddDied(ShadeFight& fight, Creature* add, Unit* killer) override
    {
        if (_inert || !add)
            return;
        uint32 const entry = add->GetEntry();
        if (IsBrood(entry))
        {
            ++_broodKilled;
            _brood.erase(std::remove(_brood.begin(), _brood.end(), add->GetGUID()), _brood.end());
            fight.Log("hm-brood-killed", Acore::StringFormat("add={} killer={} stage={}", BroodName(entry),
                killer ? killer->GetName() : "none", _stage2 ? 2 : 1));
        }
        if (!BedWanted(_stage2, entry, InsideRoom(add)))
            return;
        uint64 const now = fight.ClockMs();
        uint64 const next = fight.NextNightmareAtMs();
        Position const at(add->GetPositionX(), add->GetPositionY(), add->GetPositionZ(), 0.f);
        uint32 const id = fight.AddCloud(at, Tune::kBedLifeMs, Tune::kBedArmMs, "bed", TAG_HM_BED);
        if (!id)
        {
            fight.Log("hm-bed-refused", Acore::StringFormat("add={}", BroodName(entry)));
            return;
        }
        ++_beds;
        bool const shelters = BedShelters(now, next);
        if (shelters)
            ++_bedsSheltering;
        fight.Log("hm-bed", Acore::StringFormat("add={} id={} at=({:.1f}, {:.1f}) nightmare-in={}ms shelters={} tag={}",
            BroodName(entry), id, at.GetPositionX(), at.GetPositionY(), next > now ? next - now : 0, shelters ? 1 : 0,
            uint32(TAG_HM_BED)));
    }

    // Lull first (the overload), the brood's kill ranks (the spec's order: whelps, Wanderer, Wyrmkin, the Nightmares,
    // the Dreamwalker, then the Scalebane, all above him). Bots never fight the hard mode (rule 160); kept for the
    // GM's group checks.
    void DescribeExtra(ShadeFight& /*fight*/, BossMechanics::Descriptor& d) override
    {
        if (_inert)
            return;
        d.interrupts.emplace_back(NPC_HM_WYRMKIN, SPELL_HM_LULL_BAR, Tune::kLullKickPriority,
            std::chrono::milliseconds(Tune::kLullEveryMs));
        for (BossMechanics::TargetEntry& t : d.targets)
        {
            if (t.entry == ShadeOfEranikus::NPC_SH_WHELP)
                t.priority = 7;
            else if (t.entry == ShadeOfEranikus::NPC_SH_NIGHTMARE)
                t.priority = 4;
            else if (t.entry == ShadeOfEranikus::NPC_SH_DREAMWALKER)
                t.priority = 3;
        }
        d.targets.emplace_back(NPC_HM_WANDERER, int8(6), BossMechanics::Who::Dps);
        d.targets.emplace_back(NPC_HM_WYRMKIN, int8(5), BossMechanics::Who::Dps);
        d.targets.emplace_back(NPC_HM_SCALEBANE, int8(2), BossMechanics::Who::Dps);
    }

    std::string Describe() const override
    {
        return Acore::StringFormat("stage={} waves={}/{} brood={} brood-killed={} lulls={} lulls-landed={} "
            "lulls-kicked={} lulls-deferred={} drinks={} cleaves={} sunder-max={} beds={} beds-sheltering={} "
            "beds-unused={} holds-released={}", _stage2 ? 2 : 1, _wave, Tune::kWaveCount, _brood.size(), _broodKilled,
            _lulls, _lullsLanded, _lullsKicked, _lullsDeferred, _drinks, _cleaves, _sunderMax, _beds, _bedsSheltering,
            _bedsUnused, _holdsReleased);
    }

    // ---- the brood's counters (their AIs) ---------------------------------------------------------------------------

    void NoteLull() { ++_lulls; }
    void NoteLullLanded() { ++_lullsLanded; }
    void NoteLullKicked() { ++_lullsKicked; }
    void NoteLullDeferred() { ++_lullsDeferred; }
    void NoteDrink() { ++_drinks; }
    void NoteCleave(uint32 stacks)
    {
        ++_cleaves;
        _sunderMax = std::max(_sunderMax, stacks);
    }

    bool Inert() const { return _inert; }
    bool InStage2() const { return _stage2; }

    // ---- `.dbtest sunk shadehm` -------------------------------------------------------------------------------------

    bool ForceWave(ShadeFight& fight)
    {
        if (_inert || _wave >= Tune::kWaveCount)
            return false;
        SummonWave(fight, "gm");
        return true;
    }

    bool ForceStage2(ShadeFight& fight)
    {
        if (_inert || _stage2)
            return false;
        EnterStage2(fight, "gm");
        return true;
    }

private:
    void SummonWave(ShadeFight& fight, char const* why)
    {
        uint32 const k = _wave++;
        Creature* boss = fight.Boss();
        LogStanding(fight, "wave");
        WaveMix const mix = WaveOf(k);
        std::vector<uint32> entries;
        entries.insert(entries.end(), mix.scalebane, NPC_HM_SCALEBANE);
        entries.insert(entries.end(), mix.wyrmkin, NPC_HM_WYRMKIN);
        entries.insert(entries.end(), mix.wanderer, NPC_HM_WANDERER);
        float const facing = 1.5f * float(M_PI);       // into the room (-y)
        uint32 summoned = 0;
        for (uint32 i = 0; i < entries.size(); ++i)
        {
            Position const at(kShadeWestOpening.x + WaveOffsetYd(i), kShadeWestOpening.y, kShadeWestOpening.z, facing);
            Creature* add = fight.Summon(entries[i], at, 0, true);
            if (!add)
            {
                fight.Log("hm-brood-refused", Acore::StringFormat("wave={} add={}", k, BroodName(entries[i])));
                continue;
            }
            SetBodyHealth(add, BroodHealth(entries[i]));
            Mechanic::TrackUnit(boss, add);
            _brood.push_back(add->GetGUID());
            ++summoned;
        }
        if (boss && boss->IsAIEnabled)
            boss->AI()->Talk(YELL_HM_BROOD);
        fight.Log("hm-wave", Acore::StringFormat("wave={} why={} wyrmkin={} wanderer={} scalebane={} summoned={} "
            "health={} stage={} tag={}", k, why, mix.wyrmkin, mix.wanderer, mix.scalebane, summoned, WaveHealth(k),
            _stage2 ? 2 : 1, uint32(TAG_HM_HOLDS)));
    }

    void EnterStage2(ShadeFight& fight, char const* why)
    {
        _stage2 = true;
        Creature* boss = fight.Boss();
        fight.SetCloudRise(false);
        fight.SetDreamerSleeps(false);
        if (boss)
        {
            boss->RemoveAurasDueToSpell(ShadeOfEranikus::SPELL_STOCK_PASSIVE_VISUAL);
            boss->SetDisplayId(Visuals::kStage2BodyCdi, Visuals::kStage2BodyScale);
            if (boss->IsAIEnabled)
                boss->AI()->Talk(YELL_HM_STAGE2);
            BeatClockFeed(fight, fight.ClockMs());
            SunkenTempleRework::BeatClock const clock = _clock;
            Mechanic::EditDescriptor(boss, [clock](BossMechanics::Descriptor& d)
            {
                for (uint32 entry : kHeldEntries)
                    d.holds.push_back(BossMechanics::HoldEntry::Attacks(entry, 0, BossMechanics::Condition::AllOf({
                        BossMechanics::Condition::BelowPct(Tune::kHoldPct), clock.HeldUntilWithin(Tune::kHoldReleaseMs)
                    })));
            });
        }
        fight.Log("hm-stage2", Acore::StringFormat("why={} hp={:.0f}% body={} clouds-rise=0 dreamer-sleeps=0 "
            "next-nightmare={}s held={} tag={}", why, boss ? boss->GetHealthPct() : 0.f, Visuals::kStage2BodyCdi,
            fight.NextNightmareAtMs() / 1000, kHeldEntries.size(), uint32(TAG_HM_HOLDS)));
    }

    void BeatClockFeed(ShadeFight& fight, uint64 now)
    {
        uint64 const next = fight.NextNightmareAtMs();
        _clock.SetNextBeat(next > now ? uint32(next - now) : 0);
    }

    // The holds' beat follows the next Nightmare; the release and the hold logged once each per Nightmare.
    void UpdateHolds(ShadeFight& fight, uint64 now)
    {
        BeatClockFeed(fight, now);
        bool const open = _clock.DueWithin(Tune::kHoldReleaseMs);
        if (open == _holdOpen)
            return;
        _holdOpen = open;
        if (open)
            ++_holdsReleased;
        fight.Log(open ? "hm-holds-release" : "hm-holds-on", Acore::StringFormat("nightmare-in={}ms tag={}",
            _clock.MsToBeat(), uint32(TAG_HM_HOLDS)));
    }

    // Tag 1534: the brood still standing (at a wave and at each Nightmare's landing).
    void LogStanding(ShadeFight& fight, char const* when)
    {
        Creature* boss = fight.Boss();
        if (!boss)
            return;
        std::string names;
        uint32 standing = 0;
        for (ObjectGuid const& g : _brood)
            if (Creature* add = ObjectAccessor::GetCreature(*boss, g))
                if (add->IsAlive())
                {
                    ++standing;
                    names += Acore::StringFormat("{}{}:{:.0f}%", names.empty() ? "" : ",", BroodName(add->GetEntry()),
                        add->GetHealthPct());
                }
        if (standing)
            fight.Log("hm-brood-standing", Acore::StringFormat("at={} standing={} ({}) tag={}", when, standing, names,
                uint32(TAG_HM_BROOD)));
    }

    Map const* _map = nullptr;
    bool _inert = false;
    uint32 _baseHealth = 0;
    uint32 _wave = 0;
    bool _stage2 = false;
    std::vector<ObjectGuid> _brood;
    SunkenTempleRework::BeatClock _clock;
    bool _holdOpen = false;
    uint32 _holdsReleased = 0;
    uint32 _broodKilled = 0;
    uint32 _beds = 0;
    uint32 _bedsSheltering = 0;
    uint32 _bedsUnused = 0;
    uint32 _lulls = 0;
    uint32 _lullsLanded = 0;
    uint32 _lullsKicked = 0;
    uint32 _lullsDeferred = 0;
    uint32 _drinks = 0;
    uint32 _cleaves = 0;
    uint32 _sunderMax = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// The brood (302175-302177): their own AIs; rule 29 every tick; an orphan (no hard mode fight on the map) despawns.
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    constexpr DungeonKit::BarSpec kLullBar{ .spell = SPELL_HM_LULL_BAR, .tag = TAG_HM_LULL_BAR, .name = "lull",
        .kickable = true, .retryMs = 500 };

    enum BroodActions : int32
    {
        kActionArrived = 1,
        kActionStuck = 2,
    };
}

struct npc_shade_hm_brood_base : public ScriptedAI
{
    explicit npc_shade_hm_brood_base(Creature* creature) : ScriptedAI(creature)
    {
    }

protected:
    // The live hard mode fight, or nullptr (the orphan despawns once).
    ShadeFight* LiveFight()
    {
        ShadeFight* fight = ShadeRework::FindShadeFight(me->GetMap());
        if (fight && fight->HardMode() && fight->Boss())
            return fight;
        if (!_orphaned)
        {
            _orphaned = true;
            LogUnit("hm-brood-orphan", Acore::StringFormat("add={}", BroodName(me->GetEntry())));
            me->DespawnOrUnsummon();
        }
        return nullptr;
    }

    WakeTheDreamerPackageImpl* Package() const
    {
        return WakeTheDreamerPackageImpl::On(me->GetMap());
    }

    void ChaseVictim()
    {
        Unit* victim = me->GetVictim();
        if (victim && me->GetMotionMaster()->GetCurrentMovementGeneratorType() != CHASE_MOTION_TYPE)
            me->GetMotionMaster()->MoveChase(victim);
    }

    bool _orphaned = false;
};

// 302175 Nightmare Wyrmkin: Lull.
struct npc_shade_hm_wyrmkin_rework : public npc_shade_hm_brood_base
{
    explicit npc_shade_hm_wyrmkin_rework(Creature* creature) : npc_shade_hm_brood_base(creature)
    {
    }

    void Reset() override
    {
        _lullDue = 0;
        _deferLogged = false;
    }

    void JustDied(Unit* /*killer*/) override
    {
        _bars.Reset();
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29: every boss add, every tick, before UpdateVictim
        ShadeFight* fight = LiveFight();
        if (!fight)
            return;
        if (auto r = _bars.Check(me))       // every tick, before the gate (rule 86)
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        uint64 const now = fight->ClockMs();
        if (!_lullDue)
            _lullDue = now + Tune::kLullFirstMs;
        if (!_bars.Busy(me) && now >= _lullDue)
            Lull(*fight, now);
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

private:
    void Lull(ShadeFight& fight, uint64 now)
    {
        uint64 const start = LullStartAt(now, fight.NextNightmareAtMs());
        if (start > now)
        {
            _lullDue = start;
            if (!_deferLogged)
            {
                _deferLogged = true;
                if (WakeTheDreamerPackageImpl* p = Package())
                    p->NoteLullDeferred();
                fight.Log("hm-lull-deferred", Acore::StringFormat("by={}ms (it would shelter from the Nightmare)",
                    start - now));
            }
            return;
        }
        _deferLogged = false;
        if (_bars.Start(me, nullptr, kLullBar) != DungeonKit::BarStart::Started)
        {
            _lullDue = now + DungeonKit::BarLatch::RetryMs(kLullBar);
            return;
        }
        _lullDue = now + Tune::kLullEveryMs;
        Mechanic::NoteNextCastIn(me, SPELL_HM_LULL_BAR, Ms(Tune::kLullEveryMs));
        if (WakeTheDreamerPackageImpl* p = Package())
            p->NoteLull();
        fight.Log("hm-lull", Acore::StringFormat("cast={}ms next-nightmare-in={}ms", Tune::kLullCastMs,
            fight.NextNightmareAtMs() > now ? fight.NextNightmareAtMs() - now : 0));
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag != TAG_HM_LULL_BAR)
            return;
        ShadeFight* fight = ShadeRework::FindShadeFight(me->GetMap());
        WakeTheDreamerPackageImpl* package = Package();
        if (r.Landed())
        {
            if (!fight)
                return;
            std::vector<Player*> pool;
            for (Player* p : fight->FightPlayers())
                if (!fight->IsAsleep(p) && !p->HasAura(ShadeOfEranikus::SPELL_SH_RESTLESS))
                    pool.push_back(p);
            Player* target = pool.empty() ? nullptr : Acore::Containers::SelectRandomContainerElement(pool);
            bool const slept = target && fight->PutToSleep(target, "lull");
            if (slept && package)
                package->NoteLullLanded();
            fight->Log("hm-lull-landed", Acore::StringFormat("target={} slept={} pool={} tag={}",
                target ? target->GetName() : std::string("none"), slept ? 1 : 0, pool.size(), uint32(TAG_HM_LULL)));
        }
        else if (r.CountsAsKick())
        {
            if (package)
                package->NoteLullKicked();
            LogUnit("hm-lull-kicked", Acore::StringFormat("kicks={}", _bars.Kicks()));
        }
        else if (r.retryMs && fight)
            _lullDue = fight->ClockMs() + r.retryMs;
    }

    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    uint64 _lullDue = 0;
    bool _deferLogged = false;
};

// 302176 Nightmare Wanderer: walks to the nearest cloud and drinks it.
struct npc_shade_hm_wanderer_rework : public npc_shade_hm_brood_base
{
    explicit npc_shade_hm_wanderer_rework(Creature* creature) : npc_shade_hm_brood_base(creature)
    {
    }

    void Reset() override
    {
        _cloud = 0;
        _checkDue = 0;
        _pauseUntil = 0;
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        _walker.Stop(me);
        _cloud = 0;
        ScriptedAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* /*killer*/) override
    {
        _walker.Stop(me);
        _cloud = 0;
    }

    void DoAction(int32 action) override
    {
        if (action == kActionArrived)
            Drink();
        else if (action == kActionStuck)
        {
            _cloud = 0;
            _checkDue = 0;      // pick again at once
        }
    }

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29: every boss add, every tick, before UpdateVictim
        ShadeFight* fight = LiveFight();
        if (!fight)
            return;
        if (_walker.Active())
            _walker.Update(me, diff);
        if (!UpdateVictim())
            return;
        uint64 const now = fight->ClockMs();
        if (now >= _checkDue)
        {
            _checkDue = now + Tune::kWandererPickMs;
            Steer(*fight, now);
        }
        if (!_walker.Active())
            DoMeleeAttackIfReady();
    }

private:
    static bool Has(std::vector<ShadeFight::CloudView> const& clouds, uint32 id)
    {
        return std::any_of(clouds.begin(), clouds.end(), [id](ShadeFight::CloudView const& c) { return c.id == id; });
    }

    void Steer(ShadeFight& fight, uint64 now)
    {
        std::vector<ShadeFight::CloudView> const clouds = fight.Clouds();
        if (_walker.Active())
        {
            if (Has(clouds, _cloud))
                return;
            _walker.Stop(me);       // its cloud went (expired, its sleeper woke, or drunk): pick again
            _cloud = 0;
        }
        if (now < _pauseUntil)
            return;
        ShadeFight::CloudView const* best = nullptr;
        for (ShadeFight::CloudView const& c : clouds)
            if (!best || me->GetExactDist2d(c.at) < me->GetExactDist2d(best->at))
                best = &c;
        if (!best)
        {
            ChaseVictim();
            return;
        }
        SunkenTempleShared::WalkSpec spec;
        spec.speed = Tune::kWandererSpeed;
        spec.reach = Tune::kWandererReachYd;
        spec.onArrive = [](Creature* walker, WorldObject* /*target*/)
        {
            if (walker && walker->IsAIEnabled)
                walker->AI()->DoAction(kActionArrived);
        };
        spec.onStuck = [](Creature* walker)
        {
            if (walker && walker->IsAIEnabled)
                walker->AI()->DoAction(kActionStuck);
        };
        if (!_walker.StartAt(me, best->at, std::move(spec)))
            return;
        _cloud = best->id;
        fight.Log("hm-wanderer-walk", Acore::StringFormat("cloud={} dist={:.1f} sleeper={}", best->id,
            me->GetExactDist2d(best->at), best->sleeper.IsEmpty() ? 0 : 1));
    }

    void Drink()
    {
        uint32 const id = _cloud;
        _cloud = 0;
        ShadeFight* fight = ShadeRework::FindShadeFight(me->GetMap());
        if (!fight || !id || !me->IsAlive())
            return;
        std::vector<ShadeFight::CloudView> const clouds = fight->Clouds();
        if (!Has(clouds, id))
        {
            _checkDue = 0;
            return;
        }
        fight->RemoveCloud(id, "wanderer");
        DoCastSelf(SPELL_HM_DRINK_LOOK, true);
        _pauseUntil = fight->ClockMs() + Tune::kDrinkPauseMs;
        _checkDue = 0;
        if (WakeTheDreamerPackageImpl* p = Package())
            p->NoteDrink();
        fight->Log("hm-wanderer-drink", Acore::StringFormat("cloud={} left={} tag={}", id, clouds.size() - 1,
            uint32(TAG_HM_WANDERER)));
    }

    SunkenTempleShared::Walker _walker;
    uint32 _cloud = 0;
    uint64 _checkDue = 0;
    uint64 _pauseUntil = 0;
};

// 302177 Nightmare Scalebane: Cleave (a Frontal on its tank) and the armor cut.
struct npc_shade_hm_scalebane_rework : public npc_shade_hm_brood_base
{
    explicit npc_shade_hm_scalebane_rework(Creature* creature) : npc_shade_hm_brood_base(creature)
    {
    }

    void Reset() override
    {
        _cleaveDue = 0;
        _cleaveLandAt = 0;
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29: every boss add, every tick, before UpdateVictim
        ShadeFight* fight = LiveFight();
        if (!fight)
            return;
        if (!UpdateVictim())
            return;
        uint64 const now = fight->ClockMs();
        if (!_cleaveDue)
            _cleaveDue = now + Tune::kCleaveFirstMs;
        if (_cleaveLandAt && now >= _cleaveLandAt)
            LandCleave(*fight);
        if (!_cleaveLandAt && now >= _cleaveDue)
            StartCleave(*fight, now);
        DoMeleeAttackIfReady();
    }

private:
    void StartCleave(ShadeFight& fight, uint64 now)
    {
        MechanicRef cone = Mechanic::Cone(fight.Boss(), me, Tune::kCleaveArcDeg, Tune::kCleaveLengthYd,
            Ms(Tune::kCleaveWarnMs), BossMechanics::TankExempt::Yes);
        if (cone.IsValid())
        {
            cone.Damage(Tune::kCleavePct).Weakened().School(SPELL_SCHOOL_NORMAL).Spell(SPELL_HM_CLEAVE)
                .Within(FloorBounds(kSlot)).Tag(TAG_HM_CLEAVE);
            fight.Track(cone.Handle());
        }
        _cleaveLandAt = now + Tune::kCleaveWarnMs;
        _cleaveDue = now + Tune::kCleaveEveryMs;
        Unit* tank = me->GetVictim();
        fight.Log("hm-cleave", Acore::StringFormat("tank={} zone={} pct={:.0f} tag={}", tank ? tank->GetName()
            : std::string("none"), cone.IsValid() ? 1 : 0, Tune::kCleavePct, uint32(TAG_HM_CLEAVE)));
    }

    void LandCleave(ShadeFight& fight)
    {
        _cleaveLandAt = 0;
        DoCastSelf(SPELL_HM_CLEAVE_LOOK, true);
        Unit* tank = me->GetVictim();
        if (!tank || !tank->IsAlive() || !tank->IsPlayer())
            return;
        uint32 const before = DungeonKit::Stacks(tank, SPELL_HM_SUNDER);
        uint32 const want = SunderAfter(before);
        if (want > before)
            DungeonKit::AddStacks(tank, SPELL_HM_SUNDER, int32(want - before), me, Tune::kSunderMaxStacks);
        else if (Aura* aura = tank->GetAura(SPELL_HM_SUNDER))
            aura->RefreshDuration();
        uint32 const now = DungeonKit::Stacks(tank, SPELL_HM_SUNDER);
        if (WakeTheDreamerPackageImpl* p = Package())
            p->NoteCleave(now);
        fight.Log("hm-sunder", Acore::StringFormat("tank={} stacks={} armor=-{}% {}ms", tank->GetName(), now,
            SunderArmorPct(now), Tune::kSunderMs));
        if (now >= Tune::kSunderMaxStacks && !_ceilingLogged)
        {
            _ceilingLogged = true;
            fight.Log("hm-sunder-ceiling", Acore::StringFormat("stacks={} (RB-121 ceiling; no more stacks)", now));
        }
    }

    uint64 _cleaveDue = 0;
    uint64 _cleaveLandAt = 0;
    bool _ceilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk shadehm <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    // The hard mode pull on the GM's map: the fight and the package, or an error line.
    bool LivePackage(ChatHandler* handler, ShadeFight*& fight, WakeTheDreamerPackageImpl*& package)
    {
        Player* gm = handler->GetPlayer();
        fight = gm ? ShadeRework::FindShadeFight(gm->GetMap()) : nullptr;
        package = gm ? WakeTheDreamerPackageImpl::On(gm->GetMap()) : nullptr;
        if (fight && fight->HardMode() && package && !package->Inert())
            return true;
        handler->SendErrorMessage("{}", "No Wake the Dreamer pull is running here (arm it at the Essence Font or "
            "with `.dbtest sunk shade hardmode arm`, then pull the Shade on heroic).");
        return false;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return SunkenTempleTest::ShowBossInfo(handler, WakeTheDreamer::kEntry, WakeTheDreamer::kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = SunkenTempleTest::GmInstance(handler);
        if (!instance)
            return false;
        SunkenTempleTest::PrintRunState(handler, instance);
        ShadeRework::ShadeFight* fight = ShadeRework::FindShadeFight(handler->GetPlayer()->GetMap());
        handler->PSendSysMessage("package registered {}; fight live {}; hard mode pull {}",
            ShadeRework::WakeTheDreamerRegistered() ? 1 : 0, fight ? 1 : 0, fight && fight->HardMode() ? 1 : 0);
        if (WakeTheDreamerPackageImpl* package = WakeTheDreamerPackageImpl::On(handler->GetPlayer()->GetMap()))
            handler->PSendSysMessage("Wake the Dreamer: {}", package->Describe());
        return true;
    }

    bool HandleWave(ChatHandler* handler)
    {
        ShadeFight* fight = nullptr;
        WakeTheDreamerPackageImpl* package = nullptr;
        if (!LivePackage(handler, fight, package))
            return false;
        if (!package->ForceWave(*fight))
        {
            handler->SendErrorMessage("{}", "All four brood waves have come.");
            return false;
        }
        handler->PSendSysMessage("Wake the Dreamer: the next brood wave now (from the west opening).");
        return true;
    }

    bool HandleStage2(ChatHandler* handler)
    {
        ShadeFight* fight = nullptr;
        WakeTheDreamerPackageImpl* package = nullptr;
        if (!LivePackage(handler, fight, package))
            return false;
        if (!package->ForceStage2(*fight))
        {
            handler->SendErrorMessage("{}", "He is already awake (stage 2).");
            return false;
        }
        handler->PSendSysMessage("Wake the Dreamer: stage 2 now (no clouds rise, no sleeps, the beds and the holds).");
        return true;
    }

    bool HandleBed(ChatHandler* handler)
    {
        ShadeFight* fight = nullptr;
        WakeTheDreamerPackageImpl* package = nullptr;
        if (!LivePackage(handler, fight, package))
            return false;
        Player* gm = handler->GetPlayer();
        uint32 const id = fight->AddCloud(gm->GetPosition(), Tune::kBedLifeMs, Tune::kBedArmMs, "gm-bed",
            TAG_HM_BED);
        if (!id)
        {
            handler->SendErrorMessage("{}", "The bed was refused.");
            return false;
        }
        handler->PSendSysMessage("Wake the Dreamer: a 15 s one-sleeper bed at your feet (cloud {}).", id);
        return true;
    }

    bool HandleFont(ChatHandler* handler)
    {
        InstanceScript* instance = SunkenTempleTest::GmInstance(handler);
        if (!instance)
            return false;
        ObjectGuid const armer = instance->GetGuidData(kGuidShadeHmArmer);
        handler->PSendSysMessage("Essence Font: open {} (the option shows); armed {} (saved); armer {}; this pull hard "
            "mode {}; kill slot {} = {}", instance->GetData(DATA_SHADE_HM_OPEN), instance->GetData(DATA_SHADE_HM_ARMED),
            armer.IsEmpty() ? std::string("none") : armer.ToString(), instance->GetData(DATA_SHADE_HM_PULL),
            WakeTheDreamer::kKillSlot, uint32(instance->GetBossState(WakeTheDreamer::kKillSlot)));
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "wave",   HandleWave,   SEC_GAMEMASTER, Console::No },
            { "stage2", HandleStage2, SEC_GAMEMASTER, Console::No },
            { "bed",    HandleBed,    SEC_GAMEMASTER, Console::No },
            { "font",   HandleFont,   SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_shade_of_eranikus_hard_mode_rework()
{
    ShadeRework::RegisterWakeTheDreamer([](ShadeFight& fight)
    {
        return std::make_unique<WakeTheDreamerPackageImpl>(fight);
    });
    RegisterDungeonReworkCreatureAI(npc_shade_hm_wyrmkin_rework, SunkenTempleRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_shade_hm_wanderer_rework, SunkenTempleRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_shade_hm_scalebane_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(WakeTheDreamer::kKey, TestCommands());
}
