/*
 * mod-dungeon-bosses, Sunken Temple D7H: the hard mode The Wardens Return (Atal'alarion, heroic only, human only;
 * handoff section 3.7), the package on D7's hooks (AtalalarionFight.h) and the pit Defenders' AI. Build spec
 * docs/dungeons/sunken-temple-rework.md "Hard mode" (S:1650-1702); the pure half and every number is
 * WardensReturnLogic.h; the trigger is the sixth statue lit in order on heroic (the instance arms, lights the loot bit
 * at the pull and writes SLOT_HM_ATALALARION at the kill; the statue refuses bots).
 *
 *   OnEngage    his health 610,000 (a wipe puts the old body back), D7's own chains off (SetAutoChains(false)), the
 *               taken-power driver armed empty (KT-ST's DefenderPowers on TakenKit, rule 148's scale from D7).
 *   OnUpdate    the landings: a pit Defender (302195-302200) jumps from his statue's ledge onto his seal, landing 5 s
 *               into the fight and 8 s after each chain falls, in the chain order Gasher, Zul'Lor, Zolo, Loro, Hukku,
 *               Mijan. Landed: his seal lights (D7's LightSeal: the circle, the glow, the bots' Park 1540), the Slam's
 *               Spot leans to it (SetNextSeal), "My jailers. Come down and die with them." The bots' hold on him
 *               (P4) follows D7's MsSinceBind and his seal (a BeatClock and a seal mask).
 *   OnSummonDied  a pit Defender's death is the chain: DropChain into his seal (Bound in it, missed outside, the
 *               statue spent), then the boss takes his power (Take at its place in D7's 20 s cycle) and its feather,
 *               the emote, "Break them faster!" inside 15 s or "Six jailers, six chains, all spent." at the sixth.
 *   OnMeleeHit  once Gasher's power is taken, each landed swing of his stacks the bleed on its victim (R-1 GC M1).
 *   OnChain     a bind clears the taken bleed (ClearBleed).
 *   OnEnd       the pit Defender stopped, the taken powers stopped (rule 6), the feathers off, his health back on a
 *               wipe, the summary (rule 156).
 *
 * The pit Defender (npc_sunk_pit_defender_rework): D8's statue Defender at his heroic values in the pit, rooted on his
 * seal (the group brings the boss to him): KT-ST's signature through Defenders::KitFor(true) (DefenderPowers, never
 * forked) and his kept stock kit (the kit's DefenderExtras) on D8's spells, adds (D8's add AI) and Tune at the
 * heroic column. 40,000 health (flex scaled). His end paths stop everything he started; an evade while the fight
 * lives puts him back in combat.
 *
 * Every firing logs "sunken-temple-build atal <mechanic> ..." through D7's Log (mechanics "hm-...") or
 * "sunken-temple-build atalhm <mechanic> ..." from the pit Defender. `.dbtest sunk atalhm info|state|land`.
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The pit Defenders' kept kits are D8's, run by the kit's shared
 * DefenderExtras driver (SunkenTempleKitDefenderExtras.h, F-1a's hoist) at the heroic column.
 */

#include "AtalalarionFight.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DefendersLogic.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFlex.h"
#include "DungeonKitMath.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "SunkenTempleKit.h"
#include "SunkenTempleKitDefenderExtras.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "TemporarySummon.h"
#include "WardensReturnLogic.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using namespace WardensReturn;
using AtalalarionRework::AtalalarionFight;
using AtalalarionRework::ChainResult;
using SunkenTempleKit::DefenderPower;

class WardensReturnPackageImpl;

namespace
{
    char const* PitName(uint32 entry)
    {
        std::optional<DefenderPower> const p = PowerOfPit(entry);
        return p ? SunkenTempleKit::DefenderName(*p) : "defender";
    }

    // The live hard mode fight on `map` (nullptr: none, or a plain pull).
    AtalalarionFight* LiveHardMode(Map* map)
    {
        AtalalarionFight* fight = map ? AtalalarionRework::FindAtalalarionFight(map) : nullptr;
        return fight && fight->HardMode() && fight->Heroic() && fight->Boss() ? fight : nullptr;
    }

    std::mutex& PackagesLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::unordered_map<Map const*, WardensReturnPackageImpl*>& Packages()
    {
        static std::unordered_map<Map const*, WardensReturnPackageImpl*> packages;
        return packages;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 302195-302200 the pit Defenders: D8's statue Defender at his heroic values, rooted on his seal. The package summons
// him on his statue's ledge and calls BeginLanding; Landed() tells it he stands on the seal.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_sunk_pit_defender_rework : public ScriptedAI
{
    explicit npc_sunk_pit_defender_rework(Creature* creature) : ScriptedAI(creature), _adds(creature),
        _bounds(FloorBounds(kSlot))
    {
    }

    enum class Phase : uint8
    {
        Waiting,        // summoned, not yet sent
        Jumping,        // in the air toward his seal
        Fighting,       // on his seal
        Done            // stopped (death, the fight's end, an orphan)
    };

    // A pit Defender never resets in place: the package's landing and the fight's end drive him.
    void Reset() override
    {
    }

    // ---- the package's calls ----------------------------------------------------------------------------------------

    void BeginLanding(Position const& seal)
    {
        if (_phase != Phase::Waiting)
            return;
        _seal = seal;
        _phase = Phase::Jumping;
        _jumpMs = 0;
        me->SetReactState(REACT_PASSIVE);
        me->AttackStop();
        me->SetCombatMovement(false);
        float const dist = me->GetExactDist2d(seal.GetPositionX(), seal.GetPositionY());
        DungeonKit::JumpTo(me, seal, JumpSpeedXY(dist));
        Log("hm-defender-jump", Acore::StringFormat("statue={} dist={:.1f} speed={:.1f} tag={}", _statue, dist,
            JumpSpeedXY(dist), uint32(TAG_LANDING)));
    }

    bool Landed() const { return _phase == Phase::Fighting; }
    bool LandForced() const { return _landForced; }

    // Every end path (rule 6): the driver (bars, shapes, wards, bleeds, Frailty), the Cleave cones, the bars, every
    // add, his encounter. Safe twice.
    void Shutdown(char const* why)
    {
        if (_phase == Phase::Done)
            return;
        Summary(why);
        _phase = Phase::Done;
        _powers.Stop(me, why);
        _extras.Stop(me);                   // the Cleave cones, the kept bars, the totems (the adds go next)
        _adds.DespawnAll();
        Mechanic::EndEncounter(me);
        if (me->IsAlive())
        {
            me->AttackStop();
            me->SetReactState(REACT_PASSIVE);
        }
    }

    std::string TestState() const
    {
        return Acore::StringFormat("{} statue={} phase={} t={}s hp={:.0f}% totems={} | {} | {}",
            PitName(me->GetEntry()), _statue, uint32(_phase), _fightMs / 1000, me->GetHealthPct(),
            _extras.Totems(), _powers.Summary(), Defenders::SummaryLine(_extras.Counters()));
    }

    // ---- engine hooks -----------------------------------------------------------------------------------------------

    void AttackStart(Unit* who) override
    {
        if (_phase != Phase::Fighting)
            return;     // the jump: no chase, no swing
        ScriptedAI::AttackStart(who);
    }

    void MoveInLineOfSight(Unit* /*who*/) override
    {
    }

    void MovementInform(uint32 type, uint32 /*id*/) override
    {
        if (type == EFFECT_MOTION_TYPE && _phase == Phase::Jumping)
            Land(false);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_phase != Phase::Done && me->IsAlive() && LiveHardMode(me->GetMap()))
        {
            me->SetInCombatWithZone();      // the fight lives: he never leaves his seal
            return;
        }
        Shutdown("evade");
        ScriptedAI::EnterEvadeMode(why);
        me->DespawnOrUnsummon();
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "hm-defender-death", uint32(_fightMs), Acore::StringFormat("who={} statue={} killer={}",
            PitName(me->GetEntry()), _statue, killer ? killer->GetName() : "none"));
        Shutdown("death");
    }

    void JustSummoned(Creature* summon) override
    {
        _adds.Summon(summon);
        if (me->IsInCombat())
            DoZoneInCombat(summon);
        Mechanic::TrackUnit(me, summon);
        if (AtalalarionFight* fight = LiveHardMode(me->GetMap()))
            Mechanic::TrackUnit(fight->Boss(), summon);
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        _adds.Despawn(summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* /*killer*/) override
    {
        _extras.OnAddDied(summon);      // counted, a totem or skeleton forgotten, "hm-add-died" logged
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*school*/) override
    {
        if (_phase == Phase::Fighting)
            _powers.DamageTaken(me, attacker, damage);      // Loro's Shield Wall (75% less from his front)
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellCast(spell);
        _powers.OnSpellCast(me, spell);
        _extras.OnSpellCast(me, spell);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellFailed(spell);
        _powers.OnSpellFailed(me, spell);
        _extras.OnSpellFailed(me, spell);
    }

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (_phase == Phase::Jumping)
        {
            _jumpMs += diff;
            if (_jumpMs >= Tune::kJumpMs + Tune::kLandGraceMs)
                Land(true);
            return;
        }
        if (_phase != Phase::Fighting)
            return;
        if (!LiveHardMode(me->GetMap()))
        {
            Shutdown("orphan");
            me->DespawnOrUnsummon();
            return;
        }
        _extras.CheckBars(me);              // rule 86: every tick, before any gate
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        _powers.Update(me, diff);           // the driver's bar check, wards and clocks
        _extras.Update(me, diff);           // the kept kit's clock, bar check and totems
        if (_powers.Busy(me) || _extras.Busy(me))
            return;
        _extras.Act(me);
        if (!_powers.Busy(me) && !_extras.Busy(me))
            DoMeleeAttackIfReady();
    }

private:
    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), Acore::StringFormat("who={} {}", PitName(me->GetEntry()), detail));
    }

    // On his seal: rooted, his health, his kit armed, in combat on the boss's tank (rule 19).
    void Land(bool forced)
    {
        if (_phase != Phase::Jumping)
            return;
        float const off = me->GetExactDist2d(_seal.GetPositionX(), _seal.GetPositionY());
        if (forced || off > Tune::kSnapYd)
            me->NearTeleportTo(_seal.GetPositionX(), _seal.GetPositionY(), _seal.GetPositionZ(),
                _seal.GetOrientation());
        _landForced = forced;
        me->StopMoving();
        me->SetHomePosition(_seal);
        me->SetControlled(true, UNIT_STATE_ROOT);
        me->SetReactState(REACT_AGGRESSIVE);
        DungeonKit::Flex::SetHealth(me, Tune::kPitDefenderHealth, true);
        _phase = Phase::Fighting;
        _fightMs = 0;
        _fighting = true;

        // The signature (KT-ST's driver at D8's heroic values, its shapes inside the pit: rule 12; it appends its own
        // bot entries), then the kept kit (the kit's shared DefenderExtras at the heroic column; Renew on himself only:
        // in the pit his only ally is the boss, who is never renewed) and its entries.
        _powers.SetBounds(_bounds);
        _powers.Arm(me, PitKit(), SunkenTempleKit::PowerBit(_power), PitName(me->GetEntry()));
        SunkenTempleKit::DefenderExtrasHooks hooks;
        hooks.log = [this](std::string const& what, std::string const& detail) { Log(("hm-" + what).c_str(), detail); };
        hooks.barKey = kKey;
        _extras.Arm(me, _extraBits, true, _bounds, std::move(hooks));
        _extras.Describe(me);

        me->SetInCombatWithZone();
        if (AtalalarionFight* fight = LiveHardMode(me->GetMap()))
            if (Unit* tank = fight->Boss()->GetVictim())
            {
                me->GetThreatMgr().AddThreat(tank, 1.f, nullptr, true, true);
                AttackStart(tank);
            }
        Log("hm-defender-landed", Acore::StringFormat("statue={} forced={} off={:.1f} health={} powers={} extras={} "
            "tag={}", _statue, forced ? 1 : 0, off, me->GetMaxHealth(), uint32(SunkenTempleKit::PowerBit(_power)),
            uint32(_extraBits), uint32(TAG_LANDING)));
    }

    // Rule 156: one line a pit Defender (death or the fight's end), beside the driver's powers-summary.
    void Summary(char const* why)
    {
        if (!_fighting)
            return;
        _fighting = false;
        LogSummary(me, kKey, Acore::StringFormat("who={} statue={} end={} t={}s forced={} {} {}",
            PitName(me->GetEntry()), _statue, why, _fightMs / 1000, _landForced ? 1 : 0, _powers.Summary(),
            Defenders::SummaryLine(_extras.Counters())));
    }

    DefenderPower const _power = PowerOfPit(me->GetEntry()).value_or(DefenderPower::RendingStrikes);
    uint32 const _statue = StatueOfPit(me->GetEntry());
    uint8 const _extraBits = Defenders::ExtrasOf(StatueEntryOfPit(me->GetEntry()));
    SummonList _adds;
    BossMechanics::SpotBounds const _bounds;                // FloorBounds(kSlot): the pit (rule 12)
    SunkenTempleKit::DefenderPowers _powers;                // KT-ST's driver: the signature
    SunkenTempleKit::DefenderExtras _extras;                // the kit's driver: D8's kept stock kit and the counters
    Position _seal;
    Phase _phase = Phase::Waiting;
    uint32 _jumpMs = 0;
    uint64 _fightMs = 0;                    // ms since he landed
    bool _landForced = false;
    bool _fighting = false;
};

namespace
{
    npc_sunk_pit_defender_rework* PitAI(Creature* pit)
    {
        return pit && pit->IsAIEnabled ? dynamic_cast<npc_sunk_pit_defender_rework*>(pit->AI()) : nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The package
// ---------------------------------------------------------------------------------------------------------------------

class WardensReturnPackageImpl final : public AtalalarionRework::WardensReturnPackage
{
public:
    explicit WardensReturnPackageImpl(AtalalarionFight& fight)
        : _map(fight.Boss() ? fight.Boss()->GetMap() : nullptr), _inSeal(std::make_shared<std::atomic<uint8>>(0))
    {
        std::lock_guard<std::mutex> guard(PackagesLock());
        if (_map)
            Packages()[_map] = this;
    }

    ~WardensReturnPackageImpl() override
    {
        std::lock_guard<std::mutex> guard(PackagesLock());
        auto it = Packages().find(_map);
        if (it != Packages().end() && it->second == this)
            Packages().erase(it);
    }

    // The package on `map` (nullptr between pulls): `.dbtest` (the map's own thread).
    static WardensReturnPackageImpl* On(Map const* map)
    {
        std::lock_guard<std::mutex> guard(PackagesLock());
        auto it = Packages().find(map);
        return it == Packages().end() ? nullptr : it->second;
    }

    // ---- WardensReturnPackage ---------------------------------------------------------------------------------------

    void OnEngage(AtalalarionFight& fight) override
    {
        Creature* boss = fight.Boss();
        if (!boss || !fight.Heroic())
        {
            // The arming is heroic only (the instance's); a normal pull reaching here is the instance's bug.
            _inert = true;
            fight.Log("hm-inert", "not heroic: the plain fight runs");
            return;
        }
        fight.SetAutoChains(false);
        _players = DungeonKit::Flex::Count(boss);
        _baseHealth = BaseBeforeHardMode(boss->GetMaxHealth(), _players);
        DungeonKit::Flex::SetHealth(boss, Tune::kHealth, true);
        _taken.SetBounds(FloorBounds(kSlot));      // rule 12: the taken Spread and front judge stay in the pit
        _taken.Arm(boss, TakenKit(), 0, "atalalarion");
        AtalalarionFight* f = &fight;       // the boss's AI: valid until OnEnd, where the driver stops
        _taken.SetPctScale([f](float pct) { return f->ScaleHit(pct); });
        _landAt = Tune::kFirstLandMs;
        fight.Log("hm-engage", Acore::StringFormat("health={} base={} players={} auto-chains=0 first-land={}s "
            "next-land={}s hold={:.0f}%/{}s", boss->GetMaxHealth(), _baseHealth, _players, Tune::kFirstLandMs / 1000,
            Tune::kNextLandMs / 1000, Tune::kHoldPct, Tune::kHoldReleaseSinceBindMs / 1000));
    }

    void OnUpdate(AtalalarionFight& fight, uint32 diff) override
    {
        if (_inert)
            return;
        Creature* boss = fight.Boss();
        if (!boss || !boss->IsInWorld() || !boss->IsAlive())
            return;
        _taken.Update(boss, diff);
        UpdateLanding(fight, fight.ClockMs());
        UpdateHold(fight, diff);
    }

    void OnEnd(AtalalarionFight& fight, bool won) override
    {
        Creature* boss = fight.Boss();
        char const* why = won ? "won" : "end";
        if (npc_sunk_pit_defender_rework* ai = PitAI(Pit(boss)))
            ai->Shutdown(why);
        _clock.Clear();
        if (_inert || !boss)
            return;
        _taken.Stop(boss, why);
        for (uint32 feather : kFeatherSpells)
            boss->RemoveAurasDueToSpell(feather);
        if (!won && _baseHealth && boss->IsAlive())
            DungeonKit::Flex::SetHealth(boss, _baseHealth, true);
        LogSummary(boss, kKey, Acore::StringFormat("won={} t={}s {}", won ? 1 : 0, fight.ClockMs() / 1000,
            Describe()));
    }

    // Static entries for every pit Defender (the boss's data; D7 puts them in before anything edits it): first in
    // target priority, held at 20% until the boss stands in his seal and the bind is due (P4), his power's entries
    // and his kept kit's. The taken powers' entries come with each Take (the driver edits the boss's data). Bots never
    // arm a hard mode (rule 160); kept for mixed groups and the GM drill.
    void DescribeExtra(AtalalarionFight& fight, BossMechanics::Descriptor& d) override
    {
        if (!fight.Heroic())
            return;
        SunkenTempleKit::DefenderKit const kit = PitKit();
        for (std::size_t i = 0; i < kDefenderPowerCount; ++i)
        {
            DefenderPower const power = static_cast<DefenderPower>(i);
            uint32 const entry = PitEntry(power);
            DescribePit(d, entry, StatueAt(i));
            SunkenTempleKit::DescribePower(d, power, kit, entry);
            SunkenTempleKit::DefenderExtras::Describe(d, entry, Defenders::ExtrasOf(StatueEntryOfPit(entry)));
        }
    }

    std::string Describe() const override
    {
        return Acore::StringFormat("next={}/{} land-at={}s pit={} statue={} landed={} hold={} taken={:#x} | {}",
            _next, kDefenderPowerCount, _landAt / 1000, _pit.IsEmpty() ? "none" : "out", _pitStatue,
            _pitLanded ? 1 : 0, _holdOpen ? "released" : "on", uint32(_taken.Held()), SummaryLine(_c));
    }

    void OnChain(AtalalarionFight& fight, uint32 statue, bool bound) override
    {
        if (_inert || !bound)
            return;
        uint32 const cleared = _taken.ClearBleed(fight.Boss());
        if (cleared)
            fight.Log("hm-bleed-cleared", Acore::StringFormat("statue={} units={} tag={}", statue, cleared,
                uint32(Defenders::TAG_REND)));
    }

    void OnSpellCast(AtalalarionFight& fight, SpellInfo const* spell) override
    {
        if (!_inert)
            _taken.OnSpellCast(fight.Boss(), spell);
    }

    void OnSpellFailed(AtalalarionFight& fight, SpellInfo const* spell) override
    {
        if (!_inert)
            _taken.OnSpellFailed(fight.Boss(), spell);
    }

    void OnDamageTaken(AtalalarionFight& fight, Unit* attacker, uint32& damage) override
    {
        if (!_inert)
            _taken.DamageTaken(fight.Boss(), attacker, damage);     // the taken Shield Wall
    }

    // The chain is his death (S:1666): it falls into his seal, then the boss takes his power.
    void OnSummonDied(AtalalarionFight& fight, Creature* summon, Unit* killer) override
    {
        if (_inert || !summon)
            return;
        std::optional<DefenderPower> const power = PowerOfPit(summon->GetEntry());
        if (!power)
            return;
        Creature* boss = fight.Boss();
        uint32 const statue = StatueOfPit(summon->GetEntry());
        uint64 const now = fight.ClockMs();
        bool const current = summon->GetGUID() == _pit;
        uint64 const lived = current && _pitLanded && now >= _pitLandedAt ? now - _pitLandedAt : 0;
        bool const inSeal = fight.InSeal(statue);
        uint32 clip = 0;
        for (Player* p : fight.FightPlayers())
            if (p->GetExactDist2d(summon) <= Tune::kClipYd)
                ++clip;

        ChainResult const chain = fight.DropChain(statue, "defender");
        ++_c.died;
        if (chain == ChainResult::Bound)
            ++_c.bound;
        else if (chain == ChainResult::Missed)
            ++_c.missed;
        _c.clipMax = std::max(_c.clipMax, clip);
        _c.maxLivedS = std::max(_c.maxLivedS, uint32(lived / 1000));

        // He takes the power at its place in his 20 s cycle (Shield Wall and the Rending have no clock), and its
        // feather. The dead pit Defender stops being the descriptor mirror first (RF-1A MJ-1: his JustDied ended his
        // encounter; an edit now would make a new one on the corpse).
        if (boss && _taken.Mirror() == summon->GetGUID())
            _taken.MirrorDescriptorTo(boss, nullptr);
        std::optional<uint32> const first = TakenFirstMs(*power, fight.CycleMs());
        bool const took = boss && _taken.Take(boss, *power, first);
        if (took)
        {
            ++_c.taken;
            boss->AddAura(FeatherOf(*power), boss);
        }
        fight.Say(EMOTE_HM_TAKES, summon);
        bool const last = current && _next >= kDefenderPowerCount;
        bool const fast = current && FastKill(lived);
        if (fast)
            ++_c.fast;
        if (last)
            fight.Say(YELL_HM_LAST);
        else if (fast)
            fight.Say(YELL_HM_FAST);

        fight.Log("hm-defender-died", Acore::StringFormat("who={} statue={} lived={}s chain={} in-seal={} took={} "
            "first={}ms killer={} current={} tag={}", PitName(summon->GetEntry()), statue, lived / 1000,
            chain == ChainResult::Bound ? "bound" : (chain == ChainResult::Missed ? "missed" : "refused"),
            inSeal ? 1 : 0, took ? 1 : 0, first.value_or(0), killer ? killer->GetName() : "none", current ? 1 : 0,
            uint32(TAG_HELD)));
        fight.Log("hm-clip", Acore::StringFormat("who={} within={:.0f}yd members={} tag={}",
            PitName(summon->GetEntry()), Tune::kClipYd, clip, uint32(TAG_CLIP)));
        fight.Log("hm-feathers", Acore::StringFormat("taken={:#x} feathers={} fury={:.0f}% unbound={} tag={}",
            uint32(_taken.Held()), _c.taken, fight.FuryPct(), fight.UnboundStacks(), uint32(TAG_FEATHERS)));

        if (!current)
            return;
        _pit.Clear();
        _pitLanded = false;
        _pitStatue = 0;
        _holdOpen = false;
        _landAt = _next < kDefenderPowerCount ? now + Tune::kNextLandMs : 0;
    }

    bool Busy(AtalalarionFight& fight) override
    {
        return !_inert && _taken.Busy(fight.Boss());
    }

    // The taken Rending (S:1677, R-1 GC M1, ruling #6 A): every landed swing of his stacks the bleed on its victim
    // (the kit's RendingStrike with no Strike spell; uncapped on heroic, the aura's 255 at most); a bind clears it
    // (OnChain). A log line at the first stack and every fifth, at the cap once (RB-121, RF-1A NT-1). D7 calls it
    // for his own swing on his victim only (RF-1A MN-1: never a split share of it).
    void OnMeleeHit(AtalalarionFight& fight, Unit* victim) override
    {
        if (_inert || !victim || !_taken.Holds(DefenderPower::RendingStrikes))
            return;
        uint32 const stacks = SunkenTempleKit::RendingStrike(fight.Boss(), _taken.Kit().rending, victim);
        if (!stacks)
            return;
        ++_c.rendSwings;
        _c.rendMax = std::max(_c.rendMax, stacks);
        uint32 const cap = SunkenTempleKit::RendingStacksAfter(255u, _taken.Kit().rending.maxStacks);
        if (!RendLogged(stacks, _c.rendLogged, cap))
            return;
        _c.rendLogged = stacks;
        fight.Log("hm-rend", Acore::StringFormat("victim={} stacks={} swings={} max={} tag={}", victim->GetName(),
            stacks, _c.rendSwings, _c.rendMax, uint32(Defenders::TAG_REND)));
    }

    // ---- `.dbtest sunk atalhm` -------------------------------------------------------------------------------------

    // The next landing now (its jump starts at once). Empty: done; else why not.
    std::string ForceLanding(AtalalarionFight& fight)
    {
        if (_inert)
            return "the package is inert (not heroic).";
        if (!_pit.IsEmpty())
            return "a pit Defender is already out: kill him first.";
        if (_next >= kDefenderPowerCount)
            return "all six pit Defenders have come.";
        _landAt = fight.ClockMs() + Tune::kJumpMs;
        return "";
    }

    std::string PitState(Creature* boss) const
    {
        npc_sunk_pit_defender_rework* ai = PitAI(Pit(boss));
        return ai ? ai->TestState() : (_pit.IsEmpty() ? "none" : "gone");
    }

private:
    Creature* Pit(Creature* boss) const
    {
        return boss && !_pit.IsEmpty() ? ObjectAccessor::GetCreature(*boss, _pit) : nullptr;
    }

    // The hold (P4): on while he is below 20% and either the boss is outside his seal or the bind is not yet due.
    BossMechanics::Condition HoldWhen(uint32 statue) const
    {
        std::shared_ptr<std::atomic<uint8>> const mask = _inSeal;
        uint8 const bit = statue >= 1 && statue <= kStatueCount ? uint8(1u << (statue - 1)) : 0;
        return BossMechanics::Condition::AllOf({
            BossMechanics::Condition::BelowPct(Tune::kHoldPct),
            BossMechanics::Condition::AnyOf({
                _clock.HeldUntilWithin(Tune::kHoldWindowMs),
                BossMechanics::Condition::Custom([mask, bit](Unit const*) { return (mask->load() & bit) == 0; }),
            }),
        });
    }

    // A pit Defender's own target and hold entries.
    void DescribePit(BossMechanics::Descriptor& d, uint32 entry, uint32 statue) const
    {
        d.targets.push_back(BossMechanics::TargetEntry(entry, Tune::kTargetPitDefender, BossMechanics::Who::Dps));
        d.holds.push_back(BossMechanics::HoldEntry::Attacks(entry, 0, HoldWhen(statue)));
    }

    void UpdateLanding(AtalalarionFight& fight, uint64 now)
    {
        if (_pit.IsEmpty())
        {
            if (_landAt && _next < kDefenderPowerCount && now >= JumpStartAt(_landAt))
                Launch(fight, now);
            return;
        }
        if (_pitLanded)
            return;
        Creature* pit = Pit(fight.Boss());
        if (!pit || !pit->IsAlive())
        {
            // Gone in the air without dying through the boss's hook (a despawn): the same Defender comes again.
            fight.Log("hm-defender-lost", Acore::StringFormat("statue={}", _pitStatue));
            _pit.Clear();
            _pitStatue = 0;
            if (_next)
                --_next;
            _landAt = now + Tune::kJumpMs;
            return;
        }
        npc_sunk_pit_defender_rework* ai = PitAI(pit);
        if (ai && ai->Landed())
            OnLanded(fight, pit, *ai, now);
    }

    // His jump from his statue's ledge to his seal.
    void Launch(AtalalarionFight& fight, uint64 now)
    {
        uint32 const statue = StatueAt(_next);
        DefenderPower const power = static_cast<DefenderPower>(_next);
        uint32 const entry = PitEntry(power);
        Point3 const& ledge = kDefenderSpots[statue - 1];
        Creature* pit = fight.Summon(entry, Position(ledge.x, ledge.y, ledge.z, ledge.o), 0, false);
        npc_sunk_pit_defender_rework* ai = PitAI(pit);
        if (!ai)
        {
            ++_c.landRefused;
            if (pit)
                pit->DespawnOrUnsummon();
            _landAt = now + Tune::kJumpMs + 1000;
            fight.Log("hm-landing-refused", Acore::StringFormat("who={} statue={} summoned={} (retry in 1 s)",
                SunkenTempleKit::DefenderName(power), statue, pit ? 1 : 0));
            return;
        }
        ++_next;
        _pit = pit->GetGUID();
        _pitStatue = statue;
        _pitLanded = false;
        _landAt = 0;
        Mechanic::TrackUnit(fight.Boss(), pit);
        Point3 const& seal = kSeals[statue - 1];
        float const facing = Position::NormalizeOrientation(std::atan2(kPitCenter.y - seal.y, kPitCenter.x - seal.x));
        ai->BeginLanding(Position(seal.x, seal.y, seal.z, facing));
        fight.Log("hm-jump", Acore::StringFormat("who={} statue={} order={} tag={}",
            SunkenTempleKit::DefenderName(power), statue, _next, uint32(TAG_LANDING)));
    }

    void OnLanded(AtalalarionFight& fight, Creature* pit, npc_sunk_pit_defender_rework const& ai, uint64 now)
    {
        _pitLanded = true;
        _pitLandedAt = now;
        ++_c.landed;
        if (ai.LandForced())
            ++_c.landForced;
        uint32 const statue = _pitStatue;
        bool const lit = fight.LightSeal(statue, "defender", 0);
        fight.SetNextSeal(statue);
        fight.Say(YELL_HM_LANDS, pit);

        // His own encounter (the driver's and the Cleave's shapes make one; the bots read the nearest): it says what
        // the boss's data says of him (his target and hold entries, this package's), and the powers the boss has taken
        // so far and takes while he stands (the kit's descriptor mirror, F-1a: one descriptor owner).
        uint32 const entry = pit->GetEntry();
        Mechanic::EditDescriptor(pit, [this, entry, statue](BossMechanics::Descriptor& d)
        {
            DescribePit(d, entry, statue);
        });
        _taken.MirrorDescriptorTo(fight.Boss(), pit);
        fight.Log("hm-landed", Acore::StringFormat("who={} statue={} seal-lit={} since-bind={}s fury={:.0f}% "
            "health={} seal-tag={} tag={}", PitName(entry), statue, lit ? 1 : 0, fight.MsSinceBind() / 1000,
            fight.FuryPct(), pit->GetMaxHealth(), uint32(TAG_SEAL), uint32(TAG_LANDING)));
    }

    // The hold's inputs: the seal mask (he stands in a lit seal) and the beat (26 s since the last bind).
    void UpdateHold(AtalalarionFight& fight, uint32 diff)
    {
        _holdPollMs += diff;
        if (_holdPollMs < Tune::kHoldPollMs)
            return;
        _holdPollMs = 0;
        uint8 mask = 0;
        for (uint32 s = 1; s <= kStatueCount; ++s)
            if (fight.SealLit(s) && fight.InSeal(s))
                mask |= uint8(1u << (s - 1));
        _inSeal->store(mask);
        uint64 const since = fight.MsSinceBind();
        _clock.SetNextBeat(HoldBeatInMs(since));
        if (!_pitLanded || !_pitStatue)
            return;
        bool const inSeal = (mask & (1u << (_pitStatue - 1))) != 0;
        bool const open = HoldReleased(inSeal, since);
        if (open == _holdOpen)
            return;
        _holdOpen = open;
        if (open)
            ++_c.holdsReleased;
        Creature* pit = Pit(fight.Boss());
        fight.Log(open ? "hm-hold-release" : "hm-hold-on", Acore::StringFormat("statue={} in-seal={} since-bind={}s "
            "defender={:.0f}% tag={}", _pitStatue, inSeal ? 1 : 0, since / 1000, pit ? pit->GetHealthPct() : 0.f,
            uint32(TAG_HELD)));
    }

    Map const* _map = nullptr;
    bool _inert = false;
    uint32 _players = 0;
    uint32 _baseHealth = 0;
    SunkenTempleKit::DefenderPowers _taken;         // the powers he takes (KT-ST's driver on TakenKit)
    std::size_t _next = 0;                          // the next landing (0 to 5); 6: all came
    uint64 _landAt = 0;                             // fight clock of the next landing (0: none due)
    ObjectGuid _pit;                                // the pit Defender out now
    uint32 _pitStatue = 0;
    bool _pitLanded = false;
    uint64 _pitLandedAt = 0;
    SunkenTempleRework::BeatClock _clock;           // the hold's beat: 26 s since the last bind
    std::shared_ptr<std::atomic<uint8>> _inSeal;    // bit s-1: he stands in seal s (lit)
    uint32 _holdPollMs = 0;
    bool _holdOpen = false;
    Counters _c;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk atalhm <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return SunkenTempleTest::ShowBossInfo(handler, WardensReturn::kEntry, WardensReturn::kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = SunkenTempleTest::GmInstance(handler);
        if (!instance)
            return false;
        SunkenTempleTest::PrintRunState(handler, instance);
        Map* map = handler->GetPlayer()->GetMap();
        AtalalarionRework::AtalalarionFight* fight = AtalalarionRework::FindAtalalarionFight(map);
        handler->PSendSysMessage("package registered {}; fight live {}; hard mode pull {}",
            AtalalarionRework::WardensReturnRegistered() ? 1 : 0, fight ? 1 : 0, fight && fight->HardMode() ? 1 : 0);
        if (WardensReturnPackageImpl* package = WardensReturnPackageImpl::On(map))
        {
            handler->PSendSysMessage("The Wardens Return: {}", package->Describe());
            handler->PSendSysMessage("pit Defender: {}", package->PitState(fight ? fight->Boss() : nullptr));
        }
        return true;
    }

    bool HandleLand(ChatHandler* handler)
    {
        if (!SunkenTempleTest::GmInstance(handler))
            return false;
        Map* map = handler->GetPlayer()->GetMap();
        AtalalarionFight* fight = LiveHardMode(map);
        WardensReturnPackageImpl* package = WardensReturnPackageImpl::On(map);
        if (!fight || !package)
        {
            handler->SendErrorMessage("No hard mode fight: arm it (the sixth statue on heroic, or `.dbtest sunk atal "
                "hardmode`) and pull Atal'alarion first.");
            return false;
        }
        std::string const why = package->ForceLanding(*fight);
        if (!why.empty())
        {
            handler->SendErrorMessage("{}", why);
            return false;
        }
        handler->PSendSysMessage("The next pit Defender jumps now.");
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "land",  HandleLand,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_atalalarion_hard_mode_rework()
{
    AtalalarionRework::RegisterWardensReturn([](AtalalarionFight& fight)
        -> std::unique_ptr<AtalalarionRework::WardensReturnPackage>
    {
        return std::make_unique<WardensReturnPackageImpl>(fight);
    });
    RegisterDungeonReworkCreatureAI(npc_sunk_pit_defender_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(WardensReturn::kKey, TestCommands());
}
