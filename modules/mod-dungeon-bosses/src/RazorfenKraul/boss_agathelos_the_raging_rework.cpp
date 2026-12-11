/*
 * mod-dungeon-bosses, Razorfen Kraul D6: Agathelos the Raging (4422), the boar behind the ward door. Build spec
 * docs/dungeons/razorfen-kraul-rework.md "Agathelos the Raging" (S:782-917, Build spec 896-917), rulings 21-23;
 * handoff section 3.5 D6 digest, 3.6, 3.8, 3.9 drill row 7, section 10 (every s7 decision A). Bound by apps/dbc-tools
 * source/npcs/razorfen_kraul/agathelos_the_raging.py and the S0 rev (ScriptName, AIName '', the stock SmartAI rows
 * dropped); pure rules AgathelosLogic.h (tests/razorfen_kraul_agathelos_test.cpp).
 *
 *   AT0 The walk (s7 #14 A, #24 A): the door's stock SmartAI (kept) sends SetData(1, 0) every 5 s once no Ward Keeper
 *       is within 50 yd; the first call while Penned walks him (RazorfenKraulKit::Walker) to the hall center (2081,
 *       1995), the instance saves Walking then AtStop (DC-RFK's door wait reads it). Repeats, and calls in combat, are
 *       ignored. His pen patrol (path 874860) is switched off for good at the walk's start, and his home is the stop,
 *       so an evade or a reload never takes him back into the pen.
 *   AT1 Rage (the kit's PowerMeter on his rage bar): +4 a second (+8 from 25% health, with the stock frenzy emote);
 *       -30 for each big attack taken on purpose. At 100 he Rampages: normal 30% to everyone, +10 for each Rampage in
 *       a row with no taken attack between (cap 50); heroic 40%, +20 for each one before it (no cap, no reset); 10 s
 *       of 50% faster attacks; the bar empties. Seething: every 3 s, 1% per 20 Rage (heroic 2%).
 *   AT2 Gore: first at 8 s, then every 20 s: a 4 yd circle 10-15 yd from him on clean floor (CleanSpot, rim included;
 *       the lunge's lane must reach it: LaneCharge, rule 91), a 3 s bar (must land), then the lunge through it. Each
 *       player in it at the resolve: 40% (a marked taker double) / 60% + 50% per mark, a bleed of 3% a second for 6 s,
 *       marked. Rage -30: normal when an unmarked taker was in it, heroic when anyone was. Nobody: nothing.
 *   AT3 Tusk Sweep: first at 18 s, then every 20 s: a 2.5 s bar at the tank, a 3 yd Soak of 2 on him (the bot tank
 *       holds the facing). 60% / 120% split evenly among everyone in it, heroic each share +50% per mark of its
 *       taker. The tank's own hits never mark him; his partners are marked. Rage -30 when two or more share it
 *       (normal: with an unmarked partner). Heroic from 50%: the Sweep rides every Gore (one 3 s bar, together).
 *   AT4 Left for Dead: normal a 25 s mark (a marked taker is hit double and spends no Rage); heroic a permanent stack
 *       (+50% each to the next take; the tank only from a Gore, s7 #28 A). Each mark knocks down for 2 s.
 *   Bots (s7 #29 A, BM-R1 F46/F47): the Gore is a one-seat Soak, most health first in 10% bands (heroic fewest marks
 *   first), the tank last, the marked kept out on normal; the Sweep is a Soak of 2 with HoldTankFacing. No kill order,
 *   interrupt list or dispel list (Left for Dead is not dispellable).
 *
 * Every firing logs one INFO line "razorfen-kraul-build agathelos <mechanic> ... hp=<pct> t=<s>"; `.dbtest kraul
 * agathelos info|state|gore|sweep|rampage|rage <n>` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock SmartAI rows are dropped by the S0 rev and replaced
 * here).
 */

#include "AgathelosLogic.h"
#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitRaidUnits.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "ThreatManager.h"
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;
using namespace RazorfenKraulAgathelos;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using DungeonKit::Vec2;

namespace
{
    char constexpr kKey[] = "agathelos";

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // The bars (must land: InterruptFlags 0, rule 86: the kit's latch).
    constexpr DungeonKit::BarSpec kGoreBar{ .spell = SPELL_AT_GORE_BAR, .tag = TAG_AT_GORE_BAR, .name = "gore" };
    constexpr DungeonKit::BarSpec kSweepBar{ .spell = SPELL_AT_SWEEP_BAR, .tag = TAG_AT_SWEEP_BAR, .name = "sweep" };
}

struct boss_agathelos_the_raging_rework : public BossAI
{
    explicit boss_agathelos_the_raging_rework(Creature* creature)
        : BossAI(creature, BOSS_AGATHELOS), _arena(AgathelosArena(), LeashOptions(kKey)), _room(AgathelosArena()),
        _clean(BOSS_AGATHELOS)
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        _Reset();
        Cleanup();
        _walker.Stop(me);
        HoldAtStop();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        _walker.Stop(me);   // pulled on his way out: he fights where he is (off the hall the leash takes him home)
        Cleanup();          // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_AGATHELOS;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Mechanic::Describe(me, BossMechanics::Descriptor());   // no kill order, interrupt or dispel list
        DungeonKit::MeterSpec meter;
        meter.power = POWER_RAGE;
        meter.max = Tune::kRageMax;
        _meter.Begin(me, meter);
        _goreDue = Tune::kGoreFirstMs;
        _sweepDue = Tune::kSweepFirstMs;
        Mechanic::NoteNextCastIn(me, SPELL_AT_GORE_BAR, Ms(_goreDue));
        Mechanic::NoteNextCastIn(me, SPELL_AT_SWEEP_BAR, Ms(_sweepDue));
        OnBossPull(me, kKey);
        Log("engage", Acore::StringFormat("by={} at=({:.1f}, {:.1f}, {:.1f}) walk={}", who ? who->GetName() : "none",
            me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(),
            instance ? instance->GetData(DATA_AGATHELOS_WALK) : 0));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        _walker.Stop(me);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    // An evade on his way out: his home is already the stop, so reaching it ends the walk.
    void JustReachedHome() override
    {
        BossAI::JustReachedHome();
        if (!instance || instance->GetData(DATA_AGATHELOS_WALK) != WALK_WALKING)
            return;
        me->SetFacingTo(kAgathelosStop.o);
        instance->SetData(DATA_AGATHELOS_WALK, WALK_AT_STOP);
        DungeonKit::LogMechanic(kLogDungeon, kKey, "walk", "at-stop (home after an evade)");
    }

    void JustDied(Unit* killer) override
    {
        Log("death", Acore::StringFormat("gores={} taken={} sweeps={} shared={} spent={} rampages={} marks={} "
            "killer={}", _gores, _goresTaken, _sweeps, _sweepsShared, _spent, _rage.Rampages(), _marks,
            killer ? killer->GetName() : "none"));
        Cleanup();
        _walker.Stop(me);
        BossAI::JustDied(killer);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        BossAI::MovementInform(type, id);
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

    // ----------------------------------------------------------------------------------------------------------------
    // AT0 The walk
    // ----------------------------------------------------------------------------------------------------------------

    // The door's SmartAI (kept, s7 #14 A) sends SetData(1, 0) every 5 s once the Ward Keepers are dead (`.dbtest
    // kraul door open` too): the first call while Penned walks him from his pen to his stop (s7 #24 A); the instance
    // saves the state (Walking, then AtStop); a reload past Penned is the instance's (it places him at the stop).
    void SetData(uint32 id, uint32 /*value*/) override
    {
        if (id != kAgathelosWalkDataId || !me->IsAlive() || me->IsInCombat() || !instance
            || instance->GetData(DATA_AGATHELOS_WALK) != WALK_PENNED || _walker.Active())
            return;
        Position const stop = StopOnFloor(me);
        // The pen patrol (MovementType 2, path 874860) ends for good: the walk's point move sits on the active slot,
        // and when it ends the idle slot must not walk him back into the pen.
        PenPatrolOff("walk");
        RazorfenKraulKit::WalkSpec spec;
        spec.reach = 1.5f;
        spec.stuckMs = Tune::kWalkStuckMs;     // 20 s with no progress: placed at the stop (R-1-FW m-2)
        spec.combatMovementOff = false;
        spec.onArrive = [](Creature* walker, WorldObject* /*target*/)
        {
            walker->SetHomePosition(walker->GetPosition());
            walker->SetFacingTo(kAgathelosStop.o);
            if (InstanceScript* script = walker->GetInstanceScript())
                script->SetData(DATA_AGATHELOS_WALK, WALK_AT_STOP);
            DungeonKit::LogMechanic(kLogDungeon, kKey, "walk", Acore::StringFormat("at-stop ({:.1f}, {:.1f}, {:.1f})",
                walker->GetPositionX(), walker->GetPositionY(), walker->GetPositionZ()));
        };
        spec.onStuck = [](Creature* walker)
        {
            // The walk out of the pen stopped closing on the stop (no path, shoved off it): he is put there, as the
            // instance does on a reload, so the hall's fight and the DC's wait never hang on the walk.
            if (!walker || !walker->IsAlive() || walker->IsInCombat())
                return;
            Position const at = StopOnFloor(walker);
            float const from = walker->GetExactDist2d(at.GetPositionX(), at.GetPositionY());
            walker->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), at.GetOrientation());
            walker->SetHomePosition(at);
            if (InstanceScript* script = walker->GetInstanceScript())
                script->SetData(DATA_AGATHELOS_WALK, WALK_AT_STOP);
            DungeonKit::LogMechanic(kLogDungeon, kKey, "walk", Acore::StringFormat("at-stop (stuck {}s, placed from "
                "{:.1f} yd)", Tune::kWalkStuckMs / 1000, from));
        };
        if (!_walker.StartAt(me, stop, spec))
            return;
        me->SetHomePosition(stop);  // an evade on the way out ends at the stop, never in the pen
        instance->SetData(DATA_AGATHELOS_WALK, WALK_WALKING);
        DungeonKit::LogMechanic(kLogDungeon, kKey, "walk", Acore::StringFormat("start to=({:.1f}, {:.1f}, {:.1f})",
            stop.GetPositionX(), stop.GetPositionY(), stop.GetPositionZ()));
    }

    // His stop with the floor's height under it (the stock walk end's z within 3 yd of the floor).
    static Position StopOnFloor(Creature const* me)
    {
        Position stop(kAgathelosStop.x, kAgathelosStop.y, kAgathelosStop.z, kAgathelosStop.o);
        float const floor = me->GetMapHeight(stop.GetPositionX(), stop.GetPositionY(), stop.GetPositionZ() + 2.f);
        if (floor > INVALID_HEIGHT && std::fabs(floor - stop.GetPositionZ()) < 3.f)
            stop.m_positionZ = floor;
        return stop;
    }

    // Past Penned (walked, or placed at the stop by the instance on a reload) his idle movement is standing still.
    void HoldAtStop()
    {
        if (!instance || !me->IsAlive() || instance->GetData(DATA_AGATHELOS_WALK) == WALK_PENNED)
            return;
        PenPatrolOff("past-penned");
    }

    void PenPatrolOff(char const* why)
    {
        if (me->GetDefaultMovementType() == IDLE_MOTION_TYPE)
            return;
        me->SetDefaultMovementType(IDLE_MOTION_TYPE);
        me->GetMotionMaster()->MoveIdle();
        DungeonKit::LogMechanic(kLogDungeon, kKey, "patrol-off", why);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The tick
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!me->IsInCombat())
        {
            _walker.Update(me, diff);     // the walk to his stop (out of combat)
            HoldAtStop();
        }
        if (!UpdateVictim())
            return;
        if (auto r = _bars.Check(me))     // every tick, before the gate (rule 86; R-1-B n4)
            OnBarEnded(*r);
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off his hall, or nobody on it for 10 s: evading

        TickRage(diff);
        TickSeething(diff);
        if (!_enraged && Enraged(me->GetHealthPct()))
            Enrage();
        if (!_together && Together(_heroic, me->GetHealthPct()))
        {
            _together = true;
            _sweepDue = _goreDue;
            Log("together", "from 50%: the Gore and the Sweep come together");
        }

        if (_charge.Running())
        {
            RazorfenKraulKit::ChargeStep const step = _charge.Update(me, diff);
            if (step == RazorfenKraulKit::ChargeStep::Arrived || step == RazorfenKraulKit::ChargeStep::TimedOut)
                AfterLunge(step == RazorfenKraulKit::ChargeStep::TimedOut);
            else
                return;     // mid-lunge: no swing, no bar
        }

        if (_bars.Busy(me))
            return;     // he stops only for his bars
        if (_clockMs >= _goreDue)
            StartGore();
        else if (!_together && _clockMs >= _sweepDue)
            StartSweep();
        if (!_bars.Busy(me) && !_charge.Running())
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AT1 Rage, Rampage, Seething, the frenzy
    // ----------------------------------------------------------------------------------------------------------------

    void TickRage(uint32 diff)
    {
        _rageMs += diff;
        while (_rageMs >= Tune::kRageTickMs)
        {
            _rageMs -= Tune::kRageTickMs;
            if (_rage.Gain(_enraged))
                Rampage();
            _meter.Set(me, _rage.Value());
            _meter.Reassert(me);
        }
    }

    void TickSeething(uint32 diff)
    {
        _seethingMs += diff;
        if (_seethingMs < Tune::kSeethingEveryMs)
            return;
        _seethingMs = 0;
        float const pct = SeethingPct(_heroic, _rage.Value());
        if (pct <= 0.f)
            return;
        uint32 hit = 0;
        for (Player* p : FightPlayers())
        {
            Hit(p, SPELL_AT_SEETHING, pct);
            ++hit;
        }
        Log("seething", Acore::StringFormat("rage={} pct={:.0f} hit={}", _rage.Value(), pct, hit));
    }

    void Rampage()
    {
        uint32 const streak = _rage.Streak();
        float const pct = _rage.Rampage(_heroic);
        DoCastSelf(SPELL_AT_RAMPAGE, true);
        Talk(EMOTE_AT_RAMPAGE);
        uint32 hit = 0;
        for (Player* p : FightPlayers())
        {
            Hit(p, SPELL_AT_RAMPAGE_HIT, pct);
            ++hit;
        }
        Log("rampage", Acore::StringFormat("n={} streak={} pct={:.0f} hit={} haste={}ms", _rage.Rampages(), streak,
            pct, hit, Tune::kRampageHasteMs));
    }

    void Enrage()
    {
        _enraged = true;
        Talk(EMOTE_AT_FRENZY);
        DoCastSelf(SPELL_AT_FRENZY, true);
        Log("frenzy", Acore::StringFormat("rage per second {} -> {}", RagePerSec(false), RagePerSec(true)));
    }

    void SpendRage(char const* what)
    {
        uint32 const before = _rage.Value();
        _rage.Spend();
        _meter.Set(me, _rage.Value());
        ++_spent;
        Log("spend", Acore::StringFormat("by={} rage {} -> {}", what, before, _rage.Value()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AT2 Gore
    // ----------------------------------------------------------------------------------------------------------------

    struct GoreSpot
    {
        Position at;
        RazorfenKraulKit::LanePlan plan;
        bool reaches = false;
    };

    RazorfenKraulKit::LaneChargeSpec LungeSpec() const
    {
        RazorfenKraulKit::LaneChargeSpec spec;
        spec.strike.overrun = Tune::kLungeOverrunYd;
        spec.room = &_room;
        spec.rayYd = Tune::kLungeRayYd;
        spec.speed = Tune::kLungeSpeed;
        return spec;
    }

    // Rules 82, 88, 89, 91: a candidate's whole circle (center and rim) is clean floor in the hall and off the live
    // Sweep circle, and the lunge's lane reaches it; uniform among those (rule 27); else a clean one whose lane falls
    // short (logged); else none (rule 15: again in 1 s).
    std::optional<GoreSpot> PickGoreSpot()
    {
        RazorfenKraulKit::LaneChargeSpec const spec = LungeSpec();
        float const z = me->GetPositionZ();
        std::vector<GoreSpot> reach;
        std::vector<GoreSpot> shortLane;
        for (Vec2 const& c : GoreRing(DungeonKit::PlaneOf(me), frand(0.f, DungeonKit::kTwoPi)))
        {
            Position p(c.x, c.y, z, 0.f);
            float const floor = me->GetMapHeight(c.x, c.y, z + 2.f);
            if (floor > INVALID_HEIGHT && std::fabs(floor - z) < 3.f)
                p.m_positionZ = floor;
            if (!_clean.Clean(me, p, Tune::kGoreRadiusYd))
                continue;
            bool rim = true;
            for (Vec2 const& r : GoreRim(c))
                if (!_clean.Clean(me, Position(r.x, r.y, p.GetPositionZ(), 0.f)))
                {
                    rim = false;
                    break;
                }
            if (!rim)
                continue;
            RazorfenKraulKit::LanePlan const plan = _charge.Plan(me, p, spec);
            if (!plan.valid)
                continue;
            (plan.reaches ? reach : shortLane).push_back({ p, plan, plan.reaches });
        }
        std::vector<GoreSpot> const& from = !reach.empty() ? reach : shortLane;
        if (from.empty())
            return std::nullopt;
        return from[urand(0, uint32(from.size() - 1))];
    }

    void StartGore()
    {
        if (FightPlayers().empty())
        {
            _goreDue = _clockMs + Tune::kRetryMs;
            return;
        }
        bool const together = _together;
        if (together && !RegisterSweep(Tune::kGoreWarnMs))
            Log("sweep-none", "no Sweep spot with the Gore (it goes alone)");
        std::optional<GoreSpot> const spot = PickGoreSpot();
        if (!spot)
        {
            CancelSweep();
            Log("gore-none", "no clean Gore spot on the ring (rule 15: again in 1 s)");
            _goreDue = _clockMs + Tune::kRetryMs;
            return;
        }
        DungeonKit::BarStart const start = _bars.Start(me, nullptr, kGoreBar);
        if (start != DungeonKit::BarStart::Started)
        {
            CancelSweep();
            _goreDue = _clockMs + DungeonKit::BarLatch::RetryMs(kGoreBar);
            return;
        }
        me->SetFacingTo(spot->plan.bearing);

        BossMechanics::Ordering order;              // BM-R1 F46, F47 (s7 #29 A): most health, the tank last
        order.mostHealthBandPct = Tune::kHealthBandPct;
        order.roleLast = BossMechanics::Role::Tank;
        BossMechanics::Eligibility who;
        who.playersOnly = true;
        if (_heroic)
        {
            order.auraSpell = SPELL_AT_LEFT_FOR_DEAD_H;     // fewest marks first, then most health
            order.ascending = true;
        }
        else
            who.excludeAuras.push_back(SPELL_AT_LEFT_FOR_DEAD);
        MechanicRef ref = Mechanic::Soak(me, BossMechanics::Anchor(spot->at), Tune::kGoreRadiusYd, 1,
            Ms(Tune::kGoreWarnMs));
        ref.Eligible(who).Order(order).Color(BossMechanics::Color::Blue).Within(FloorBounds(BOSS_AGATHELOS))
            .Tag(GoreTag(_heroic)).OnResolve(OnAgathelos([](boss_agathelos_the_raging_rework& ai,
                BossMechanics::ResolveResult const& r)
            {
                ai.GoreResolved(r);
            }));
        if (!_heroic)
            ref.KeepOutIneligible();
        _gore = Gore();
        _gore.active = true;
        _gore.together = together;
        _gore.at = spot->at;
        _gore.plan = spot->plan;
        _gore.handle = ref.Handle();
        ++_gores;
        Talk(EMOTE_AT_GORE);
        _goreDue = NextBeat(_goreDue, _clockMs, Tune::kGoreEveryMs);
        if (_together)
            _sweepDue = _goreDue;
        Mechanic::NoteNextCastIn(me, SPELL_AT_GORE_BAR, Ms(_goreDue - _clockMs));
        Log("gore", Acore::StringFormat("n={} spot=({:.1f}, {:.1f}, {:.1f}) dist={:.1f} lane={:.1f} reach={} "
            "together={} drawn={} tag={}", _gores, spot->at.GetPositionX(), spot->at.GetPositionY(),
            spot->at.GetPositionZ(), spot->plan.aimDist, spot->plan.length, spot->reaches ? 1 : 0, together ? 1 : 0,
            _gore.handle ? 1 : 0, GoreTag(_heroic)));
    }

    // The registry's resolve (rule 2: the boss owns the hit): every player in the circle took it.
    void GoreResolved(BossMechanics::ResolveResult const& r)
    {
        if (!_gore.handle || r.mechanicId != _gore.handle.id)
            return;     // cancelled, or an older Gore (the lunge may already be running: the take is judged here)
        _gore.resolved = true;
        _gore.handle = MechanicHandle();
        std::vector<Player*> takers;
        Vec2 const at{ _gore.at.GetPositionX(), _gore.at.GetPositionY() };
        for (Player* p : FightPlayers())
            if (InCircle(at, _gore.at.GetPositionZ(), Tune::kGoreRadiusYd, Tune::kGoreZYd, DungeonKit::PlaneOf(p),
                p->GetPositionZ()))
                takers.push_back(p);
        Outcome const o = GoreOutcome(_heroic, TakersOf(takers));
        Apply(o, takers, SPELL_AT_GORE_HIT, true);
        if (!takers.empty())
            ++_goresTaken;
        if (o.spendsRage)
            SpendRage("gore");
        Log("gore-resolve", Acore::StringFormat("takers={} [{}] claimed={} spent={} rage={}", takers.size(),
            Names(takers, o), r.count, o.spendsRage ? 1 : 0, _rage.Value()));
    }

    // The bar landed: the lunge through the circle (rule 91: a straight scripted run; the kit clears the
    // no-pathfinding state on every exit).
    void Lunge()
    {
        if (!_gore.active)
            return;
        RazorfenKraulKit::LaneChargeSpec const spec = LungeSpec();
        bool const ran = _charge.Launch(me, _gore.plan, spec);
        if (ran)
            DoCastSelf(SPELL_AT_LUNGE_LOOK, true);
        Log("lunge", Acore::StringFormat("ran={} to=({:.1f}, {:.1f}) length={:.1f} resolved={}", ran ? 1 : 0,
            _gore.plan.end.x, _gore.plan.end.y, _gore.plan.length, _gore.resolved ? 1 : 0));
        if (!ran)
            AfterLunge(false);
    }

    void AfterLunge(bool timedOut)
    {
        _gore.active = false;
        if (timedOut)
            Log("lunge-timeout", "finished by a teleport to the lane's end");
        if (Unit* victim = me->GetVictim())
            me->GetMotionMaster()->MoveChase(victim);
    }

    void CancelGore()
    {
        if (_gore.handle)
            Mechanic::Cancel(me, _gore.handle);
        _gore = Gore();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AT3 Tusk Sweep
    // ----------------------------------------------------------------------------------------------------------------

    void StartSweep()
    {
        Unit* tank = me->GetVictim();
        if (!tank)
        {
            _sweepDue = _clockMs + Tune::kRetryMs;
            return;
        }
        DungeonKit::BarStart const start = _bars.Start(me, tank, kSweepBar);
        if (start != DungeonKit::BarStart::Started)
        {
            _sweepDue = _clockMs + DungeonKit::BarLatch::RetryMs(kSweepBar);
            return;
        }
        if (!RegisterSweep(Tune::kSweepWarnMs))
            Log("sweep-none", "the Sweep's Soak was refused (the bar still lands, nobody is judged)");
        _sweepDue = NextBeat(_sweepDue, _clockMs, Tune::kSweepEveryMs);
        Mechanic::NoteNextCastIn(me, SPELL_AT_SWEEP_BAR, Ms(_sweepDue - _clockMs));
    }

    // The 3 yd Soak of 2 on the tank in front of him (s7 #29 A), his facing held by the bot tank in the wind-up.
    bool RegisterSweep(uint32 warnMs)
    {
        CancelSweep();
        Unit* tank = me->GetVictim();
        Vec2 tankAt;
        if (tank)
            tankAt = DungeonKit::PlaneOf(tank);
        Vec2 const center = SweepCenter(DungeonKit::PlaneOf(me), me->GetOrientation(), tank ? &tankAt : nullptr);
        float const z = tank && DungeonKit::Distance(center, tankAt) < 0.1f ? tank->GetPositionZ() : me->GetPositionZ();
        Position const at(center.x, center.y, z, 0.f);

        // Unmarked partners first (normal: the 25 s mark, one stack; heroic: fewest stacks), then the most health. No
        // exclusion and no keep-out here (drill row 7's Sweep line has none): the circle sits on the tank, and a tank
        // marked by a Gore must stay in his own Sweep (a position anchor gets no anchor-is-self exemption).
        BossMechanics::Ordering order;
        order.mostHealthBandPct = Tune::kHealthBandPct;
        order.auraSpell = MarkSpell(_heroic);
        order.ascending = true;
        BossMechanics::Eligibility who;
        who.playersOnly = true;
        MechanicRef ref = Mechanic::Soak(me, BossMechanics::Anchor(at), Tune::kSweepRadiusYd, Tune::kSweepSeats,
            Ms(warnMs));
        if (!ref.IsValid())
            return false;
        ref.Eligible(who).Order(order).HoldTankFacing().Color(BossMechanics::Color::Blue)
            .Within(FloorBounds(BOSS_AGATHELOS)).Tag(SweepTag(_heroic))
            .OnResolve(OnAgathelos([](boss_agathelos_the_raging_rework& ai, BossMechanics::ResolveResult const& r)
            {
                ai.SweepResolved(r);
            }));
        _sweep = Sweep();
        _sweep.active = true;
        _sweep.at = at;
        _sweep.tank = tank ? tank->GetGUID() : ObjectGuid::Empty;
        _sweep.handle = ref.Handle();
        _clean.AddCircle(at, Tune::kSweepRadiusYd, TAG_AT_SWEEP_SPOT);     // a Gore with it keeps off it
        ++_sweeps;
        Talk(EMOTE_AT_SWEEP);
        Log("sweep", Acore::StringFormat("n={} spot=({:.1f}, {:.1f}, {:.1f}) on-tank={} warn={}ms tag={}", _sweeps,
            at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), tank ? 1 : 0, warnMs, SweepTag(_heroic)));
        return true;
    }

    void SweepResolved(BossMechanics::ResolveResult const& r)
    {
        if (!_sweep.handle || r.mechanicId != _sweep.handle.id)
            return;
        std::vector<Player*> takers;
        Vec2 const at{ _sweep.at.GetPositionX(), _sweep.at.GetPositionY() };
        for (Player* p : FightPlayers())
            if (InCircle(at, _sweep.at.GetPositionZ(), Tune::kSweepRadiusYd, Tune::kSweepZYd, DungeonKit::PlaneOf(p),
                p->GetPositionZ()))
                takers.push_back(p);
        DoCastSelf(SPELL_AT_SWEEP_LOOK, true);
        Outcome const o = SweepOutcome(_heroic, TakersOf(takers, _sweep.tank));
        Apply(o, takers, SPELL_AT_SWEEP_HIT, false);
        if (takers.size() >= 2)
            ++_sweepsShared;
        if (o.spendsRage)
            SpendRage("sweep");
        Log("sweep-resolve", Acore::StringFormat("takers={} [{}] claimed={} spent={} rage={}", takers.size(),
            Names(takers, o), r.count, o.spendsRage ? 1 : 0, _rage.Value()));
        _sweep.handle = MechanicHandle();
        CancelSweep();
    }

    void CancelSweep()
    {
        if (_sweep.handle)
            Mechanic::Cancel(me, _sweep.handle);
        _clean.Remove(TAG_AT_SWEEP_SPOT);
        _sweep = Sweep();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AT4 Left for Dead, the hits
    // ----------------------------------------------------------------------------------------------------------------

    std::vector<Taker> TakersOf(std::vector<Player*> const& players, ObjectGuid tank = ObjectGuid::Empty) const
    {
        std::vector<Taker> out;
        Unit const* victim = me->GetVictim();
        for (Player* p : players)
        {
            Taker t;
            t.id = p->GetGUID().GetRawValue();
            t.tank = tank.IsEmpty() ? p == victim : p->GetGUID() == tank;
            t.marked = p->HasAura(SPELL_AT_LEFT_FOR_DEAD);
            t.stacks = DungeonKit::Stacks(p, SPELL_AT_LEFT_FOR_DEAD_H, me->GetGUID());
            out.push_back(t);
        }
        return out;
    }

    // The hits first (a take is priced by the marks it found), then the marks and the knockdowns.
    void Apply(Outcome const& o, std::vector<Player*> const& players, uint32 hitSpell, bool bleed)
    {
        auto const find = [&players](uint64 id) -> Player*
        {
            for (Player* p : players)
                if (p->GetGUID().GetRawValue() == id)
                    return p;
            return nullptr;
        };
        for (Share const& s : o.hits)
            if (Player* p = find(s.id))
            {
                Hit(p, hitSpell, s.pct);
                if (bleed && p->IsAlive())
                    me->CastSpell(p, SPELL_AT_GORE_BLEED, true);
            }
        for (uint64 id : o.marks)
            if (Player* p = find(id))
                if (p->IsAlive())
                    Mark(p);
    }

    void Mark(Player* p)
    {
        ++_marks;
        if (_heroic)
        {
            uint32 const n = DungeonKit::AddStacks(p, SPELL_AT_LEFT_FOR_DEAD_H, 1, me, Tune::kStackCeiling);
            if (n >= Tune::kStackCeiling)
                Log("mark-ceiling", Acore::StringFormat("target={} (rule 48: the client's counter)", p->GetName()));
        }
        else
            me->CastSpell(p, SPELL_AT_LEFT_FOR_DEAD, true);
        me->CastSpell(p, SPELL_AT_KNOCKDOWN, true);
    }

    // A script hit for `pct` of the reference row (the tank row on the tank; rule 2: the boss is the caster).
    void Hit(Player* p, uint32 spell, float pct)
    {
        int32 const amount = int32(DungeonKit::RefFlatOn(me, p, pct));
        me->CastCustomSpell(p, spell, &amount, nullptr, nullptr, true);
    }

    std::string Names(std::vector<Player*> const& players, Outcome const& o) const
    {
        std::string out;
        for (Share const& s : o.hits)
            for (Player* p : players)
                if (p->GetGUID().GetRawValue() == s.id)
                    out += Acore::StringFormat("{}{}:{:.0f}%{}", out.empty() ? "" : " ", p->GetName(), s.pct,
                        p == me->GetVictim() ? "(tank)" : "");
        return out.empty() ? "-" : out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bars
    // ----------------------------------------------------------------------------------------------------------------

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag == TAG_AT_GORE_BAR)
        {
            if (r.Landed())
            {
                Lunge();
                return;
            }
            if (!_gore.resolved)
            {
                if (_gore.together)
                    CancelSweep();
                CancelGore();
                if (r.retryMs)
                    _goreDue = _clockMs + r.retryMs;    // a lost bar: again soon (no kick: it must land)
            }
            else
                _gore.active = false;
            return;
        }
        if (r.tag == TAG_AT_SWEEP_BAR && !r.Landed())
        {
            CancelSweep();
            if (r.retryMs)
                _sweepDue = _clockMs + r.retryMs;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest kraul agathelos` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Gore,
        Sweep,
        Rampage,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged())
            return "Agathelos must be in combat.";
        if (mechanic != TestMechanic::Rampage && (_bars.Busy(me) || _charge.Running()))
            return "He is busy (a bar or a lunge): try again in a moment.";
        switch (mechanic)
        {
            case TestMechanic::Gore:
                _goreDue = _clockMs;
                StartGore();
                break;
            case TestMechanic::Sweep:
                _sweepDue = _clockMs;
                StartSweep();
                break;
            case TestMechanic::Rampage:
                _rage.Set(0);
                Rampage();
                _meter.Set(me, _rage.Value());
                break;
        }
        return {};
    }

    std::string TestRage(uint32 value)
    {
        if (!me->IsEngaged())
            return "Agathelos must be in combat.";
        _rage.Set(value);
        _meter.Set(me, _rage.Value());
        Log("rage-set", Acore::StringFormat("rage={} (GM)", _rage.Value()));
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} rage={} streak={} rampages={} enraged={} together={} "
            "gores={} taken={} sweeps={} shared={} spent={} marks={} next-gore={}s next-sweep={}s lunging={} walk={}",
            _clockMs / 1000, _heroic ? 1 : 0, me->GetHealthPct(), _rage.Value(), _rage.Streak(), _rage.Rampages(),
            _enraged ? 1 : 0, _together ? 1 : 0, _gores, _goresTaken, _sweeps, _sweepsShared, _spent, _marks,
            _goreDue > _clockMs ? (_goreDue - _clockMs) / 1000 : 0,
            _sweepDue > _clockMs ? (_sweepDue - _clockMs) / 1000 : 0, _charge.Running() ? 1 : 0,
            instance ? instance->GetData(DATA_AGATHELOS_WALK) : 0);
    }

private:
    struct Gore
    {
        bool active = false;
        bool resolved = false;
        bool together = false;              // heroic from 50%: the Sweep rides this bar
        Position at;
        RazorfenKraulKit::LanePlan plan;
        MechanicHandle handle;
    };

    struct Sweep
    {
        bool active = false;
        Position at;
        ObjectGuid tank;
        MechanicHandle handle;
    };

    static boss_agathelos_the_raging_rework* From(Map* map, ObjectGuid guid)
    {
        Creature* boss = map ? map->GetCreature(guid) : nullptr;
        if (!boss || !boss->IsAlive() || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_agathelos_the_raging_rework*>(boss->AI());
    }

    // A registry callback that reaches this AI by guid (never a captured pointer).
    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnAgathelos(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& r)
        {
            if (boss_agathelos_the_raging_rework* ai = From(map, guid))
                fn(*ai, r);
        };
    }

    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(me))
                out.push_back(player);
        }
        return out;
    }

    // RB-1: every aura, shape, latch, run and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        CancelGore();
        CancelSweep();
        _clean.Clear();
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        _charge.Stop(me);
        _meter.End(me);
        me->RemoveAurasDueToSpell(SPELL_AT_RAMPAGE);
        me->RemoveAurasDueToSpell(SPELL_AT_FRENZY);
        if (me->IsInWorld())
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    for (uint32 spell : { uint32(SPELL_AT_LEFT_FOR_DEAD), uint32(SPELL_AT_LEFT_FOR_DEAD_H),
                        uint32(SPELL_AT_KNOCKDOWN), uint32(SPELL_AT_GORE_BLEED) })
                        p->RemoveAurasDueToSpell(spell);
        _rage.Reset();
        _clockMs = 0;
        _goreDue = 0;
        _sweepDue = 0;
        _rageMs = 0;
        _seethingMs = 0;
        _gores = 0;
        _goresTaken = 0;
        _sweeps = 0;
        _sweepsShared = 0;
        _spent = 0;
        _marks = 0;
        _enraged = false;
        _together = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena const _room;                  // the hall: the lunge's room clip
    RazorfenKraulKit::CleanSpot _clean;             // W23: his one cover filter (the hall, the floor, the Sweep)
    RazorfenKraulKit::LaneCharge _charge;           // the Gore lunge (H2)
    RazorfenKraulKit::Walker _walker;               // the walk to his stop (H3)
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    DungeonKit::PowerMeter _meter;                  // the Rage bar
    RageClock _rage;
    Gore _gore;
    Sweep _sweep;
    uint64 _clockMs = 0;                            // ms since the pull: every timer of the fight
    uint64 _goreDue = 0;
    uint64 _sweepDue = 0;
    uint32 _rageMs = 0;
    uint32 _seethingMs = 0;
    uint32 _gores = 0;
    uint32 _goresTaken = 0;
    uint32 _sweeps = 0;
    uint32 _sweepsShared = 0;
    uint32 _spent = 0;
    uint32 _marks = 0;
    bool _heroic = false;
    bool _enraged = false;
    bool _together = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul agathelos <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_agathelos_the_raging_rework* FindAgathelosAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenKraulTest::FindBoss(handler, NPC_AGATHELOS);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_agathelos_the_raging_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Agathelos is not running boss_agathelos_the_raging_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_agathelos_the_raging_rework::TestMechanic mechanic, char const* what)
    {
        boss_agathelos_the_raging_rework* ai = FindAgathelosAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Agathelos: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_AGATHELOS, BOSS_AGATHELOS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_agathelos_the_raging_rework* ai = FindAgathelosAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Agathelos: {}", ai->TestState());
        return true;
    }

    bool HandleGore(ChatHandler* handler)
    {
        return Fire(handler, boss_agathelos_the_raging_rework::TestMechanic::Gore,
            "Gore (AT2: a circle on the ring, the 3 s bar, the lunge; with the Sweep from 50% on heroic)");
    }

    bool HandleSweep(ChatHandler* handler)
    {
        return Fire(handler, boss_agathelos_the_raging_rework::TestMechanic::Sweep,
            "Tusk Sweep (AT3: the 2.5 s bar at the tank, a Soak of 2 on him)");
    }

    bool HandleRampage(ChatHandler* handler)
    {
        return Fire(handler, boss_agathelos_the_raging_rework::TestMechanic::Rampage,
            "a Rampage (AT1: at the current streak, the bar emptied)");
    }

    bool HandleRage(ChatHandler* handler, uint32 value)
    {
        boss_agathelos_the_raging_rework* ai = FindAgathelosAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestRage(value);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Agathelos: Rage set to {} (a fill at 100 Rampages on the next second).",
            std::min<uint32>(value, Tune::kRageMax));
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "gore",    HandleGore,    SEC_GAMEMASTER, Console::No },
            { "sweep",   HandleSweep,   SEC_GAMEMASTER, Console::No },
            { "rampage", HandleRampage, SEC_GAMEMASTER, Console::No },
            { "rage",    HandleRage,    SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_agathelos_the_raging_rework()
{
    RegisterDungeonReworkCreatureAI(boss_agathelos_the_raging_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("agathelos", TestCommands());
}
