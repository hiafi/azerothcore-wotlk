/*
 * mod-dungeon-bosses, the shared dungeon kit: friendly NPCs that fight beside the group (Stormwind Stockade WP KT-S,
 * HANDOFF section 3.11, F2, F44-F46; rules 30, 40, 41, 43). The pure rules are DungeonKitGuardLogic.h. Include this
 * header (it includes DungeonKit.h).
 *
 *   GuardRoster  the rescued guards of one fight: each with an origin trio, Bound (faction 35, not selectable,
 *                passive) or Free (faction 495, fights); placed or run to a spot (the spot becomes his home, so an
 *                evade returns him there); the named bosses drop every free guard's threat every tick (F2: the boss
 *                never turns on them); an optional scripted hit per second on a named boss; a duel book (one add per
 *                guard, two for a capacity-2 guard) with a death timer drawn as a red BM timer ring under the guard
 *                (F44, F45); the rioter of the oldest duel as a BM `Custom` condition for the kill order (F46);
 *                no scripted hit or auto-engage once the group is gone from the owner's fight (R-1-FW M-1)
 *
 * Lambdas kept by this helper capture guids or a shared state cell only, never a Unit* or `this`.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_GUARDS_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_GUARDS_H

#include "BossMechanics.h"
#include "DungeonKit.h"
#include "DungeonKitGuardLogic.h"
#include "Duration.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class Creature;
class Unit;

namespace DungeonKit
{
    struct GuardRosterSpec
    {
        // The scripted hit (TG5: 45 normal / 625 heroic; HM3: 190): every second each free guard who is not dueling
        // and whose victim is a named boss (ShieldFrom) within `hitReach` yd (2D, plus both combat reaches) deals this
        // much to it by Unit::DealDamage (no armor, no crit). 0: off (the guard's own melee only). Give the guard
        // entry a negligible melee in data when this is on, or both land (and a dueling guard could kill his rioter
        // alone, which ruling 36 forbids).
        uint32 hitPerSec = 0;
        float hitReach = 5.f;
        // The death timer of a duel (ruling 36: 30 s). A timed-out duel kills its guard (killOnTimeout).
        Milliseconds duelLength{ kDuelLengthMs };
        bool killOnTimeout = true;
        // The red BM timer ring under a dueling guard (VR 22: friendly nameplates are off by default): a Decoy donut
        // anchored on the guard, warned for the duel's length, so its rim shrinks to the hole as the time runs out.
        // A guard's second duel (capacity 2) draws its ring `ringStepYd` wider.
        bool duelRing = true;
        float ringInner = 1.0f;
        float ringOuter = 1.5f;
        float ringStepYd = 0.6f;
        BossMechanics::Color ringColor = BossMechanics::Color::Red;
        uint32 tag = 0;                     // the rings' registry tag (0: none)
        // A free guard with no duel and no live victim attacks the nearest named boss that is alive and in combat.
        bool autoEngage = true;
        // A freed guard's react state (DEFENSIVE: he answers whoever attacks him, never picks his own fights, so the
        // script's duel assignment holds).
        ReactStates freeReact = REACT_DEFENSIVE;
        float arriveYd = 1.f;               // RunTo: within this (2D) of the spot is arrived
        // R-1-FW M-1 (GuardsHoldOff): while the owner is a named boss with no living player or player-controlled
        // unit on his threat list, no scripted hit lands and no free guard auto-engages a named boss (duels go on).
        // The guards never carry a fight the group has left; the boss's evade is his arena guard's
        // (ArenaGuardOptions::evadeNoPlayersMs; the Stockade leash: 2 s).
        bool holdWithoutPlayers = true;

        // Run from the roster's Update. Capture guids only. A callback may call the roster (EndDuel, StartDuel, Free).
        // A duel ended: `guard` / `rioter` may be null (dead and gone).
        std::function<void(Creature* guard, Creature* rioter, DuelEnd why)> onDuelEnd;
        // A guard died (any cause, his duels already ended with GuardDied or TimedOut) or left the map.
        std::function<void(ObjectGuid guard, uint8 trio)> onGuardDied;
        // A guard reached the spot of a RunTo.
        std::function<void(Creature* guard)> onArrive;
    };

    // Owned by one AI (`owner`: a boss, or an instance-owned helper; the rings are the owner's registry mechanics, so
    // the owner's death ends them, rule 31). Call Update from UpdateAI every tick (in or out of combat: the threat drop
    // runs on every call, the rest polls every kPollMs) and Clear from Reset / JustDied / EnterEvadeMode.
    //
    //     DungeonKit::GuardRoster _guards;
    //     _guards.Configure({ .hitPerSec = 190, .onDuelEnd = [](Creature* g, Creature* r, DungeonKit::DuelEnd why)
    //         { ... } });
    //     _guards.Track(guard, TRIO_TARGORR, DungeonKit::GuardState::Free);
    //     _guards.ShieldFrom(me->GetGUID());
    //     _guards.StartDuel(me, guard, rioter);
    //     d.targets.emplace_back(NPC_RIOTER, 3, Who::Dps, _guards.OldestDuelCondition());
    class GuardRoster
    {
    public:
        static uint32 constexpr kPollMs = 250;
        static uint32 constexpr kMovePointId = 0x47525354;     // "GRST": a RunTo's MovePoint

        GuardRoster();

        void Configure(GuardRosterSpec spec);
        GuardRosterSpec const& Spec() const { return _spec; }

        // Starts tracking a guard already on the map (spawned by the instance or a boss) and applies the state's look
        // (Bind or Free). `duelCapacity` 2 for Hamhock's trio (HM4). False: no guard, dead, already tracked.
        bool Track(Creature* guard, uint8 trio, GuardState state = GuardState::Bound, uint8 duelCapacity = 1);
        // Summons `entry` at `at` (manual despawn, the owner's summon) and tracks it. Null when the summon failed.
        Creature* Summon(Creature* owner, uint32 entry, Position const& at, uint8 trio,
            GuardState state = GuardState::Bound, uint8 duelCapacity = 1);
        // Stops tracking (his duels end Canceled, his rings go). Nothing is done to the creature.
        void Forget(Creature* owner, ObjectGuid guard);

        // Rule 40: Bound = faction 35, UNIT_FLAG_NOT_SELECTABLE, REACT_PASSIVE, out of combat. Free = faction 495,
        // selectable, spec.freeReact. A dead guard is refused.
        bool Bind(Creature* guard);
        bool Free(Creature* guard);

        // Teleports (NearTeleportTo) and makes the spot his home. RunTo walks (or runs) him there by one MovePoint
        // (path generated) and makes it his home on arrival (onArrive); his attack stops first, and the poll does not
        // re-aim him while he is on the way.
        void Place(Creature* guard, Position const& at);
        void RunTo(Creature* guard, Position const& at, bool run = true);
        bool Arriving(ObjectGuid guard) const;

        // F2: while shielded, `boss` drops every tracked guard's threat to 0 on every Update call (so he never turns
        // on them; they stay on his list, in combat). Several bosses may be named (Bazil and a pinned Marzon). Being
        // on his list, they would keep him fighting after a wipe: spec.holdWithoutPlayers stops their hits, and the
        // owner's arena guard must evade him (ArenaGuardOptions insidePlayerSideOnly + evadeNoPlayersMs; R-1-FW M-1).
        void ShieldFrom(ObjectGuid boss);
        void UnshieldFrom(ObjectGuid boss);
        bool Shields(ObjectGuid boss) const;
        // The drop for one boss now (also run by Update for every named boss).
        void DropThreat(Creature* boss) const;

        // Sends a free guard at `target` (AI()->AttackStart). False: not a live free tracked guard, or no target.
        bool Fight(Creature* guard, Unit* target);

        // A duel: the guard (free, alive, under capacity) and the rioter attack each other (each AI()->AttackStart;
        // the rioter fixates the guard) and the death timer starts, drawn as a ring. Returns the duel id (0: refused).
        uint32 StartDuel(Creature* owner, Creature* guard, Creature* rioter);
        // Ends the rioter's duel now (Canceled; onDuelEnd is not called for a script's own end). False: none.
        bool EndDuel(Creature* owner, ObjectGuid rioter);
        // Rule 43: the free guard who should take `rioter` (spare capacity, fewest duels, nearest). Empty: none.
        ObjectGuid PickDuelGuard(Unit const* rioter) const;

        // F46: the rioter of the oldest live duel (empty: no duel), and the same as a BM condition for a kill order
        // entry on the rioter entry: true for that one rioter. The condition reads a shared cell the roster updates
        // every poll, so it never touches the roster or a Unit* after they are gone.
        ObjectGuid OldestDuelRioter() const;
        BossMechanics::Condition OldestDuelCondition() const;

        bool IsGuard(ObjectGuid guid) const;
        std::optional<GuardState> StateOf(ObjectGuid guard) const;
        uint8 TrioOf(ObjectGuid guard) const;                      // kNoTrio when unknown
        bool Dueling(ObjectGuid guard) const;
        uint32 DuelLeftMs(ObjectGuid guard) const;                 // his oldest duel's time left (0: none)
        // `trio` kAnyTrio: every trio; `state` empty: every state.
        std::vector<ObjectGuid> Guards(uint8 trio = kAnyTrio, std::optional<GuardState> state = {}) const;
        uint32 Count(uint8 trio = kAnyTrio, std::optional<GuardState> state = {}) const;
        // Live free guards with no duel (the blades on the boss; HM7 counts them for the Pin).
        std::vector<ObjectGuid> IdleFree() const;
        GuardBook const& Book() const { return _book; }
        DuelBook const& Duels() const { return _duels; }
        uint64 NowMs() const { return _clockMs; }

        void Update(Creature* owner, uint32 diff);
        // GuardsHoldOff for `owner` now (true: the group is gone from his fight).
        bool HoldingOff(Creature const* owner) const;
        // Forgets everything (rings canceled). `despawn`: the tracked guards despawn too.
        void Clear(Creature* owner, bool despawn = false);

    private:
        struct Pending
        {
            ObjectGuid guard;
            Position at;
        };

        struct Cell
        {
            uint64 oldestRioter = 0;
        };

        void Poll(Creature* owner, uint32 elapsed, bool holdOff);
        void EndWith(Creature* owner, Duel const& d, DuelEnd why, bool notify);
        void DrawRing(Creature* owner, Creature* guard, Duel const& d);
        void CancelRing(Creature* owner, uint32 duelId);
        void Publish();

        GuardRosterSpec _spec;
        GuardBook _book;
        DuelBook _duels;
        HitClock _hits;
        std::vector<ObjectGuid> _shielded;
        std::vector<Pending> _pending;
        std::vector<std::pair<uint32, BossMechanics::MechanicHandle>> _rings;     // duel id -> ring
        std::shared_ptr<Cell> _cell;
        uint64 _clockMs = 0;
        uint32 _pollMs = 0;
    };
}

#endif
