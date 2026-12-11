/*
 * mod-dungeon-bosses, Razorfen Kraul D7: the Blind Hunter (4425), the 30% rare, "Screech". Build spec
 * docs/dungeons/razorfen-kraul-rework.md "Blind Hunter (rare)" (BH1-BH4; S:919-972); handoff section 3.5 D7 digest,
 * 3.6, 3.8, 3.9 row 8, section 7 #8, #17, #22, #33, #34 and section 10; BM-R1 (the strict HoldStill). A shallow boss
 * (ruling 4): one mechanic, a plain tank and spank and a filler between. Replaces SmartAI 4425 (the despawn at AI init
 * and Shock: WP-S0's rev drops them): the roll is the instance's (DATA_HUNTER_ROLL, rolled once per instance and
 * saved); his Reset() and respawn read it and send him away when it is absent, and the instance's watch backs that up.
 * He never rolls. Bound by apps/dbc-tools source/npcs/razorfen_kraul/blind_hunter.py. Pure rules: BlindHunterLogic.h.
 *
 *   BH1 Screech       at 8 s, then every 12 s from the last one's due time (heroic every 8 to 14 s): a 2 s bar (the
 *                     kit's BarLatch, never kickable: InterruptFlags 0) with the emote "%s screeches and listens...";
 *                     the registry HoldStill (tag 820) is registered with the bar and opens as it ends: 2 s in which a
 *                     player who moves fails it (heroic: the strict HoldStill, so attacking and casting fail it too).
 *                     Each failure queues a dive: he runs at the mover down a straight lane (RazorfenKraulKit::
 *                     LaneCharge, IGNORE_PATHFINDING, the room clip and the navmesh raycast) and on arrival the hit
 *                     lands: 40% (heroic 70%) of the reference row, the tank row on the tank, plus one Weakened. A
 *                     mover his dive could not reach is hit when the window closes (the registry's resolve), so every
 *                     failure costs once, whatever the lane did.
 *   BH2 Lost          the Screech nobody failed: he circles a ring of clean floor around where he stood for 4 s (no
 *                     melee) and takes 25% more damage from every school (the aura 220713).
 *   BH3 Senses        heroic: each dive that lands is a stack of 20% melee haste on him for good, no design cap (the
 *                     client's counter, 255, is the technical ceiling and is logged when reached).
 *   BH4 Shock         the filler, a copy of the stock 12553: a random player within 30 yd, the tank included, every 6
 *                     to 9 s from 3 to 5 s (the stock SmartAI's timers): 7% (heroic 25%) of the reference row.
 *
 * Boss data: no kill order, interrupt list or dispel list (the spec names none); the registry's HoldStill is the bots'.
 * Every timer runs on the AI's own clock; one beat at a time (rule 11). Every firing logs one INFO line
 * "razorfen-kraul-build hunter <mechanic> ... hp=<pct> t=<s>"; `.dbtest kraul hunter info|state|screech|shock|lost`
 * fires one on demand. Mirrored stock code (AGENTS.md credit rule): none; the roll hold follows the Wailing Caverns
 * Deviate Faerie Dragon and the Stockade's Bruegal, the percent hit the Scholomance Dean's Rod.
 */

#include "ArenaGuard.h"
#include "BlindHunterLogic.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicWeakened.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;
using namespace RazorfenKraulBlindHunter;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "hunter";

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    uint32 constexpr kLostPointId = 47021;      // the ring's MovePoint id (nothing reads its arrival: legs are timed)

    // The Screech bar: not kickable, never kicked (InterruptFlags 0); a refusal or a lost cast retries in 1 s.
    DungeonKit::BarSpec const kScreechBar{ .spell = SPELL_SCREECH, .tag = TAG_SCREECH, .name = "screech",
        .kickable = false, .retryMs = Tune::kRetryMs };
}

struct boss_blind_hunter_rework : public BossAI
{
    explicit boss_blind_hunter_rework(Creature* creature)
        : BossAI(creature, BOSS_BLIND_HUNTER), _arena(BlindHunterArena(), LeashOptions(kKey)),
          _bars(kLogDungeon, kKey), _room(BlindHunterArena()), _clean(BOSS_BLIND_HUNTER)
    {
        _laneSpec.strike.overrun = 0.f;     // the dive ends beside the mover (DiveAimAt), never past him
        _laneSpec.room = &_room;
        _laneSpec.rayYd = Tune::kDiveRayYd;
        _laneSpec.speed = Tune::kDiveSpeedYdPerSec;
        _laneSpec.slackMs = Tune::kDiveSlackMs;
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
        HoldAbsentRoll();           // after _Reset: its KillAllEvents cancels a despawn queued before it
    }

    // The saved roll is the instance's (s7 #17 A): an absent one keeps him away until his slot is DONE. The instance
    // despawns him at his create (a queued despawn _Reset cancels on his first update) and its watch backs this up;
    // this queues it again from Reset(), which also runs when he respawns (CreatureAI::JustRespawned calls Reset).
    void HoldAbsentRoll()
    {
        if (!instance || !me->IsInWorld())
            return;
        uint32 const roll = instance->GetData(RollDataOf(BOSS_BLIND_HUNTER));
        if (!RareDespawnNow(roll, SlotState(instance, BOSS_BLIND_HUNTER), me->IsAlive(), me->IsInCombat()))
            return;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "roll", "absent (despawned at reset)");
        me->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_BLIND_HUNTER;
        Mechanic::BeginEncounter(me, options);
        Mechanic::OnFailure(me, OnScreechFailure());
        _arena.Engage(me);
        _clock.Arm(_clockMs, PickMs(Tune::kFirstShockMinMs, Tune::kFirstShockMaxMs, frand(0.f, 1.f)));
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Log("death", Acore::StringFormat("screeches={} strikes={} lost={} killer={}", _clock.screeches, _strikes,
            _losts, killer ? killer->GetName() : "none"));
        _bars.Reset();      // dead: nothing to interrupt
        Cleanup();
        BossAI::JustDied(killer);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        BossAI::MovementInform(type, id);
        _lane.MovementInform(type, id);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (std::optional<DungeonKit::BarResult> const r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (std::optional<DungeonKit::BarResult> const r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        _clockMs += diff;
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        if (std::optional<DungeonKit::BarResult> const r = _bars.Check(me))    // W14, rule 86: every tick
            OnBarEnded(*r);

        DrainFailures();
        StepDive(diff);
        DrainResolve();
        StepLost(diff);
        GuardWindow();

        if (_clock.ScreechDue(_clockMs) && CanStartBeat())
            StartScreech();
        else if (_clock.ShockDue(_clockMs) && CanStartBeat())
            CastShock();
        if (CanMelee())
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BH1 Screech
    // ----------------------------------------------------------------------------------------------------------------

    // Nothing else of his is running: no bar, no cast, no dive, no Lost, no window.
    bool CanStartBeat() const
    {
        return !_clock.Busy() && !_bars.Busy(me) && !_lane.Running() && !me->HasUnitState(UNIT_STATE_CASTING);
    }

    // Melee is his between beats: not mid bar, not diving, not circling blind.
    bool CanMelee() const
    {
        return _clock.stage != Stage::Lost && !_bars.Busy(me) && !_lane.Running()
            && !me->HasUnitState(UNIT_STATE_CASTING);
    }

    // The bar and, with it, the HoldStill: registered the tick the bar starts (its warning is the bar's length), so
    // the window opens as the bar ends and the bots have the whole 2 s to stop (heroic: to stop acting too).
    void StartScreech()
    {
        DungeonKit::BarStart const started = _bars.Start(me, me, kScreechBar);
        if (started != DungeonKit::BarStart::Started)
        {
            _clock.screechDue = _clockMs + _bars.RetryMs(kScreechBar);     // locked, refused or busy: soon again
            Log("screech-wait", Acore::StringFormat("start={}", int(started)));
            return;
        }
        uint32 const period = ScreechPeriodMs(_heroic, frand(0.f, 1.f));
        _clock.BeginBar(_clockMs, period);
        _ledger.Clear();
        Talk(TEXT_SCREECH);

        MechanicRef hold = Mechanic::HoldStill(me, GuidSet(), Ms(Tune::kWindowMs), Ms(Tune::kScreechBarMs));
        hold.Tag(TAG_SCREECH).OnResolve(OnHunter([](boss_blind_hunter_rework& ai,
            BossMechanics::ResolveResult const& result)
        {
            ai.QueueResolve(result);
        }));
        if (_heroic)
            hold.Strict();      // heroic: silence, not stillness (BM-R1: moving, attacking and casting all fail it)
        _screech = hold.Handle();
        Log("screech", Acore::StringFormat("n={} bar={}ms window={}ms strict={} period={}ms hold={}", _clock.screeches,
            Tune::kScreechBarMs, Tune::kWindowMs, _heroic ? 1 : 0, period, _screech ? 1 : 0));
    }

    // The bar ended (W14: landed, interrupted, or lost with no callback).
    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag != TAG_SCREECH || _clock.stage != Stage::Bar)
            return;
        if (r.Landed())
        {
            _clock.BarLanded();
            return;
        }
        // A bar that did not land: no window to judge, no kick counted (it is not a kickable bar).
        if (_screech)
            Mechanic::Cancel(me, _screech);
        _screech = MechanicHandle();
        _clock.BarFailed(_clockMs, r.retryMs ? r.retryMs : Tune::kRetryMs);
        Log("screech-failed", Acore::StringFormat("end={} retry={}ms", int(r.end), r.retryMs));
        ResumeChase();
    }

    // The registry posted a failure of this owner's HoldStill (inside its step: queue only, rule 11).
    std::function<void(BossMechanics::FailureEvent const&)> OnScreechFailure()
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid](BossMechanics::FailureEvent const& ev)
        {
            if (ev.tag != TAG_SCREECH || ev.player.IsEmpty()
                || (ev.type != BossMechanics::FailureEvent::Type::Moved
                    && ev.type != BossMechanics::FailureEvent::Type::Acted))
                return;
            if (boss_blind_hunter_rework* ai = From(map, guid))
                ai->_failures.push_back(ev.player);
        };
    }

    void DrainFailures()
    {
        if (_failures.empty())
            return;
        std::vector<ObjectGuid> failures;
        failures.swap(_failures);
        for (ObjectGuid const& guid : failures)
            if (_ledger.Queue(guid.GetRawValue()))
                Log("failed", Acore::StringFormat("player={} queued={}", PlayerName(guid), _ledger.Queued()));
        TryStartDive();
    }

    // The registry's resolve of the window (its callback: copy the hits, act next tick).
    void QueueResolve(BossMechanics::ResolveResult const& result)
    {
        _screech = MechanicHandle();
        _resolve.have = true;
        _resolve.hits = result.hits;
    }

    // The window closed: every failure costs once. Hits no dive reached are struck now; nobody failed: Lost.
    void DrainResolve()
    {
        if (!_resolve.have)
            return;
        std::vector<ObjectGuid> const hits = std::move(_resolve.hits);
        _resolve = Pending();
        if (_clock.stage != Stage::Window)
            return;     // a bar that never landed or a reset: nothing to settle
        std::vector<std::uint64_t> raw;
        raw.reserve(hits.size());
        for (ObjectGuid const& guid : hits)
            raw.push_back(guid.GetRawValue());
        for (std::uint64_t const guid : _ledger.Unreached(raw))
            Strike(ObjectAccessor::GetPlayer(me->GetMap(), ObjectGuid(guid)), ObjectGuid(guid), "window-close");
        Log("screech-over", Acore::StringFormat("failed={} struck={} dive={}", hits.size(), _ledger.StruckCount(),
            _lane.Running() ? 1 : 0));
        if (hits.empty())
        {
            BeginLost();
            return;
        }
        _clock.Release();
        if (!_lane.Running())
            ResumeChase();
    }

    // A window whose resolve never came (the registry dropped the mechanic): settled as a window nobody failed would
    // not be (no Lost: nothing was judged), so he is released and the next Screech runs on its clock.
    void GuardWindow()
    {
        if (_clock.stage != Stage::Window || _clockMs < _clock.windowEnd + Tune::kRetryMs)
            return;
        Log("window-timeout", "the HoldStill's resolve never came: released with no Lost");
        if (_screech)
            Mechanic::Cancel(me, _screech);
        _screech = MechanicHandle();
        _clock.Release();
        if (!_lane.Running())
            ResumeChase();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The dive and the hit (BH1) and the haste (BH3)
    // ----------------------------------------------------------------------------------------------------------------

    // One dive at a time, at the next mover who has not been struck, while the window is open. A mover too close to
    // need a run, or with no lane, is struck where he stands (the dive is a look, the hit is the rule).
    bool TryStartDive()
    {
        if (_lane.Running() || !_clock.WindowOpen(_clockMs) || !me->IsAlive())
            return false;
        while (std::uint64_t const raw = _ledger.NextDive())
        {
            ObjectGuid const guid(raw);
            Player* player = ObjectAccessor::GetPlayer(me->GetMap(), guid);
            if (!player || !player->IsAlive())
            {
                _ledger.Strike(raw);     // gone or dead: nothing to hit
                continue;
            }
            DiveAim const aim = DiveAimAt(DungeonKit::PlaneOf(me), DungeonKit::PlaneOf(player),
                Tune::kDiveStopShortYd);
            if (!aim.run)
            {
                Strike(player, guid, "close");
                continue;
            }
            RazorfenKraulKit::LanePlan const plan = _lane.Plan(me, Position(aim.at.x, aim.at.y,
                player->GetPositionZ(), 0.f), _laneSpec);
            if (!plan.valid)
            {
                Strike(player, guid, "no-lane");
                continue;
            }
            me->CastSpell(me, SPELL_DIVE_LOOK, true);
            if (!_lane.Launch(me, plan, _laneSpec))
            {
                Strike(player, guid, "launch-refused");
                continue;
            }
            _diveTarget = guid;
            ++_dives;
            Log("dive", Acore::StringFormat("player={} lane={:.1f}yd reaches={} speed={:.0f}", player->GetName(),
                plan.length, plan.reaches ? 1 : 0, Tune::kDiveSpeedYdPerSec));
            return true;
        }
        return false;
    }

    // The dive ends (it arrived, or the slack teleported him to its end): the hit lands, the next mover is dived on.
    void StepDive(uint32 diff)
    {
        if (!_lane.Running())
            return;
        RazorfenKraulKit::ChargeStep const step = _lane.Update(me, diff);
        if (step == RazorfenKraulKit::ChargeStep::Running || step == RazorfenKraulKit::ChargeStep::Idle)
            return;
        if (step == RazorfenKraulKit::ChargeStep::TimedOut)
            Log("dive-timeout", "the run did not arrive: finished by a teleport to the lane's end");
        ObjectGuid const target = _diveTarget;
        _diveTarget.Clear();
        if (!target.IsEmpty())
            Strike(ObjectAccessor::GetPlayer(me->GetMap(), target), target, "dive", true);
        if (!TryStartDive() && _clock.stage != Stage::Lost)
            ResumeChase();      // no mover left to dive on: back to the tank
    }

    // The hit, once per player a Screech: 40% (heroic 70%) of the reference row (the tank row on the tank) as the
    // spell's base point so the target's own reductions apply, one Weakened, and (heroic) a haste stack only when a
    // dive landed it (`dove`; R-1-B Q2 B). A dead or gone player is marked struck and nothing lands.
    void Strike(Player* player, ObjectGuid guid, char const* why, bool dove = false)
    {
        if (!_ledger.Strike(guid.GetRawValue()))
            return;
        if (!player || !player->IsAlive() || !me->IsAlive())
        {
            Log("strike-skipped", Acore::StringFormat("player={} why={} (gone or dead)", PlayerName(guid), why));
            return;
        }
        float const pct = Tune::kDivePct(_heroic);
        uint32 const damage = DungeonKit::RefFlatOn(me, player, pct);
        me->CastCustomSpell(SPELL_DIVE_HIT, SPELLVALUE_BASE_POINT0, static_cast<int32>(damage), player, true);
        BossMechanics::Weakened::AddStack(player);
        BossMechanics::Registry::GetOrCreate(me->GetMap()).BeginEncounter(me->GetGUID())
            .weakenedPlayers.insert(player->GetGUID());   // the encounter's end takes it off again like a hit's
        ++_strikes;
        uint32 stacks = 0;
        if (SensesOnStrike(_heroic, dove))
            stacks = AddSenses();
        Log("strike", Acore::StringFormat("player={} why={} pct={:.0f} damage={} senses={} haste={}%",
            player->GetName(), why, pct, damage, stacks, HastePct(stacks)));
    }

    // BH3: one stack for the dive that landed, held at the client's counter (the technical ceiling, logged).
    uint32 AddSenses()
    {
        uint32 const have = DungeonKit::Stacks(me, SPELL_SENSES);
        uint32 const want = HasteStacksAfter(have, 1);
        if (want == have)
        {
            if (!_ceilingLogged)
                Log("senses-ceiling", Acore::StringFormat("held at {} stacks (the client's counter)", have));
            _ceilingLogged = true;
            return have;
        }
        return DungeonKit::AddStacks(me, SPELL_SENSES, int32(want) - int32(have), me, Tune::kHasteStackCeiling);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BH2 Lost
    // ----------------------------------------------------------------------------------------------------------------

    // Nobody failed the Screech: he circles a ring of clean floor around where he stands for 4 s (no melee) and takes
    // 25% more damage. A ring with fewer than three clean points (a wall beside him) makes him stand blind instead.
    void BeginLost()
    {
        _clock.BeginLost(_clockMs);
        ++_losts;
        me->CastSpell(me, SPELL_LOST, true);
        _lostPrevCombatMovement = me->IsCombatMovementAllowed();
        me->SetCombatMovement(false);
        _lostMovementOff = true;
        me->StopMoving();
        Vec2 const center = DungeonKit::PlaneOf(me);
        float const z = me->GetPositionZ();
        _lostLegs = LostLegs(center, Tune::kLostRingRadiusYd, Tune::kLostRingPoints, frand(0.f, DungeonKit::kTwoPi),
            [this, z](Vec2 p) { return _clean.Clean(me, Position(p.x, p.y, z, 0.f)); });
        _lostLegIndex = 0;
        _lostLegLeftMs = 0;
        Log("lost", Acore::StringFormat("n={} ring={}/{} clean points circle={} for={}ms", _losts, _lostLegs.size(),
            Tune::kLostRingPoints, LostCanCircle(_lostLegs.size()) ? 1 : 0, Tune::kLostMs));
    }

    void StepLost(uint32 diff)
    {
        if (_clock.stage != Stage::Lost)
            return;
        if (_clock.LostOver(_clockMs))
        {
            EndLost();
            return;
        }
        if (!LostCanCircle(_lostLegs.size()))
            return;
        if (_lostLegLeftMs > diff)
        {
            _lostLegLeftMs -= diff;
            return;
        }
        _lostLegLeftMs = Tune::kLostLegMs;
        Vec2 const leg = LostLegAt(_lostLegs, _lostLegIndex++);
        float const z = me->GetMapHeight(leg.x, leg.y, me->GetPositionZ() + 3.f);
        if (z <= INVALID_HEIGHT + 1.f)
            return;
        me->GetMotionMaster()->MovePoint(kLostPointId, leg.x, leg.y, z);
    }

    void EndLost()
    {
        RestoreCombatMovement();
        _clock.Release();
        ResumeChase();
        Log("lost-over", Acore::StringFormat("n={}", _losts));
    }

    void RestoreCombatMovement()
    {
        if (!_lostMovementOff)
            return;
        _lostMovementOff = false;
        me->SetCombatMovement(_lostPrevCombatMovement);
    }

    // Back to the tank: his victim again, by the chase (a dive or the ring moved him).
    void ResumeChase()
    {
        if (!me->IsAlive() || !me->IsInCombat() || !me->IsCombatMovementAllowed())
            return;
        if (Unit* victim = me->GetVictim())
            me->GetMotionMaster()->MoveChase(victim);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BH4 Shock
    // ----------------------------------------------------------------------------------------------------------------

    // The filler: 7% (heroic 25%) of the reference row on a random player within 30 yd, the tank included (rule 93).
    void CastShock()
    {
        _clock.ShockFired(_clockMs, PickMs(Tune::kShockMinMs, Tune::kShockMaxMs, frand(0.f, 1.f)));
        Player* target = RandomPlayer(me, Tune::kShockRangeYd);
        if (!target)
        {
            Log("shock-skipped", "nobody within 30 yd");
            return;
        }
        float const pct = Tune::kShockPct(_heroic);
        uint32 const damage = DungeonKit::RefFlatOn(me, target, pct);
        me->CastCustomSpell(SPELL_SHOCK, SPELLVALUE_BASE_POINT0, static_cast<int32>(damage), target, true);
        ++_shocks;
        Log("shock", Acore::StringFormat("n={} player={} pct={:.0f} damage={}", _shocks, target->GetName(), pct,
            damage));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest kraul hunter` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Screech,
        Shock,
        Lost,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged())
            return "The Blind Hunter must be in combat (the picks read his threat list).";
        if (!CanStartBeat())
            return "He is mid bar, window, dive or Lost already.";
        switch (mechanic)
        {
            case TestMechanic::Screech:
                StartScreech();
                break;
            case TestMechanic::Shock:
                CastShock();
                break;
            case TestMechanic::Lost:
                _clock.stage = Stage::Window;     // as if a window had closed with no failure
                BeginLost();
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} stage={} screeches={} strikes={} dives={} losts={} "
            "shocks={} senses={} next-screech={}s next-shock={}s queued={} struck={}", _clockMs / 1000,
            _heroic ? 1 : 0, me->GetHealthPct(), uint32(_clock.stage), _clock.screeches, _strikes, _dives, _losts,
            _shocks, DungeonKit::Stacks(me, SPELL_SENSES),
            _clock.screechDue > _clockMs ? (_clock.screechDue - _clockMs) / 1000 : 0,
            _clock.shockDue > _clockMs ? (_clock.shockDue - _clockMs) / 1000 : 0, _ledger.Queued(),
            _ledger.StruckCount());
    }

private:
    struct Pending
    {
        bool have = false;
        std::vector<ObjectGuid> hits;
    };

    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    std::string PlayerName(ObjectGuid guid) const
    {
        Player const* player = ObjectAccessor::GetPlayer(me->GetMap(), guid);
        return player ? player->GetName() : "gone";
    }

    // Runs `fn(ai, result)` on this boss when the registry calls back, if he is still there. Captures the map and the
    // guid only (a lambda the registry keeps must not hold a Unit*).
    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnHunter(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            if (boss_blind_hunter_rework* ai = From(map, guid))
                fn(*ai, result);
        };
    }

    static boss_blind_hunter_rework* From(Map* map, ObjectGuid guid)
    {
        if (!map)
            return nullptr;
        Creature* boss = map->GetCreature(guid);
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_blind_hunter_rework*>(boss->AI());
    }

    // RB-1: every flag, aura, mover, latch, handle and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        _bars.Cancel(me);
        _lane.Stop(me);
        RestoreCombatMovement();
        if (_screech)
            Mechanic::Cancel(me, _screech);
        _screech = MechanicHandle();
        me->RemoveAurasDueToSpell(SPELL_LOST);
        me->RemoveAurasDueToSpell(SPELL_SENSES);
        _clock.Disarm();
        _clockMs = 0;
        _ledger.Clear();
        _failures.clear();
        _resolve = Pending();
        _diveTarget.Clear();
        _lostLegs.clear();
        _lostLegIndex = 0;
        _lostLegLeftMs = 0;
        _ceilingLogged = false;
        _strikes = 0;
        _dives = 0;
        _losts = 0;
        _shocks = 0;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    DungeonKit::Arena _room;
    RazorfenKraulKit::CleanSpot _clean;
    RazorfenKraulKit::LaneCharge _lane;
    RazorfenKraulKit::LaneChargeSpec _laneSpec;
    Clock _clock;
    StrikeLedger _ledger;
    MechanicHandle _screech;
    Pending _resolve;
    std::vector<ObjectGuid> _failures;      // the registry's failures, drained next tick
    std::vector<Vec2> _lostLegs;
    ObjectGuid _diveTarget;
    uint64 _clockMs = 0;                    // ms since the pull: every timer of the fight
    uint32 _lostLegIndex = 0;
    uint32 _lostLegLeftMs = 0;
    uint32 _strikes = 0;
    uint32 _dives = 0;
    uint32 _losts = 0;
    uint32 _shocks = 0;
    bool _heroic = false;
    bool _lostMovementOff = false;
    bool _lostPrevCombatMovement = true;
    bool _ceilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul hunter <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_blind_hunter_rework* FindHunterAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenKraulTest::FindBoss(handler, NPC_BLIND_HUNTER);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_blind_hunter_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "The Blind Hunter is not running boss_blind_hunter_rework (check the "
                "ScriptName, or `.dbtest kraul spawn hunter`).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_blind_hunter_rework::TestMechanic mechanic, char const* what)
    {
        boss_blind_hunter_rework* ai = FindHunterAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Blind Hunter: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_BLIND_HUNTER, BOSS_BLIND_HUNTER);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_blind_hunter_rework* ai = FindHunterAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Blind Hunter: {}", ai->TestState());
        return true;
    }

    bool HandleScreech(ChatHandler* handler)
    {
        return Fire(handler, boss_blind_hunter_rework::TestMechanic::Screech,
            "Screech (BH1: a 2 s bar, then a 2 s HoldStill; heroic: moving, attacking and casting all fail it)");
    }

    bool HandleShock(ChatHandler* handler)
    {
        return Fire(handler, boss_blind_hunter_rework::TestMechanic::Shock,
            "Shock (BH4: a random player within 30 yd, 7% of the reference row; heroic 25%)");
    }

    bool HandleLost(ChatHandler* handler)
    {
        return Fire(handler, boss_blind_hunter_rework::TestMechanic::Lost,
            "Lost (BH2: he circles blind for 4 s and takes 25% more damage)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "screech", HandleScreech, SEC_GAMEMASTER, Console::No },
            { "shock",   HandleShock,   SEC_GAMEMASTER, Console::No },
            { "lost",    HandleLost,    SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_blind_hunter_rework()
{
    RegisterDungeonReworkCreatureAI(boss_blind_hunter_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss(kKey, TestCommands());
}
