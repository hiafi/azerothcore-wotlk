/*
 * mod-dungeon-bosses, the shared dungeon kit: lanes and walkers (Blackfathom Deeps KT-BFD, F62 and F80; promoted from
 * Razorfen Kraul's RazorfenKraulKit.h, RK WP-S0, INT and F-1a, behavior unchanged). The pure rules are
 * DungeonKitLaneLogic.h. Not included by DungeonKit.h (several dungeons keep a local `Walker`): include this header.
 *
 *   LaneCharge  plan a lane at an aim (the room clip and the navmesh raycast, W24), draw it (DungeonKit::LineStrike:
 *               the warning, the damage, the rider), run it (MoveCharge with UNIT_STATE_IGNORE_PATHFINDING, cleared on
 *               every exit, W25), finish a run that does not arrive by a teleport. The run ends on the floor at the
 *               lane's end, its drawn z band covering the rise (N43). Swim mode (F62, LaneChargeSpec::swim): a
 *               swimmer's lane stands on the pool floor (SwimLaneBand: drawn at floor + height / 2 with that band) and
 *               the run ends runHeightYd over the floor at the lane's end [unverified in game: MoveCharge under water]
 *   Walker      walk a unit to a ground object (a pool, a stalker, a GO) or a point at a set speed, slows honored;
 *               onArrive, onTargetGone, onStuck
 *   CleanSpot   W23: the one cover filter of a boss (its hazards, the room, the floor) for its park, claim and recovery
 *               picks
 *   SummonSet   W15: a boss's tracked summons; DespawnAll swaps into a local first
 *
 * Lambdas kept by these helpers capture guids only, never a Unit*.
 *
 *     DungeonKit::LaneCharge _rush;                       // the boss AI's member
 *     DungeonKit::LaneChargeSpec spec;
 *     spec.strike.width = 6.f; spec.strike.warn = 3000ms; spec.strike.pct = 20.f;
 *     spec.swim = DungeonKit::SwimLaneSpec{ .heightYd = 6.f, .runHeightYd = 3.f };
 *     DungeonKit::LanePlan plan;
 *     if (Unit* aim = _rush.PickAim(me, shuffled, spec, plan)) _rush.Mark(me, me, plan, spec);   // later: Launch(me)
 *     // UpdateAI: if (_rush.Running()) _rush.Update(me, diff);  MovementInform: _rush.MovementInform(type, id);
 *     // Reset / EnterEvadeMode / JustDied: _rush.Stop(me);
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_LANES_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_LANES_H

#include "BossMechanics.h"
#include "Define.h"
#include "Duration.h"
#include "DungeonKit.h"
#include "DungeonKitArena.h"
#include "DungeonKitLaneLogic.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <optional>
#include <vector>

class Creature;
class Unit;
class WorldObject;

namespace DungeonKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // LaneCharge
    // ----------------------------------------------------------------------------------------------------------------
    uint32 constexpr kLaneChargePointId = 47001;    // the MoveCharge point id (MovementInform)

    // F62: a lane for a swimmer (the pool floor under it, not the swimmer's z).
    struct SwimLaneSpec
    {
        float heightYd = 6.f;               // the lane's height from the floor (Thresher's Rush: 6)
        float runHeightYd = 3.f;            // the run ends this far over the floor at the lane's end
        float searchYd = kSwimFloorSearchYd;    // how far under the swimmer to look for the floor
    };

    struct LaneChargeSpec
    {
        // The drawn lane (DungeonKit::LineStrike): width, overrun, warn, pct / tankPct, school, spellId, weakened,
        // rider (the daze), tag, color, onHit. `strike.clip` is ignored: the room below clips. In swim mode
        // `strike.zTolerance` is replaced by the swim band's.
        LineStrikeSpec strike;
        Arena const* room = nullptr;        // the boss's room; nullptr: no room clip
        float rayYd = 40.f;                 // the navmesh raycast's length (W24); 0: no raycast
        float speed = 24.f;                 // MoveCharge speed, yd/s
        uint32 slackMs = 1000;              // past the run's time: finish by a teleport
        uint32 pointId = kLaneChargePointId;
        std::optional<SwimLaneSpec> swim;   // set: the swim mode (F62)
    };

    class LaneCharge
    {
    public:
        // The lane from `mover` through `aim` (the room clip, then the raycast cut) and the z at its end (the floor:
        // LaneEndZPick; swim mode: SwimRunZ with both floors kept). Pure geometry plus the raycast and the height
        // queries; nothing registered.
        LanePlan Plan(Creature* mover, Position const& aim, LaneChargeSpec const& spec) const;
        LanePlan Plan(Creature* mover, Unit const* aim, LaneChargeSpec const& spec) const;

        // W24: the first of `candidates` (the caller's order) whose lane reaches; else the first valid one (`reached`
        // false); nullptr when none is valid. `out` gets the chosen plan.
        Unit* PickAim(Creature* mover, std::vector<Unit*> const& candidates, LaneChargeSpec const& spec, LanePlan& out,
            bool* reached = nullptr) const;

        // Registers the lane (LineStrike from plan.from to plan.end, no overrun: the plan has it), owner `owner` (the
        // boss or a stalker: rule 31). Keeps the plan for Launch. Invalid handle: refused or too short.
        BossMechanics::MechanicHandle Mark(Unit* owner, Creature* mover, LanePlan const& plan,
            LaneChargeSpec const& spec);

        // Runs `mover` down the kept plan (MoveCharge, IGNORE_PATHFINDING on; combat movement off for the run). False:
        // no plan or the mover is gone.
        bool Launch(Creature* mover);
        // Run along `plan` directly (no Mark).
        bool Launch(Creature* mover, LanePlan const& plan, LaneChargeSpec const& spec);

        // Every tick while Running(): Arrived (MovementInform) or TimedOut (the mover is teleported to the lane's end,
        // logged by the caller) end the run and restore the mover; Running otherwise.
        ChargeStep Update(Creature* mover, uint32 diff);

        // From the mover's AI MovementInform (any type with the spec's point id).
        void MovementInform(uint32 type, uint32 id);

        // Every exit (Reset, EnterEvadeMode, JustDied, a GM reset): the run stops, IGNORE_PATHFINDING cleared (unless
        // the template has CREATURE_FLAG_EXTRA_IGNORE_PATHFINDING), combat movement back.
        void Stop(Creature* mover);

        bool Running() const { return _clock.Running(); }
        LanePlan const& Kept() const { return _plan; }

    private:
        void Restore(Creature* mover);
        void Keep(Creature* mover, LanePlan const& plan, LaneChargeSpec const& spec);

        LanePlan _plan;
        LaneChargeSpec _spec;
        float _z = 0.f;         // the drawn lane's height (the mover's z at Mark / Launch; swim mode: the band's)
        float _endZ = 0.f;      // the run's end: the plan's endZ when it has one, else the mover's z
        ChargeClock _clock;
        bool _hasPlan = false;
        bool _setIgnorePath = false;
        bool _prevCombatMovement = true;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Walker
    // ----------------------------------------------------------------------------------------------------------------
    uint32 constexpr kWalkPointId = 47002;

    struct WalkSpec
    {
        float speed = 0.f;                  // yd/s (a player runs 7); 0: the walker's own run speed
        bool honorSlows = true;             // slows on the walker cut `speed` (re-read at every re-aim)
        float reach = 2.f;                  // yd (2D): arrived
        uint32 repathMs = 500;              // re-aim period (a moving target)
        uint32 stuckMs = 4000;              // no 1 yd of progress this long: onStuck (0: never)
        bool ignorePathfinding = false;     // W25: a straight line (cleared on every exit)
        bool combatMovementOff = true;      // the walker's AttackStart no longer chases its victim while walking
        // Capture guids only. The walk is already over when these run (they may start another).
        std::function<void(Creature* walker, WorldObject* target)> onArrive;
        std::function<void(Creature* walker)> onTargetGone;
        std::function<void(Creature* walker)> onStuck;
    };

    class Walker
    {
    public:
        // To an object (a Creature or a GameObject; a stalker for a pool): re-aimed every repathMs. False: the walker
        // or the target is not valid.
        bool Start(Creature* walker, WorldObject const* target, WalkSpec spec);
        // To a fixed point (onTargetGone never fires).
        bool StartAt(Creature* walker, Position const& at, WalkSpec spec);

        void Update(Creature* walker, uint32 diff);
        // Every exit: the run speed, the combat movement and IGNORE_PATHFINDING back.
        void Stop(Creature* walker);

        bool Active() const { return _clock.Active(); }
        ObjectGuid Target() const { return _target; }

    private:
        void Aim(Creature* walker, Position const& at);
        void ApplySpeed(Creature* walker) const;
        void Restore(Creature* walker);

        WalkSpec _spec;
        WalkClock _clock;
        ObjectGuid _target;
        Position _point;
        bool _toPoint = false;
        uint32 _repathLeftMs = 0;
        bool _setIgnorePath = false;
        bool _prevCombatMovement = true;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // CleanSpot (W23)
    // ----------------------------------------------------------------------------------------------------------------
    class CleanSpot
    {
    public:
        // No room: only the hazards and the floor filter (SetRoom later, or a dungeon's own constructor).
        explicit CleanSpot(float margin = kCleanMarginYd) : _filter(margin) { }
        CleanSpot(Arena room, float margin);

        CleanFilter& Filter() { return _filter; }
        CleanFilter const& Filter() const { return _filter; }

        void AddCircle(Position const& center, float radius, uint32 tag = 0);
        void AddLane(Position const& from, Position const& to, float width, uint32 tag = 0);
        std::size_t Remove(uint32 tag) { return _filter.Remove(tag); }
        void Clear() { _filter.Clear(); }

        // The filter, then the floor (the vmap height within `floorDeltaYd` of `p`'s z).
        bool Clean(WorldObject const* ref, Position const& p, float bodyRadius = 0.f, float floorDeltaYd = 3.f) const;

        // The nearest clean spot on the floor to `near`, searched in rings of `count` points every `step` yd up to
        // `maxRadius` (a random start angle); z from the floor. nullopt: none.
        std::optional<Position> Pick(WorldObject const* ref, Position const& near, float maxRadius = 20.f,
            float step = 2.f, uint32 count = 12, float bodyRadius = 0.f) const;

    private:
        CleanFilter _filter;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // SummonSet (W15)
    // ----------------------------------------------------------------------------------------------------------------
    class SummonSet
    {
    public:
        bool Add(Creature* summon);
        bool Add(ObjectGuid guid) { return _core.Add(guid.GetRawValue()); }
        bool Remove(ObjectGuid guid) { return _core.Remove(guid.GetRawValue()); }
        bool Contains(ObjectGuid guid) const { return _core.Contains(guid.GetRawValue()); }
        std::size_t Size() const { return _core.Size(); }
        bool Empty() const { return _core.Empty(); }

        std::vector<ObjectGuid> Guids() const;
        // The members in the world and alive (`ref` gives the map).
        std::vector<Creature*> Alive(WorldObject const* ref) const;
        uint32 CountAlive(WorldObject const* ref) const;

        // W15: the guids move into a local first, then each member despawns; a SummonedCreatureDespawn that calls
        // Remove meanwhile finds the set already empty.
        void DespawnAll(WorldObject const* ref, Milliseconds delay = Milliseconds(0));
        void Clear() { _core.TakeAll(); }

    private:
        GuidSetCore _core;
    };
}

#endif
