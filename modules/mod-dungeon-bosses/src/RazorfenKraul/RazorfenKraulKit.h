/*
 * mod-dungeon-bosses, Razorfen Kraul: the engine glue of the skeleton (WP-S0; handoff section 3.2 item 6, section
 * 3.11). The pure halves are RazorfenKraulRework.h (ids, rules, rooms) and RazorfenKraulKitLogic.h (the shared
 * patterns' rules); the shared kit (src/Kit/) is under all of it. Owned by WP-S0 until it reports, then by the
 * orchestrator (a WP asks for a change in its report).
 *
 *   NoAssist              rule 29, LESSONS L1: SetAssistanceTimer(0) every UpdateAI, before UpdateVictim() (the
 *                         template's DONT_CALL_ASSISTANCE stops only the first call). Every boss and boss add, called
 *                         qualified: `RazorfenKraulRework::NoAssist(me);` (tests/razorfen_kraul_test.cpp checks every
 *                         `struct boss_` of every listed boss file).
 *   LeashOptions          the arena guard of a Razorfen Kraul boss: the arena leash, no grips (the kit's LeashPreset).
 *   OnBossPull            the pull line: "razorfen-kraul-build <boss> pull health=<max> heroic=<0|1> hardmode=<0|1>".
 *   BoundsOf, FloorBounds the bots' hard bounds (`.Within(...)`): a slot's room (ArenaFor) with its z band (RB-80).
 *   Instance helpers      KraulInstance (the instance or nullptr off map 47), SlotState.
 *   RandomPlayer          the "random player" of the specs: the tank included unless the spec says otherwise (rule
 *                         93); RandomPlayerRule() for PickPlayers.
 *   IsBotPlayer           a playerbot (no live socket): bots never arm the hard mode or drink a pool.
 *
 *   RazorfenKraulKit::LaneCharge  H2 (rule 91, W24, W25): plan a lane at an aim (the room clip and the navmesh
 *                         raycast), draw it (DungeonKit::LineStrike: the warning, the damage, the daze rider), run it
 *                         (MoveCharge with UNIT_STATE_IGNORE_PATHFINDING, cleared on every exit), finish a run that
 *                         does not arrive by a teleport (logged).
 *   RazorfenKraulKit::Walker      H3: walk a unit to a ground object (a pool, a stalker, a GO) or a point at a set
 *                         speed, slows honored; onArrive, onTargetGone, onStuck.
 *   RazorfenKraulKit::CleanSpot   W23: the one cover filter of a boss (its hazards, the room, the floor), used by its
 *                         park, claim and recovery picks.
 *   RazorfenKraulKit::SummonSet   W15: a boss's tracked summons; DespawnAll swaps into a local first.
 *
 * Lambdas kept by these helpers capture guids only, never a Unit*.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_KIT_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_KIT_H

#include "ArenaGuard.h"
#include "Define.h"
#include "Duration.h"
#include "DungeonKit.h"
#include "DungeonKitLogic.h"
#include "MechanicRegistry.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "RazorfenKraulKitLogic.h"
#include "RazorfenKraulRework.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

class Creature;
class InstanceScript;
class Player;
class Unit;
class WorldObject;

namespace RazorfenKraulRework
{
    void NoAssist(Creature* me);

    uint32 constexpr kLeashNoTargetMs = 10000;      // evade after 10 s with no target inside
    uint32 constexpr kLeashBossGraceMs = 2000;      // the boss himself off it this long
    bool constexpr kLeashSwitchToInside = true;

    DungeonKit::ArenaGuardOptions LeashOptions(std::string const& boss);

    void OnBossPull(Creature* boss, char const* bossKey, bool hardMode = false);

    BossMechanics::SpotBounds BoundsOf(Arena const& arena);
    BossMechanics::SpotBounds FloorBounds(uint32 slot);

    InstanceScript* KraulInstance(WorldObject const* o);

    uint32 SlotState(InstanceScript const* instance, uint32 slot);

    DungeonKit::PickRule RandomPlayerRule(float maxRange = 100.f);
    Player* RandomPlayer(Creature* me, float maxRange = 100.f);

    bool IsBotPlayer(Player const* player);
}

namespace RazorfenKraulKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // H2: LaneCharge
    // ----------------------------------------------------------------------------------------------------------------
    uint32 constexpr kLaneChargePointId = 47001;    // the MoveCharge point id (MovementInform)

    struct LaneChargeSpec
    {
        // The drawn lane (DungeonKit::LineStrike): width, overrun, warn, pct / tankPct, school, spellId, weakened,
        // rider (the daze), tag, color, onHit. `strike.clip` is ignored: the room below clips.
        DungeonKit::LineStrikeSpec strike;
        Arena const* room = nullptr;        // the boss's room (ArenaFor(slot)); nullptr: no room clip
        float rayYd = 40.f;                 // the navmesh raycast's length (W24); 0: no raycast
        float speed = 24.f;                 // MoveCharge speed, yd/s
        uint32 slackMs = 1000;              // past the run's time: finish by a teleport
        uint32 pointId = kLaneChargePointId;
    };

    class LaneCharge
    {
    public:
        // The lane from `mover` through `aim` (the room clip, then the raycast cut) and the floor z at its end
        // (LaneEndZ). Pure geometry plus the raycast and the height query; nothing registered.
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

        LanePlan _plan;
        LaneChargeSpec _spec;
        float _z = 0.f;         // the mover's z at Mark / Launch: the drawn lane's height
        float _endZ = 0.f;      // the run's end: the plan's floor (LaneEndZ) when it has one, else _z
        ChargeClock _clock;
        bool _hasPlan = false;
        bool _setIgnorePath = false;
        bool _prevCombatMovement = true;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // H3: Walker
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
        // The room of `slot` (ArenaFor) is the filter's room.
        explicit CleanSpot(uint32 slot, float margin = kCleanMarginYd);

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
