/*
 * mod-dungeon-bosses, Razorfen Kraul D4: Overlord Ramtusk (4420), the war chief whose strength is his banner, his two
 * Razorfen Spearhides (4438, spawns 87387 and 87388, bound in place by the S0 rev), the War Banner (301885, a
 * creature: s7 #11 A) and the heroic war band (Totemic 301886, Berserker 301887). Build spec
 * docs/dungeons/razorfen-kraul-rework.md "Overlord Ramtusk" (S:550-719, Build spec 690-719), rulings 17-19 and 35,
 * gap 6; handoff section 3.5 D4 digest, 3.6, 3.8, 3.9 drill row 5, section 10. Bound by apps/dbc-tools
 * source/npcs/razorfen_kraul/overlord_ramtusk.py; pure rules RamtuskLogic.h (tests/razorfen_kraul_ramtusk_test.cpp).
 *
 *   RT1 the War Banner: planted beside him at the pull (CleanSpot), after a failed Reclaim where he stands, and where
 *       a holder dies. Planted: the band deals 25% / 50% more (an aura on their melee, a multiplier on every percent)
 *       and regains 1% / 2% every 2 s. Taken by a 1 s click (humans: npc_spellclick_spells, the kit's ClickJobs) or a
 *       held 1 s Soak (bots; ruling 35: everyone may stand on it). Held: normal, the party deals 10% more; heroic, the
 *       cursed banner burns the holder 2% a second plus 1% per Mark of the Dead, and every hold leaves a Mark (no cap).
 *       A throw: a human cancels the held aura (right-click) and it goes to their selected friend within 30 yd, else
 *       the ranked pick (heroic fewest Marks, then not slowed, then farthest from him); the bots' Pass moves it
 *       (PassEntry::MovingAura, BM-R1's RankByStacks on heroic). A new holder cannot throw for 3 s.
 *   RT2 Reclaim: 12 s after a take and every 12 s while held (heroic with the Berserker dead: 9 s), a 3 s roar at the
 *       holder (must land) with the emote and War Cry (4% / 6% to everyone). As it lands: still holding, he takes the
 *       banner, charges them (RazorfenKraulKit::LaneCharge, no shape: "no lane to dodge"), 45% / 70% and Weakened, the
 *       stock "Victory!" yell, and plants it where he stands; passed, he charges them anyway and whiffs: Off Balance
 *       4 s (+20% taken) and "Hold still, thief!".
 *   RT3 Spear Throw: every 8 s from 8 s, one Spearhide in turn throws at the holder (planted: a random player): a 5 yd
 *       circle at their feet, 2 s, 30% / 50% and Weakened (tag 791). A dead Spearhide throws nothing (normal).
 *   RT4 Thunderclap: every 15 s from 8 s, a 2 s wind-up, 10 yd on him: 30% / 50%, Weakened and a 4 s slow (tag 792).
 *   RT5 heroic, the war band: Spearhide B (87388) is hidden and the Totemic stands there (Healing Wave, 2.5 s every
 *       10 s from 6 s, the lowest of the band 15%, kickable); the Berserker fixates the holder (DungeonKit::Chaser),
 *       30% a swing, 50% faster under half health; each pass sends him to the new holder.
 *   RT6 heroic, the fallen's jobs: the Spearhide dead, he throws an axe at the holder every 8 s (the same circle); the
 *       Totemic dead, he binds his wounds (2.5 s, 5% every 10 s, kickable); the Berserker dead, he frenzies (+30%
 *       attack speed, Reclaim every 9 s).
 *   Bots: the banner's Soak (tag 795), the Pass (deadline: the Reclaim cast; heroic also when the holder is under 50%),
 *   the spear circle and the clap are registry shapes; kill order normal Spearhides first, heroic Totemic, Spearhide,
 *   Berserker; interrupts heroic Healing Wave then the bandage; no dispels.
 *
 * Every firing logs one INFO line "razorfen-kraul-build ramtusk <mechanic> ... hp=<pct> t=<s>"; `.dbtest kraul ramtusk
 * info|state|plant|take|reclaim|spear|clap|band` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock SmartAI rows, Battle Shout 9128 and Thunderclap 15548,
 * and the Spearhides' Thorns Aura, Whirling Barrage and flee, are dropped by the S0 rev and replaced here).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitChase.h"
#include "DungeonKitDream.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicWeakened.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RamtuskLogic.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;
using namespace RazorfenKraulRamtusk;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "ramtusk";
    char constexpr kBandKey[] = "ramtusk-band";

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // The players on `owner`'s threat list (alive, in its map, no GM).
    std::vector<Player*> ThreatPlayers(Creature* owner)
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : owner->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(owner))
                out.push_back(player);
        }
        return out;
    }

    // The bars (rule 86: the kit's latch). Reclaim and Thunderclap must land (InterruptFlags 0, he is stun immune);
    // the heroic bandage and Healing Wave are the kicks.
    constexpr DungeonKit::BarSpec kReclaimBar{ .spell = SPELL_RT_RECLAIM, .tag = BAR_RT_RECLAIM, .name = "reclaim" };
    constexpr DungeonKit::BarSpec kClapBar{ .spell = SPELL_RT_CLAP_BAR, .tag = BAR_RT_CLAP, .name = "thunderclap" };
    constexpr DungeonKit::BarSpec kBandageBar{ .spell = SPELL_RT_BANDAGE, .tag = BAR_RT_BANDAGE, .name = "bandage",
        .kickable = true };
    constexpr DungeonKit::BarSpec kWaveBar{ .spell = SPELL_RT_HEALING_WAVE, .tag = BAR_RT_WAVE,
        .name = "healing-wave", .kickable = true };

    // A heal or hit of an exact amount (the DT spells ignore caster modifiers).
    void CastAmount(Unit* caster, Unit* target, uint32 spell, uint32 amount)
    {
        int32 const bp = int32(amount);
        caster->CastCustomSpell(target, spell, &bp, nullptr, nullptr, true);
    }
}

struct boss_overlord_ramtusk_rework;

// ---------------------------------------------------------------------------------------------------------------------
// The war band's shared calls into the boss
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    Creature* FindRamtusk(Creature const* near)
    {
        return near->FindNearestCreature(NPC_RAMTUSK, 120.f, true);
    }

    boss_overlord_ramtusk_rework* RamtuskAI(Creature* boss);

    // A band member pulled first brings him (and through him the rest) into the fight.
    void LinkPull(Creature* me, Unit* who)
    {
        Creature* boss = FindRamtusk(me);
        if (boss && !boss->IsEngaged() && who && boss->IsAIEnabled)
            boss->AI()->AttackStart(who);
    }
}

// Every add of his band (the Spearhides, the Totemic, the Berserker): rule 29's NoAssist every tick, before
// UpdateVictim, in one place.
struct RamtuskBandAI : public ScriptedAI
{
    explicit RamtuskBandAI(Creature* creature) : ScriptedAI(creature)
    {
    }

    void UpdateAI(uint32 diff) final
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29: every boss add, every tick, before UpdateVictim
        if (!BeforeVictim())
            return;
        if (!UpdateVictim())
            return;
        BandUpdate(diff);
    }

protected:
    // Out of combat too; false: stop this tick (the unit is going away).
    virtual bool BeforeVictim() { return true; }
    // In combat, after UpdateVictim.
    virtual void BandUpdate(uint32 diff) = 0;
};

// The Razorfen Spearhides (4438): plain melee; their spears are the boss's beat (RT3: he picks the thrower in turn and
// owns the circle, rule 2). Heroic: spawn B (87388) is hidden (the Totemic takes its spot).
struct npc_rfk_spearhide_rework : public RamtuskBandAI
{
    explicit npc_rfk_spearhide_rework(Creature* creature) : RamtuskBandAI(creature)
    {
    }

    void Reset() override
    {
        _checked = false;
    }

    void JustEngagedWith(Unit* who) override
    {
        LinkPull(me, who);
    }

    void JustDied(Unit* killer) override;

    bool BeforeVictim() override
    {
        if (_checked)
            return true;
        _checked = true;
        // RT5: heroic has one Spearhide; B stays down for the instance's life (H keeps its spawnMask normal-only; this
        // is the guard if a heroic spawn of it ever appears).
        if (IsHeroicMap(me) && me->GetSpawnId() == kSpearhideGuidB)
        {
            DungeonKit::LogMechanic(kLogDungeon, kBandKey, "spearhide-hidden", "spawn=87388 heroic");
            me->DespawnOrUnsummon(0ms, Seconds(7 * DAY));
            return false;
        }
        return true;
    }

    void BandUpdate(uint32 /*diff*/) override
    {
        DoMeleeAttackIfReady();
    }

private:
    bool _checked = false;
};

// RT5 heroic: the War band Totemic (301886): Healing Wave on the lowest of the band, kickable (its own latch).
struct npc_rfk_war_band_totemic_rework : public RamtuskBandAI
{
    explicit npc_rfk_war_band_totemic_rework(Creature* creature) : RamtuskBandAI(creature)
    {
    }

    void JustEngagedWith(Unit* who) override
    {
        _clockMs = 0;
        _waveDue = Tune::kWaveFirstMs;
        LinkPull(me, who);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        RamtuskBandAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* /*killer*/) override
    {
        _bars.Reset();
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void BandUpdate(uint32 diff) override;

    uint32 Waves() const { return _waves; }
    uint32 Kicks() const { return _kicks; }

private:
    void OnBarEnded(DungeonKit::BarResult const& r);

    DungeonKit::BarLatch _bars{ kLogDungeon, kBandKey };
    uint64 _clockMs = 0;
    uint64 _waveDue = 0;
    uint32 _waves = 0;
    uint32 _kicks = 0;
};

// RT5 heroic: the War band Berserker (301887): fixates the holder (DungeonKit::Chaser), a scripted swing of 30%, 50%
// faster under half health; with nobody holding the banner he fights his threat target. No plain melee (DamageModifier
// 0 in the DT: the swing is the hit).
struct npc_rfk_war_band_berserker_rework : public RamtuskBandAI
{
    explicit npc_rfk_war_band_berserker_rework(Creature* creature) : RamtuskBandAI(creature)
    {
    }

    void JustEngagedWith(Unit* who) override
    {
        _swingMs = 0;
        LinkPull(me, who);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Release();
        RamtuskBandAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* /*killer*/) override
    {
        Release();
    }

    void BandUpdate(uint32 diff) override;

    // From the boss on every holder change (empty: nobody holds it).
    void SetHolder(ObjectGuid holder);
    uint32 Swings() const { return _swings; }
    ObjectGuid Chasing() const { return _chase.Active() ? _chase.Target() : ObjectGuid::Empty; }

private:
    void Release()
    {
        _chase.Stop(me);
        if (Player* p = _marked.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _marked))
            p->RemoveAurasDueToSpell(SPELL_RT_FIXATE_LOOK, me->GetGUID());
        _marked.Clear();
    }

    DungeonKit::Chaser _chase;
    ObjectGuid _marked;
    uint32 _swingMs = 0;
    uint32 _swings = 0;
};

struct boss_overlord_ramtusk_rework : public BossAI
{
    enum class Banner : uint8
    {
        None,       // out of the fight
        Planted,    // standing: the band's bonuses, the click and the Soak
        Held,       // on a player's back
        Carried,    // in his hands, between a landed Reclaim and its charge's end
    };

    explicit boss_overlord_ramtusk_rework(Creature* creature)
        : BossAI(creature, BOSS_RAMTUSK), _arena(RamtuskArena(), LeashOptions(kKey)), _room(RamtuskArena()),
          _clean(BOSS_RAMTUSK)
    {
        // W23: the room's two open drops (NAVMESH, the east slope's lips) are never a plant spot.
        _clean.AddCircle(Position(2180.f, 1625.f, 80.f), 6.f);
        _clean.AddCircle(Position(2193.f, 1624.f, 80.f), 6.f);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        _Reset();
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup(true);  // a `.dbtest` firing out of combat may have left something behind (the band stays: pulled)
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_RAMTUSK;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Describe();
        Talk(YELL_RT_AGGRO);
        _spearDue = Tune::kSpearFirstMs;
        _clapDue = Tune::kClapFirstMs;
        Mechanic::NoteNextCastIn(me, SPELL_RT_CLAP_BAR, Ms(_clapDue));
        if (_heroic)
            EnsureBand();
        for (Creature* c : BandAlive())
            if (c != me && !c->IsEngaged())
                DoZoneInCombat(c);
        PlantBeside();
        OnBossPull(me, kKey);
        Log("engage", Acore::StringFormat("by={} heroic={} band={} at=({:.1f}, {:.1f}, {:.1f})",
            who ? who->GetName() : "none", _heroic ? 1 : 0, BandAlive().size() - 1, me->GetPositionX(),
            me->GetPositionY(), me->GetPositionZ()));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        // RB-26: his Spearhides leave the fight with him (the heroic summons go with Cleanup)
        for (uint32 guid : { kSpearhideGuidA, kSpearhideGuidB })
            if (Creature* c = Spearhide(guid))
                if (c->IsAlive() && c->IsEngaged() && c->IsAIEnabled)
                    c->AI()->EnterEvadeMode(why);
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        RespawnSpearhides();
    }

    void JustDied(Unit* killer) override
    {
        Talk(YELL_RT_DEATH);
        Log("death", Acore::StringFormat("takes={} passes={} throws={} reclaims={} hits={} whiffs={} spears={} "
            "claps={} marks={} killer={}", _takes, _passes, _throws, _reclaims, _hits, _whiffs, _spears, _claps,
            _marksGiven, killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    void JustSummoned(Creature* summon) override
    {
        switch (summon->GetEntry())
        {
            case NPC_BANNER:
                _bannerGuid = summon->GetGUID();
                summon->SetReactState(REACT_PASSIVE);
                return;
            case NPC_TOTEMIC:
            case NPC_BERSERKER:
                _band.Add(summon);      // W15: the band lives in the SummonSet only (Cleanup despawns it)
                if (me->IsEngaged())
                    DoZoneInCombat(summon);
                return;
            default:
                BossAI::JustSummoned(summon);
                return;
        }
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        _band.Remove(summon->GetGUID());
        if (summon->GetGUID() == _bannerGuid)
            _bannerGuid.Clear();
        BossAI::SummonedCreatureDespawn(summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        BossAI::SummonedCreatureDies(summon, killer);
        OnBandDeath(summon->GetEntry());
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        _charge.MovementInform(type, id);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!me->IsEngaged())
            IdleTick(diff);
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading

        if (auto r = _bars.Check(me))     // every tick, before the gate (rule 86)
            OnBarEnded(*r);
        _clicks.Update(me, diff);
        PollHolder();

        _burnMs += diff;
        if (_burnMs >= Tune::kBurnTickMs)
        {
            _burnMs = 0;
            Burn();
        }
        _pollMs += diff;
        if (_pollMs >= Tune::kPollMs)
        {
            _pollMs = 0;
            SyncBuffs();
        }
        _mendMs += diff;
        if (_mendMs >= Tune::kMendEveryMs)
        {
            _mendMs = 0;
            Mend();
        }

        if (_clockMs >= _spearDue)
            SpearBeat();

        if (_charge.Running())
        {
            RazorfenKraulKit::ChargeStep const step = _charge.Update(me, diff);
            if (step == RazorfenKraulKit::ChargeStep::Arrived || step == RazorfenKraulKit::ChargeStep::TimedOut)
                Arrive(step == RazorfenKraulKit::ChargeStep::TimedOut);
            return;     // no swing, no bar while he runs
        }

        if (_bars.Busy(me))
            return;
        if (_banner == Banner::Held && _clockMs >= _reclaimDue)
            StartReclaim();
        else if (_bandageDue && _clockMs >= _bandageDue)
            StartBandage();
        else if (_clockMs >= _clapDue)
            StartClap();
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // RT1 the War Banner
    // ----------------------------------------------------------------------------------------------------------------

    // The pull: beside him, on a clean floor spot.
    void PlantBeside()
    {
        float const angle = me->GetOrientation() + float(M_PI) / 2.f;
        Position const near(me->GetPositionX() + Tune::kPlantNearYd * std::cos(angle),
            me->GetPositionY() + Tune::kPlantNearYd * std::sin(angle), me->GetPositionZ(), me->GetOrientation());
        me->CastSpell(me, SPELL_RT_PLANT_LOOK, true);
        me->CastSpell(me, SPELL_RT_SHOUT_LOOK, true);
        Plant(near, "pull");
    }

    // Plants the banner at a clean floor spot near `at` (the spot itself when none is found), opens the click and the
    // bots' Soak, and turns the band's bonuses on.
    bool Plant(Position const& at, char const* why)
    {
        DespawnBanner();
        _clicks.Clear(me);
        std::optional<Position> spot = _clean.Pick(me, at, Tune::kPlantSearchYd);
        Position const where = spot ? *spot : at;
        Creature* banner = me->SummonCreature(NPC_BANNER, where, TEMPSUMMON_MANUAL_DESPAWN);
        _holder.Clear();
        _reclaimTarget.Clear();
        _banner = banner ? Banner::Planted : Banner::None;
        if (!banner)
        {
            Log("plant-failed", Acore::StringFormat("why={} at=({:.1f}, {:.1f})", why, where.GetPositionX(),
                where.GetPositionY()));
            return false;
        }
        OpenClick(banner);
        SyncBuffs();
        SyncBerserker();
        ++_plants;
        Log("plant", Acore::StringFormat("why={} n={} at=({:.1f}, {:.1f}, {:.1f}) clean={} pct={:.0f} tag={}", why,
            _plants, where.GetPositionX(), where.GetPositionY(), where.GetPositionZ(), spot ? 1 : 0,
            Tune::kPlantedDamagePct(_heroic), uint32(TAG_RT_RETAKE)));
        return true;
    }

    void OpenClick(Creature* banner)
    {
        DungeonKit::ClickJobSpec spec;
        spec.clickSpell = SPELL_RT_TEAR_OUT;
        spec.useRangeYd = Tune::kClickUseYd;
        spec.radius = Tune::kSoakYd;
        spec.dwell = Ms(Tune::kSoakDwellMs);
        // ruling 35: humans may stand on it too (the default carriers are bots only)
        spec.botCarriers = [](Creature* owner)
        {
            std::vector<ObjectGuid> out;
            for (Player* p : ThreatPlayers(owner))
                out.push_back(p->GetGUID());
            return out;
        };
        spec.color = BossMechanics::Color::Blue;
        spec.tag = TAG_RT_RETAKE;
        spec.onDone = [this](Player* taker, Creature* /*target*/)
        {
            TakeBanner(taker, "click");
        };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = "banner";
        uint32 const id = _clicks.Open(me, banner, std::move(spec));
        bool const named = id && _clicks.NameForBots(me, id);
        if (!named)
            Log("banner-job", Acore::StringFormat("open={} named=0 (the bots cannot take it)", id));
    }

    void DespawnBanner()
    {
        if (Creature* banner = _bannerGuid.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, _bannerGuid))
            banner->DespawnOrUnsummon();
        _bannerGuid.Clear();
    }

    // A take: the click or the Soak completed (or a GM's `take`).
    void TakeBanner(Player* taker, char const* how)
    {
        if (!CountsAsPlayer(taker) || _banner != Banner::Planted)
            return;
        _clicks.Clear(me);
        DespawnBanner();
        Give(taker);
        _reclaimDue = _clockMs + ReclaimEveryMs(_heroic, _berserkerDead);
        Mechanic::NoteNextCastIn(me, SPELL_RT_RECLAIM, Ms(_reclaimDue - _clockMs));
        ++_takes;
        Log("take", Acore::StringFormat("by={} how={} bot={} n={}", taker->GetName(), how,
            IsBotPlayer(taker) ? 1 : 0, _takes));
    }

    // The banner onto `p`'s back (the script's own moves: a take, a throw, a cancel too soon).
    void Give(Player* p)
    {
        p->AddAura(HeldSpell(_heroic), p);
        _holder = p->GetGUID();
        _heldSince = _clockMs;
        _banner = Banner::Held;
        SyncBuffs();
        SyncBerserker();
    }

    // Every tick: who holds it now (the bots' Pass moves the aura; a human's cancel drops it).
    void PollHolder()
    {
        if (_banner != Banner::Held)
            return;
        std::vector<Player*> const players = MapPlayers();
        std::vector<uint64> holders;
        for (Player* p : players)
            if (p->IsAlive() && p->HasAura(HeldSpell(_heroic)))
                holders.push_back(p->GetGUID().GetRawValue());
        Player* prev = _holder.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _holder);
        bool const inMap = prev && prev->IsInWorld() && prev->IsInMap(me);
        HolderStep const step = StepHolder(_holder.GetRawValue(), holders, prev && prev->IsAlive(), inMap);
        for (uint64 id : step.extra)
            if (Player* extra = ObjectAccessor::GetPlayer(*me, ObjectGuid(id)))
                extra->RemoveAurasDueToSpell(HeldSpell(_heroic));
        if (!step.extra.empty())
            Log("holder-extra", Acore::StringFormat("stripped={} (one banner)", step.extra.size()));

        switch (step.kind)
        {
            case HolderKind::None:
            case HolderKind::Same:
                return;
            case HolderKind::Taken:
            case HolderKind::Passed:
            {
                Player* now = ObjectAccessor::GetPlayer(*me, ObjectGuid(step.holder));
                if (step.kind == HolderKind::Passed)
                    EndHold(prev, "pass");
                _holder = ObjectGuid(step.holder);
                _heldSince = _clockMs;
                ++_passes;
                SyncBuffs();
                SyncBerserker();
                Log("pass", Acore::StringFormat("to={} from={} bot={} n={}", now ? now->GetName() : "?",
                    prev ? prev->GetName() : "none", now && IsBotPlayer(now) ? 1 : 0, _passes));
                return;
            }
            case HolderKind::Thrown:
                Throw(prev);
                return;
            case HolderKind::Died:
            case HolderKind::Gone:
            {
                Position const at = prev ? prev->GetPosition() : me->GetPosition();
                EndHold(prev, step.kind == HolderKind::Died ? "died" : "gone");
                Log("holder-lost", Acore::StringFormat("who={} why={}", prev ? prev->GetName() : "?",
                    step.kind == HolderKind::Died ? "died" : "gone"));
                Plant(at, step.kind == HolderKind::Died ? "holder-died" : "holder-gone");
                return;
            }
        }
    }

    // A human's throw: the held aura cancelled. To the selected friend within 30 yd, else the ranked pick; inside the
    // 3 s hold, or with nobody to catch, the banner goes back on them.
    void Throw(Player* thrower)
    {
        uint64 const held = _clockMs - _heldSince;
        if (!CanThrow(held))
        {
            Give(thrower);
            Log("throw-too-soon", Acore::StringFormat("by={} held={}ms (a new holder waits 3 s)",
                thrower->GetName(), held));
            return;
        }
        Player* catcher = nullptr;
        bool selected = false;
        if (Player* sel = ObjectAccessor::GetPlayer(*thrower, thrower->GetTarget()))
            if (sel != thrower && CountsAsPlayer(sel) && sel->IsInMap(me) && InFight(sel)
                && thrower->GetDistance(sel) <= Tune::kPassRangeYd)
            {
                catcher = sel;
                selected = true;
            }
        if (!catcher)
            catcher = RankedCatcher(thrower);
        if (!catcher)
        {
            Give(thrower);
            Log("throw-none", Acore::StringFormat("by={} (nobody within 30 yd)", thrower->GetName()));
            return;
        }
        EndHold(thrower, "throw");
        Give(catcher);
        ++_throws;
        Log("throw", Acore::StringFormat("by={} to={} selected={} dist={:.1f} n={}", thrower->GetName(),
            catcher->GetName(), selected ? 1 : 0, thrower->GetDistance(catcher), _throws));
    }

    Player* RankedCatcher(Player* thrower)
    {
        std::vector<Player*> const players = FightPlayers();
        std::vector<CatchCandidate> cands;
        for (Player* p : players)
            cands.push_back({ p->GetGUID().GetRawValue(), p->GetAuraCount(SPELL_RT_MARK),
                p->HasAura(SPELL_RT_CLAP_SLOW), thrower->GetDistance(p) <= Tune::kPassRangeYd, me->GetDistance(p) });
        std::optional<std::size_t> const pick = PickCatcher(cands, thrower->GetGUID().GetRawValue(), _heroic);
        return pick ? players[*pick] : nullptr;
    }

    // A hold ends: heroic, it leaves a Mark of the Dead (no cap; the client counter tops at 255).
    void EndHold(Player* p, char const* why)
    {
        if (!p || !_heroic)
            return;
        Aura* mark = p->GetAura(SPELL_RT_MARK);
        if (!mark)
            mark = me->AddAura(SPELL_RT_MARK, p);
        else if (mark->GetStackAmount() < Tune::kMarkCeiling)
            mark->ModStackAmount(1);
        else
            Log("mark-ceiling", Acore::StringFormat("who={} (rule 48: the client's counter)", p->GetName()));
        ++_marksGiven;
        Log("mark", Acore::StringFormat("who={} why={} marks={}", p->GetName(), why,
            p->GetAuraCount(SPELL_RT_MARK)));
    }

    // Heroic: the cursed banner burns its holder 2% a second plus 1% per Mark.
    void Burn()
    {
        if (!_heroic || _banner != Banner::Held)
            return;
        Player* p = ObjectAccessor::GetPlayer(*me, _holder);
        if (!CountsAsPlayer(p))
            return;
        uint32 const marks = p->GetAuraCount(SPELL_RT_MARK);
        CastAmount(me, p, SPELL_RT_BURN, DungeonKit::RefFlatOn(me, p, BurnPct(marks)));
    }

    // Every second: the band's planted bonus, the party's rally (normal, held).
    void SyncBuffs()
    {
        bool const planted = _banner == Banner::Planted;
        int32 const bp = int32(Tune::kPlantedDamagePct(_heroic));
        for (Creature* c : BandAlive())
        {
            bool const has = c->HasAura(SPELL_RT_WAR_BANNER);
            if (planted && !has)
                me->CastCustomSpell(c, SPELL_RT_WAR_BANNER, &bp, nullptr, nullptr, true);
            else if (!planted && has)
                c->RemoveAurasDueToSpell(SPELL_RT_WAR_BANNER);
        }
        bool const rally = !_heroic && _banner == Banner::Held;
        for (Player* p : MapPlayers())
        {
            bool const want = rally && p->IsAlive() && InFight(p);
            bool const has = p->HasAura(SPELL_RT_RALLY);
            if (want && !has)
                p->AddAura(SPELL_RT_RALLY, p);
            else if (!want && has)
                p->RemoveAurasDueToSpell(SPELL_RT_RALLY);
        }
    }

    // Planted: the band regains 1% / 2% of its health every 2 s.
    void Mend()
    {
        if (_banner != Banner::Planted)
            return;
        uint32 healed = 0;
        for (Creature* c : BandAlive())
            if (c->GetHealth() < c->GetMaxHealth())
            {
                CastAmount(c, c, SPELL_RT_BANNER_MEND,
                    uint32(std::ceil(double(c->GetMaxHealth()) * Tune::kMendPct(_heroic) / 100.0)));
                ++healed;
            }
        if (healed)
            Log("mend", Acore::StringFormat("units={} pct={:.3f}", healed, Tune::kMendPct(_heroic)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // RT2 Reclaim
    // ----------------------------------------------------------------------------------------------------------------

    void StartReclaim()
    {
        Player* holder = ObjectAccessor::GetPlayer(*me, _holder);
        if (!CountsAsPlayer(holder))
        {
            _reclaimDue = _clockMs + Tune::kRetryMs;
            return;
        }
        DungeonKit::BarStart const start = _bars.Start(me, holder, kReclaimBar);
        if (start != DungeonKit::BarStart::Started)
        {
            _reclaimDue = _clockMs + DungeonKit::BarLatch::RetryMs(kReclaimBar);
            return;
        }
        _reclaimTarget = holder->GetGUID();
        uint32 const every = ReclaimEveryMs(_heroic, _berserkerDead);
        _reclaimDue = NextBeat(_reclaimDue, _clockMs, every);
        Mechanic::NoteNextCastIn(me, SPELL_RT_RECLAIM, Ms(_reclaimDue - _clockMs));
        Talk(EMOTE_RT_RECLAIM, holder);
        me->CastSpell(me, SPELL_RT_SHOUT_LOOK, true);
        // War Cry: every roar, everyone in the fight (unavoidable)
        std::vector<Player*> const players = FightPlayers();
        for (Player* p : players)
            CastAmount(me, p, SPELL_RT_WAR_CRY, DungeonKit::RefFlatOn(me, p, Tune::kWarCryPct(_heroic)));
        ++_reclaims;
        Log("reclaim", Acore::StringFormat("target={} bot={} held={}ms n={} war-cry={} pct={:.0f} every={}ms",
            holder->GetName(), IsBotPlayer(holder) ? 1 : 0, _clockMs - _heldSince, _reclaims, players.size(),
            Tune::kWarCryPct(_heroic), every));
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        switch (r.tag)
        {
            case BAR_RT_RECLAIM:
                if (r.Landed())
                    ReclaimLanded(ObjectGuid(r.target));
                else if (r.retryMs)
                    _reclaimDue = _clockMs + r.retryMs;
                return;
            case BAR_RT_CLAP:
                if (r.Landed())
                {
                    _clapShape = MechanicHandle();      // resolving at its own timer
                    return;
                }
                if (_clapShape)
                    Mechanic::Cancel(me, _clapShape);
                _clapShape = MechanicHandle();
                if (r.retryMs)
                    _clapDue = _clockMs + r.retryMs;
                return;
            case BAR_RT_BANDAGE:
                if (r.Landed())
                {
                    uint32 const amount = uint32(std::ceil(double(me->GetMaxHealth()) * Tune::kBandagePct / 100.0));
                    CastAmount(me, me, SPELL_RT_BANDAGE_HEAL, amount);
                    Log("bandage", Acore::StringFormat("healed={} n={}", amount, ++_bandages));
                }
                else if (r.CountsAsKick())
                    Log("bandage-kicked", Acore::StringFormat("n={}", ++_bandageKicks));
                return;
            default:
                return;
        }
    }

    // The roar landed: still holding, he takes it and charges them; passed, he charges and whiffs.
    void ReclaimLanded(ObjectGuid target)
    {
        Player* p = target.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, target);
        bool const hit = ReclaimHits(target.GetRawValue(), _banner == Banner::Held ? _holder.GetRawValue() : 0);
        _reclaimHit = hit;
        _reclaimTarget = target;
        if (hit)
        {
            _holder.Clear();
            _banner = Banner::Carried;
            if (p)
            {
                p->RemoveAurasDueToSpell(HeldSpell(_heroic));
                EndHold(p, "reclaimed");
            }
            SyncBuffs();
            SyncBerserker();
        }
        if (!CountsAsPlayer(p) || !p->IsInMap(me))
        {
            Log("charge-none", Acore::StringFormat("hit={} (the target is gone: no charge)", hit ? 1 : 0));
            Arrive(false);
            return;
        }
        // R-1-A m3: never a charge into an open drop or off the room's floor (the room clip is 2D).
        bool const inRoom = _room.Contains(DungeonKit::PlaneOf(p), p->GetPositionZ());
        if (!ChargeAllowed(inRoom, _clean.Clean(me, p->GetPosition())))
        {
            Log("charge-off-floor", Acore::StringFormat("target={} hit={} z={:.1f} (no charge)", p->GetName(),
                hit ? 1 : 0, p->GetPositionZ()));
            Arrive(false);
            return;
        }
        RazorfenKraulKit::LaneChargeSpec const spec = ChargeSpec();
        RazorfenKraulKit::LanePlan const plan = _charge.Plan(me, p, spec);
        me->SetFacingToObject(p);
        Log("charge", Acore::StringFormat("target={} hit={} dist={:.1f} lane={:.1f} clipped={} valid={}",
            p->GetName(), hit ? 1 : 0, plan.aimDist, plan.length, plan.clipped ? 1 : 0, plan.valid ? 1 : 0));
        if (!plan.valid || !_charge.Launch(me, plan, spec))
        {
            Arrive(false);      // already beside them (too short a run) or refused
            return;
        }
        me->CastSpell(me, SPELL_RT_CHARGE_LOOK, true);
    }

    RazorfenKraulKit::LaneChargeSpec ChargeSpec() const
    {
        RazorfenKraulKit::LaneChargeSpec spec;
        spec.strike.width = 2.f;
        spec.strike.overrun = 0.f;      // he stops at the player (no lane: "no lane to dodge")
        spec.strike.warn = Ms(Tune::kWarningFloorMs);
        spec.strike.tag = TAG_RT_CHARGE;
        spec.room = &_room;
        spec.rayYd = Tune::kChargeRayYd;
        spec.speed = Tune::kChargeSpeed;
        return spec;
    }

    void Arrive(bool timedOut)
    {
        Player* p = _reclaimTarget.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _reclaimTarget);
        float const dist = p ? me->GetDistance(p) : -1.f;
        if (_reclaimHit)
        {
            if (CountsAsPlayer(p))
            {
                float const pct = Tune::kReclaimPct(_heroic);
                CastAmount(me, p, SPELL_RT_RECLAIM_HIT, DungeonKit::RefFlatOn(me, p, pct));
                BossMechanics::Weakened::AddStack(p);
            }
            ++_hits;
            Talk(YELL_RT_VICTORY);
            Log("reclaim-hit", Acore::StringFormat("target={} pct={:.0f} dist={:.1f} timed-out={} n={}",
                p ? p->GetName() : "gone", Tune::kReclaimPct(_heroic), dist, timedOut ? 1 : 0, _hits));
            _reclaimHit = false;
            _reclaimTarget.Clear();
            Plant(me->GetPosition(), "reclaimed");
            return;
        }
        me->CastSpell(me, SPELL_RT_OFF_BALANCE, true);
        Talk(YELL_RT_WHIFF);
        ++_whiffs;
        Log("whiff", Acore::StringFormat("target={} dist={:.1f} timed-out={} n={}", p ? p->GetName() : "gone", dist,
            timedOut ? 1 : 0, _whiffs));
        _reclaimTarget.Clear();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // RT3 Spear Throw (heroic: the axe), RT4 Thunderclap
    // ----------------------------------------------------------------------------------------------------------------

    void SpearBeat()
    {
        Creature* a = Spearhide(kSpearhideGuidA);
        Creature* b = Spearhide(kSpearhideGuidB);
        bool const aliveA = a && a->IsAlive();
        bool const aliveB = b && b->IsAlive() && !_heroic;
        Thrower const who = NextThrower(_heroic, _spearTurn, aliveA, aliveB);
        if (who == Thrower::None)
        {
            ++_spearTurn;
            _spearDue = NextBeat(_spearDue, _clockMs, Tune::kSpearEveryMs);
            Log("spear-none", Acore::StringFormat("turn={} (this turn's Spearhide is dead)", _spearTurn - 1));
            return;
        }
        Creature* thrower = who == Thrower::SpearhideA ? a : who == Thrower::SpearhideB ? b : me;
        if (!Throw(thrower, who == Thrower::Axe, nullptr))
        {
            _spearDue = _clockMs + Tune::kRetryMs;     // rule 15
            return;
        }
        ++_spearTurn;
        _spearDue = NextBeat(_spearDue, _clockMs, Tune::kSpearEveryMs);
    }

    // A spear (or the axe): a 5 yd circle at the holder's feet (planted: a random player), the boss its owner.
    bool Throw(Creature* thrower, bool axe, Player* forced)
    {
        Player* target = CountsAsPlayer(forced) ? forced : nullptr;
        if (!target && _banner == Banner::Held)
        {
            target = ObjectAccessor::GetPlayer(*me, _holder);
            if (!CountsAsPlayer(target))
                target = nullptr;
        }
        if (!target)
        {
            std::vector<Player*> const picks = DungeonKit::PickPlayers(me, RandomPlayerRule(), 1);
            target = picks.empty() ? nullptr : picks.front();
        }
        if (!target)
        {
            Log("spear-none", "nobody to aim at (rule 15: again in 1 s)");
            return false;
        }
        float const pct = Tune::kSpearPct(_heroic) * DamageMult(_banner == Banner::Planted, _heroic);
        Position const at = target->GetPosition();
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kSpearYd, Ms(Tune::kSpearWarnMs));
        if (!ref.IsValid())
        {
            Log("spear-refused", Acore::StringFormat("target={}", target->GetName()));
            return false;
        }
        ref.Damage(pct).TankDamage(pct).Weakened().Spell(axe ? SPELL_RT_AXE_HIT : SPELL_RT_SPEAR_HIT)
            .Within(FloorBounds(BOSS_RAMTUSK)).Tag(TAG_RT_SPEAR).Color(BossMechanics::Color::Red);
        if (thrower && thrower->IsAlive())
            thrower->CastSpell(target, axe ? SPELL_RT_AXE_LOOK : SPELL_RT_SPEAR_LOOK, true);
        ++_spears;
        Log(axe ? "axe" : "spear", Acore::StringFormat("by={} target={} holder={} pct={:.0f} at=({:.1f}, {:.1f}) "
            "n={} tag={}", thrower ? thrower->GetSpawnId() : 0, target->GetName(),
            target->GetGUID() == _holder ? 1 : 0, pct, at.GetPositionX(), at.GetPositionY(), _spears,
            uint32(TAG_RT_SPEAR)));
        return true;
    }

    void StartClap()
    {
        DungeonKit::BarStart const start = _bars.Start(me, me, kClapBar);
        if (start != DungeonKit::BarStart::Started)
        {
            _clapDue = _clockMs + DungeonKit::BarLatch::RetryMs(kClapBar);
            return;
        }
        _clapDue = NextBeat(_clapDue, _clockMs, Tune::kClapEveryMs);
        Mechanic::NoteNextCastIn(me, SPELL_RT_CLAP_BAR, Ms(_clapDue - _clockMs));
        Clap();
    }

    // The clap's circle on him: it resolves as the wind-up lands (the tank steps out too).
    bool Clap()
    {
        float const pct = Tune::kClapPct(_heroic) * DamageMult(_banner == Banner::Planted, _heroic);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me->GetPosition()), Tune::kClapYd,
            Ms(Tune::kClapWarnMs));
        if (!ref.IsValid())
        {
            Log("clap-refused", "");
            return false;
        }
        ref.Damage(pct).TankDamage(pct).Weakened().Rider(SPELL_RT_CLAP_SLOW).Spell(SPELL_RT_CLAP_HIT)
            .Within(FloorBounds(BOSS_RAMTUSK)).Tag(TAG_RT_CLAP).Color(BossMechanics::Color::Red);
        _clapShape = ref.Handle();
        ++_claps;
        Log("thunderclap", Acore::StringFormat("pct={:.0f} n={} tag={}", pct, _claps, uint32(TAG_RT_CLAP)));
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // RT5 the war band, RT6 the fallen's jobs
    // ----------------------------------------------------------------------------------------------------------------

    // Heroic: the Totemic on Spearhide B's spot, the Berserker beside him (out of combat, every second; a wipe's
    // Cleanup despawns them and this brings them back).
    void EnsureBand()
    {
        if (!_heroic || !me->IsAlive())
            return;
        if (InstanceScript* instance = KraulInstance(me))
            if (instance->GetBossState(BOSS_RAMTUSK) == DONE)
                return;
        bool totemic = false;
        bool berserker = false;
        for (Creature* c : _band.Alive(me))
        {
            totemic |= c->GetEntry() == NPC_TOTEMIC;
            berserker |= c->GetEntry() == NPC_BERSERKER;
        }
        if (!totemic && !_totemicDead)
        {
            Position const at(kSpearhideSpawnB.x, kSpearhideSpawnB.y, kSpearhideSpawnB.z, kRamtuskSpot.o);
            Creature* c = me->SummonCreature(NPC_TOTEMIC, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 60000);
            Log("band", Acore::StringFormat("summoned=totemic ok={}", c ? 1 : 0));
        }
        if (!berserker && !_berserkerDead)
        {
            float const angle = kRamtuskSpot.o - float(M_PI) / 2.f;
            Position const near(kRamtuskSpot.x + Tune::kBandNearYd * std::cos(angle),
                kRamtuskSpot.y + Tune::kBandNearYd * std::sin(angle), kRamtuskSpot.z, kRamtuskSpot.o);
            std::optional<Position> spot = _clean.Pick(me, near, Tune::kBandNearYd);
            Creature* c = me->SummonCreature(NPC_BERSERKER, spot ? *spot : near, TEMPSUMMON_CORPSE_TIMED_DESPAWN,
                60000);
            Log("band", Acore::StringFormat("summoned=berserker ok={} clean={}", c ? 1 : 0, spot ? 1 : 0));
        }
    }

    void IdleTick(uint32 diff)
    {
        _idleMs += diff;
        if (_idleMs < Tune::kPollMs)
            return;
        _idleMs = 0;
        _heroic = IsHeroicMap(me);
        EnsureBand();
    }

    // A band member fell (the Spearhides through their AI, the summons through SummonedCreatureDies).
    void OnBandDeath(uint32 entry)
    {
        if (!me->IsEngaged())
            return;
        Log("band-death", Acore::StringFormat("entry={} heroic={}", entry, _heroic ? 1 : 0));
        if (!_heroic)
            return;
        switch (entry)
        {
            case NPC_SPEARHIDE:
                Talk(YELL_RT_SPEARHIDE_DOWN);
                Log("job", "axe (the Spearhide is dead: his axe every 8 s)");
                break;
            case NPC_TOTEMIC:
                _totemicDead = true;
                Talk(YELL_RT_TOTEMIC_DOWN);
                _bandageDue = _clockMs + Tune::kBandageEveryMs / 2;
                Mechanic::NoteNextCastIn(me, SPELL_RT_BANDAGE, Ms(_bandageDue - _clockMs));
                Log("job", "bandage (the Totemic is dead: 5% every 10 s, kickable)");
                break;
            case NPC_BERSERKER:
                _berserkerDead = true;
                Talk(YELL_RT_BERSERKER_DOWN);
                me->CastSpell(me, SPELL_RT_FRENZY, true);
                Log("job", "frenzy (the Berserker is dead: +30% attack speed, Reclaim every 9 s)");
                break;
            default:
                break;
        }
    }

    void StartBandage()
    {
        DungeonKit::BarStart const start = _bars.Start(me, me, kBandageBar);
        if (start != DungeonKit::BarStart::Started)
        {
            _bandageDue = _clockMs + DungeonKit::BarLatch::RetryMs(kBandageBar);
            return;
        }
        _bandageDue = NextBeat(_bandageDue, _clockMs, Tune::kBandageEveryMs);
        Mechanic::NoteNextCastIn(me, SPELL_RT_BANDAGE, Ms(_bandageDue - _clockMs));
    }

    // The Berserker follows every holder change (nobody holding: he fights his threat target).
    void SyncBerserker()
    {
        for (Creature* c : _band.Alive(me))
            if (c->GetEntry() == NPC_BERSERKER && c->IsAIEnabled)
                if (auto* ai = dynamic_cast<npc_rfk_war_band_berserker_rework*>(c->AI()))
                    ai->SetHolder(_banner == Banner::Held ? _holder : ObjectGuid::Empty);
    }

    // ---- for the band ----

    float DamageMultNow() const { return DamageMult(_banner == Banner::Planted, _heroic); }
    bool Heroic() const { return _heroic; }

    // Ramtusk, the Spearhides and the heroic summons, alive.
    std::vector<Creature*> BandAlive() const
    {
        std::vector<Creature*> out;
        if (me->IsAlive())
            out.push_back(me);
        for (uint32 guid : { kSpearhideGuidA, kSpearhideGuidB })
            if (Creature* c = Spearhide(guid))
                if (c->IsAlive())
                    out.push_back(c);
        for (Creature* c : _band.Alive(me))
            out.push_back(c);
        return out;
    }

    void LogBand(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kBandKey, what, Acore::StringFormat("{} t={}", detail, _clockMs / 1000));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest kraul ramtusk` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Plant,
        Take,
        Reclaim,
        Spear,
        Clap,
        Band,
    };

    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!me->IsEngaged())
            return "Ramtusk must be in combat.";
        switch (mechanic)
        {
            case TestMechanic::Plant:
                if (_banner == Banner::Held)
                    if (Player* p = ObjectAccessor::GetPlayer(*me, _holder))
                        p->RemoveAurasDueToSpell(HeldSpell(_heroic));
                _holder.Clear();
                if (!Plant(me->GetPosition(), "test"))
                    return "The plant failed.";
                break;
            case TestMechanic::Take:
                if (!CountsAsPlayer(who))
                    return "Select a living player.";
                if (_banner != Banner::Planted)
                    return "The banner is not planted.";
                TakeBanner(who, "test");
                break;
            case TestMechanic::Reclaim:
                if (_banner != Banner::Held)
                    return "Nobody holds the banner.";
                if (_bars.Busy(me) || _charge.Running())
                    return "He is busy.";
                _reclaimDue = _clockMs;
                StartReclaim();
                break;
            case TestMechanic::Spear:
                if (!Throw(me, false, CountsAsPlayer(who) ? who : nullptr))
                    return "Nobody to throw at.";
                break;
            case TestMechanic::Clap:
                if (!Clap())
                    return "The clap was refused.";
                break;
            case TestMechanic::Band:
                if (!_heroic)
                    return "The war band is heroic only.";
                EnsureBand();
                break;
        }
        return {};
    }

    std::string TestState() const
    {
        static char const* const kNames[] = { "none", "planted", "held", "carried" };
        Player* holder = _holder.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _holder);
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} banner={} holder={} held={}s marks={} takes={} "
            "passes={} throws={} reclaims={} hits={} whiffs={} spears={} claps={} band={} next-reclaim={}s "
            "next-spear={}s next-clap={}s frenzy={} bandage={}", _clockMs / 1000, _heroic ? 1 : 0, me->GetHealthPct(),
            kNames[uint8(_banner)], holder ? holder->GetName() : "-",
            holder ? (_clockMs - _heldSince) / 1000 : 0, holder ? holder->GetAuraCount(SPELL_RT_MARK) : 0, _takes,
            _passes, _throws, _reclaims, _hits, _whiffs, _spears, _claps, BandAlive().size(),
            _reclaimDue > _clockMs ? (_reclaimDue - _clockMs) / 1000 : 0,
            _spearDue > _clockMs ? (_spearDue - _clockMs) / 1000 : 0,
            _clapDue > _clockMs ? (_clapDue - _clockMs) / 1000 : 0, _berserkerDead ? 1 : 0, _totemicDead ? 1 : 0);
    }

private:
    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    std::vector<Player*> FightPlayers() const
    {
        return ThreatPlayers(me);
    }

    bool InFight(Player const* p) const
    {
        return p && me->GetThreatMgr().IsThreatenedBy(p);
    }

    // Every player in the instance (the holder poll, the rally and the cleanup).
    std::vector<Player*> MapPlayers() const
    {
        std::vector<Player*> out;
        if (!me->IsInWorld())
            return out;
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                out.push_back(p);
        return out;
    }

    // A Spearhide by its spawn (the living one first).
    Creature* Spearhide(uint32 spawnId) const
    {
        if (!me->IsInWorld())
            return nullptr;
        Creature* any = nullptr;
        auto const range = me->GetMap()->GetCreatureBySpawnIdStore().equal_range(spawnId);
        for (auto it = range.first; it != range.second; ++it)
        {
            Creature* c = it->second;
            if (!c || !c->IsInWorld())
                continue;
            if (c->IsAlive())
                return c;
            any = c;
        }
        return any;
    }

    // A wipe brings dead Spearhides back (never while the slot is DONE: the instance's respawn veto).
    void RespawnSpearhides()
    {
        for (uint32 guid : { kSpearhideGuidA, kSpearhideGuidB })
        {
            if (guid == kSpearhideGuidB && IsHeroicMap(me))
                continue;
            if (Creature* c = Spearhide(guid))
                if (!c->IsAlive())
                {
                    c->Respawn(true);
                    Log("spearhide-respawn", Acore::StringFormat("spawn={}", guid));
                }
        }
    }

    // The bots: kill order (normal Spearhides first; heroic Totemic, Spearhide, Berserker), the heroic kicks, and the
    // banner's Pass (L26): MoveAura of the held aura, deadline the Reclaim cast, after the 3 s hold, to the farthest
    // player from him who is not slowed; heroic the fewest Marks first (BM-R1 RankByStacks), away from the Berserker,
    // and early when the holder's burn has them under half health.
    void Describe()
    {
        BossMechanics::Descriptor d;
        if (_heroic)
        {
            d.targets.emplace_back(uint32(NPC_TOTEMIC), int8(3), BossMechanics::Who::Dps);
            d.targets.emplace_back(uint32(NPC_SPEARHIDE), int8(2), BossMechanics::Who::Dps);
            d.targets.emplace_back(uint32(NPC_BERSERKER), int8(1), BossMechanics::Who::Dps);
            d.interrupts.emplace_back(uint32(NPC_TOTEMIC), uint32(SPELL_RT_HEALING_WAVE), uint8(2),
                Ms(Tune::kWaveEveryMs));
            d.interrupts.emplace_back(uint32(NPC_RAMTUSK), uint32(SPELL_RT_BANDAGE), uint8(1),
                Ms(Tune::kBandageEveryMs));
        }
        else
            d.targets.emplace_back(uint32(NPC_SPEARHIDE), int8(1), BossMechanics::Who::Dps);

        BossMechanics::PassEntry pass = BossMechanics::PassEntry::MovingAura(HeldSpell(_heroic), Tune::kPassRangeYd);
        pass.When(BossMechanics::PassTrigger::Casting(NPC_RAMTUSK, SPELL_RT_RECLAIM))
            .MinHold(Ms(Tune::kNoThrowMs))
            .CatchWhen(BossMechanics::Condition::LacksAura(SPELL_RT_CLAP_SLOW))
            .FarFrom(0)
            .Room(2173.8f, 1579.8f, 2224.2f, 1658.8f);
        if (_heroic)
            pass.RankByStacks(SPELL_RT_MARK, true)
                .FarFrom(NPC_BERSERKER)
                .When(BossMechanics::PassTrigger::HolderWhen(BossMechanics::Condition::BelowPct(50.f)));
        d.passes.push_back(std::move(pass));
        Mechanic::Describe(me, std::move(d));
    }

    // RB-1: every aura, shape, unit, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup(bool keepBand = false)
    {
        _charge.Stop(me);
        if (_clapShape)
            Mechanic::Cancel(me, _clapShape);
        _clapShape = MechanicHandle();
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        _clicks.Clear(me);
        DespawnBanner();
        if (!keepBand)
            _band.DespawnAll(me);   // W15: the set is swapped out before the first despawn
        for (Player* p : MapPlayers())
            for (uint32 spell : { uint32(SPELL_RT_HELD), uint32(SPELL_RT_HELD_CURSED), uint32(SPELL_RT_RALLY),
                uint32(SPELL_RT_MARK), uint32(SPELL_RT_FIXATE_LOOK) })
                p->RemoveAurasDueToSpell(spell);
        for (uint32 guid : { kSpearhideGuidA, kSpearhideGuidB })
            if (Creature* c = Spearhide(guid))
                c->RemoveAurasDueToSpell(SPELL_RT_WAR_BANNER);
        for (uint32 spell : { uint32(SPELL_RT_WAR_BANNER), uint32(SPELL_RT_OFF_BALANCE), uint32(SPELL_RT_FRENZY) })
            me->RemoveAurasDueToSpell(spell);
        _banner = Banner::None;
        _holder.Clear();
        _reclaimTarget.Clear();
        _reclaimHit = false;
        _clockMs = 0;
        _heldSince = 0;
        _reclaimDue = 0;
        _spearDue = 0;
        _clapDue = 0;
        _bandageDue = 0;
        _burnMs = 0;
        _pollMs = 0;
        _mendMs = 0;
        _idleMs = 0;
        _spearTurn = 0;
        _plants = 0;
        _takes = 0;
        _passes = 0;
        _throws = 0;
        _reclaims = 0;
        _hits = 0;
        _whiffs = 0;
        _spears = 0;
        _claps = 0;
        _marksGiven = 0;
        _bandages = 0;
        _bandageKicks = 0;
        _totemicDead = false;
        _berserkerDead = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena const _room;                  // the charge's room clip
    RazorfenKraulKit::CleanSpot _clean;             // W23: his one cover filter (the plant and the band's spots)
    RazorfenKraulKit::SummonSet _band;              // W15: the heroic Totemic and Berserker
    RazorfenKraulKit::LaneCharge _charge;
    DungeonKit::ClickJobs _clicks;
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    MechanicHandle _clapShape;
    ObjectGuid _bannerGuid;
    ObjectGuid _holder;
    ObjectGuid _reclaimTarget;
    Banner _banner = Banner::None;
    uint64 _clockMs = 0;                            // ms since the pull: every timer of the fight
    uint64 _heldSince = 0;
    uint64 _reclaimDue = 0;
    uint64 _spearDue = 0;
    uint64 _clapDue = 0;
    uint64 _bandageDue = 0;                         // 0: no bandage job (heroic, the Totemic dead)
    uint32 _burnMs = 0;
    uint32 _pollMs = 0;
    uint32 _mendMs = 0;
    uint32 _idleMs = 0;
    uint32 _spearTurn = 0;
    uint32 _plants = 0;
    uint32 _takes = 0;
    uint32 _passes = 0;
    uint32 _throws = 0;
    uint32 _reclaims = 0;
    uint32 _hits = 0;
    uint32 _whiffs = 0;
    uint32 _spears = 0;
    uint32 _claps = 0;
    uint32 _marksGiven = 0;
    uint32 _bandages = 0;
    uint32 _bandageKicks = 0;
    bool _heroic = false;
    bool _reclaimHit = false;
    bool _totemicDead = false;
    bool _berserkerDead = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// The band's calls into the boss
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_overlord_ramtusk_rework* RamtuskAI(Creature* boss)
    {
        if (!boss || !boss->IsAlive() || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_overlord_ramtusk_rework*>(boss->AI());
    }
}

void npc_rfk_spearhide_rework::JustDied(Unit* /*killer*/)
{
    if (auto* boss = RamtuskAI(FindRamtusk(me)))
        boss->OnBandDeath(NPC_SPEARHIDE);
}

void npc_rfk_war_band_totemic_rework::BandUpdate(uint32 diff)
{
    _clockMs += diff;
    if (auto r = _bars.Check(me))
        OnBarEnded(*r);
    if (_bars.Busy(me))
        return;
    if (_clockMs >= _waveDue)
    {
        auto* boss = RamtuskAI(FindRamtusk(me));
        std::vector<Creature*> const band = boss ? boss->BandAlive() : std::vector<Creature*>{ me };
        std::vector<BandMember> in;
        for (Creature* c : band)
            in.push_back({ c->GetGUID().GetRawValue(), c->GetHealthPct(), c->IsAlive() });
        std::optional<std::size_t> const pick = PickLowest(in);
        if (!pick)
            _waveDue = _clockMs + Tune::kRetryMs;      // everyone whole: again in 1 s
        else if (_bars.Start(me, band[*pick], kWaveBar) == DungeonKit::BarStart::Started)
        {
            _waveDue = NextBeat(_waveDue, _clockMs, Tune::kWaveEveryMs);
            Mechanic::NoteNextCastIn(me, SPELL_RT_HEALING_WAVE, Ms(_waveDue - _clockMs));
        }
        else
            _waveDue = _clockMs + DungeonKit::BarLatch::RetryMs(kWaveBar);
    }
    if (!_bars.Busy(me))
        DoMeleeAttackIfReady();
}

void npc_rfk_war_band_totemic_rework::OnBarEnded(DungeonKit::BarResult const& r)
{
    if (r.tag != BAR_RT_WAVE)
        return;
    if (r.CountsAsKick())
    {
        DungeonKit::LogMechanic(kLogDungeon, kBandKey, "wave-kicked", Acore::StringFormat("n={} t={}", ++_kicks,
            _clockMs / 1000));
        return;
    }
    if (!r.Landed())
        return;
    Creature* target = ObjectAccessor::GetCreature(*me, ObjectGuid(r.target));
    if (!target || !target->IsAlive())
        return;
    uint32 const amount = uint32(std::ceil(double(target->GetMaxHealth()) * Tune::kWaveHealPct / 100.0));
    CastAmount(me, target, SPELL_RT_HEALING_WAVE_HEAL, amount);
    DungeonKit::LogMechanic(kLogDungeon, kBandKey, "healing-wave", Acore::StringFormat("target={} healed={} n={} t={}",
        target->GetEntry(), amount, ++_waves, _clockMs / 1000));
}

void npc_rfk_war_band_berserker_rework::SetHolder(ObjectGuid holder)
{
    if (!me->IsAlive())
        return;
    if (!holder.IsEmpty() && holder == _marked && _chase.Active())
        return;
    Release();
    Player* p = holder.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, holder);
    if (!p || !p->IsAlive())
        return;
    DungeonKit::ChaserSpec spec;
    spec.speed = 0.f;                   // his own run speed
    spec.reach = Tune::kSwingReachYd - 1.f;
    spec.endOnArrive = false;           // he stays on the holder
    if (!_chase.Start(me, p, spec))
        return;
    me->CastSpell(p, SPELL_RT_FIXATE_LOOK, true);
    _marked = holder;
    DungeonKit::LogMechanic(kLogDungeon, kBandKey, "fixate", Acore::StringFormat("target={}", p->GetName()));
}

void npc_rfk_war_band_berserker_rework::BandUpdate(uint32 diff)
{
    if (_chase.Active())
        _chase.Update(me, diff);
    _swingMs += diff;
    if (_swingMs < SwingMs(me->GetHealthPct()))
        return;
    Unit* target = nullptr;
    if (_chase.Active())
        target = ObjectAccessor::GetPlayer(*me, _chase.Target());
    if (!target)
        target = me->GetVictim();
    if (!target || !target->IsAlive() || me->GetDistance(target) > Tune::kSwingReachYd)
        return;     // the swing waits until he reaches them
    _swingMs = 0;
    Creature* bossUnit = FindRamtusk(me);
    auto* boss = RamtuskAI(bossUnit);
    float const pct = Tune::kSwingPct * (boss ? boss->DamageMultNow() : 1.f);
    Unit* owner = boss ? static_cast<Unit*>(bossUnit) : static_cast<Unit*>(me);     // rule 2: the boss owns it
    CastAmount(me, target, SPELL_RT_BERSERKER_SWING, DungeonKit::RefFlatOn(owner, target, pct));
    me->SetFacingToObject(target);
    ++_swings;
    if (target->ToPlayer() && (_swings % 5) == 1)
        DungeonKit::LogMechanic(kLogDungeon, kBandKey, "swing", Acore::StringFormat("target={} pct={:.0f} n={} "
            "fast={}", target->GetName(), pct, _swings, me->GetHealthPct() < Tune::kSwingFastBelowPct ? 1 : 0));
}

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul ramtusk <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_overlord_ramtusk_rework* FindRamtuskAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenKraulTest::FindBoss(handler, NPC_RAMTUSK);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_overlord_ramtusk_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Ramtusk is not running boss_overlord_ramtusk_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_overlord_ramtusk_rework::TestMechanic mechanic, char const* what)
    {
        boss_overlord_ramtusk_rework* ai = FindRamtuskAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Ramtusk: {} fired ({}).", what, ai->Heroic() ? "heroic numbers" : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_RAMTUSK, BOSS_RAMTUSK);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_overlord_ramtusk_rework* ai = FindRamtuskAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Ramtusk: {}", ai->TestState());
        return true;
    }

    bool HandlePlant(ChatHandler* handler)
    {
        return Fire(handler, boss_overlord_ramtusk_rework::TestMechanic::Plant,
            "the banner planted where he stands (RT1)");
    }

    bool HandleTake(ChatHandler* handler)
    {
        return Fire(handler, boss_overlord_ramtusk_rework::TestMechanic::Take,
            "the banner taken by the selected player (RT1)");
    }

    bool HandleReclaim(ChatHandler* handler)
    {
        return Fire(handler, boss_overlord_ramtusk_rework::TestMechanic::Reclaim, "Reclaim at the holder (RT2)");
    }

    bool HandleSpear(ChatHandler* handler)
    {
        return Fire(handler, boss_overlord_ramtusk_rework::TestMechanic::Spear,
            "a spear circle (RT3: the selected player, else the holder or a random pick)");
    }

    bool HandleClap(ChatHandler* handler)
    {
        return Fire(handler, boss_overlord_ramtusk_rework::TestMechanic::Clap, "Thunderclap's circle (RT4, no bar)");
    }

    bool HandleBand(ChatHandler* handler)
    {
        return Fire(handler, boss_overlord_ramtusk_rework::TestMechanic::Band,
            "the missing war band members (RT5, heroic)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "plant",   HandlePlant,   SEC_GAMEMASTER, Console::No },
            { "take",    HandleTake,    SEC_GAMEMASTER, Console::No },
            { "reclaim", HandleReclaim, SEC_GAMEMASTER, Console::No },
            { "spear",   HandleSpear,   SEC_GAMEMASTER, Console::No },
            { "clap",    HandleClap,    SEC_GAMEMASTER, Console::No },
            { "band",    HandleBand,    SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_overlord_ramtusk_rework()
{
    RegisterDungeonReworkCreatureAI(boss_overlord_ramtusk_rework, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_spearhide_rework, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_war_band_totemic_rework, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_war_band_berserker_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("ramtusk", TestCommands());
}
