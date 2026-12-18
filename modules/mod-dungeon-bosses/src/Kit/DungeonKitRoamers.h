/*
 * mod-dungeon-bosses, the shared dungeon kit: roaming hazard units and the two-way wall ray (Razorfen Downs KT-RFD,
 * F29, F57, F69; FACTS-FRAMEWORK L99). The pure rules are DungeonKitRoamerLogic.h and DungeonKitWallRayLogic.h. Not
 * included by DungeonKit.h: include this header.
 *
 *   Roamers   a boss's set of roaming units (untargetable spectres, storms): each walks legs at walking pace (a Walker
 *             per unit): random clean points in a polygon arena, wall-to-wall legs between two ends, or a fixed path;
 *             a storm first chases a mark (a Chaser) for a while, then roams or ends. A unit may glow on a shared,
 *             staggered clock (StaggerPhase: two at 12 s glow 6 s apart, four 3 s apart): at the glow start the
 *             caller's onGlow registers the unit's circle (warn = the glow) and the kit keeps the handle; at the
 *             fire onFire runs. Remove / Stop / DespawnAll cancel every kept circle.
 *   WallRay   a chord through a point, both ways to the mesh edge (two detour raycasts from the point, the
 *             LaneCharge W24 cut), clipped to a polygon room; WallRayAcross tries several bearings from a random
 *             start and keeps the first long enough (else the longest).
 *   WallSegmentFrom  a stretch of the wall ray's line from a point (Maraudon KT-MAR, F28: Razorlash's hedge, 6 yd out
 *             to the first wall, at most 39 yd), cut at the walls and optionally at other segments; GrowSegment (pure,
 *             DungeonKitWallSegmentLogic.h) lengthens both ends to a wall or another segment (heroic growth).
 *
 * Lambdas kept by these helpers capture guids only, never a Unit*.
 *
 *     DungeonKit::Roamers _spectres;                      // the boss AI's member
 *     DungeonKit::RoamSpec spec;
 *     spec.arena = &kRoom; spec.speed = 2.5f; spec.periodMs = 12000; spec.glowMs = 2000;
 *     spec.onGlow = [this](Unit* owner, Creature* s) {
 *         return Mechanic::Circle(owner, BossMechanics::Anchor(static_cast<Unit const*>(s)), 8.f, 2000ms)
 *             .Damage(30.f).Handle(); };
 *     _spectres.Configure(spec);
 *     _spectres.Add(me, spectre);                         // random legs, glowing on the shared stagger
 *     DungeonKit::RoamJoin storm; storm.glow = false; storm.chase = mark->GetGUID(); storm.chaseMs = 12000;
 *     storm.chaseSpeed = 3.5f; storm.after = DungeonKit::AfterChase::End;   // heroic: AfterChase::Roam
 *     _spectres.Add(me, stormUnit, storm);
 *     // UpdateAI: _spectres.Update(me, diff);  Reset / JustDied / EnterEvadeMode: _spectres.DespawnAll(me);
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_ROAMERS_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_ROAMERS_H

#include "BossMechanics.h"
#include "Define.h"
#include "DungeonKitArena.h"
#include "DungeonKitChase.h"
#include "DungeonKitLanes.h"
#include "DungeonKitRoamerLogic.h"
#include "DungeonKitWallRayLogic.h"
#include "DungeonKitWallSegmentLogic.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

class Creature;
class Unit;
class WorldObject;

namespace DungeonKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // WallRay (F29)
    // ----------------------------------------------------------------------------------------------------------------

    struct WallRaySpec
    {
        float maxYd = 60.f;                 // each side's raycast length
        float inset = 0.5f;                 // each end pulled back this far from the wall
        Arena const* room = nullptr;        // the polygon clip; must hold the point (nullptr: the mesh alone)
        float minLengthYd = 0.f;            // a shorter chord is not valid
        float wantYd = 0.f;                 // WallRayAcross: the first chord at least this long wins (0: the first)
        uint32 tries = 6;                   // WallRayAcross: bearings over a half turn
    };

    // The chord through `through` along `bearing`: a detour raycast each way on `ref`'s map
    // (Map::CheckCollisionAndGetValidCoords from the point itself; a failed raycast limits that side to the room clip,
    // or to 0 with no room), then WallChordFrom. The ends' z are the raycasts' floor heights.
    WallChord WallRay(WorldObject const* ref, Position const& through, float bearing, WallRaySpec const& spec);

    // `spec.tries` bearings over a half turn from a random start; PickChord(wantYd). Invalid when none is.
    WallChord WallRayAcross(WorldObject const* ref, Position const& through, WallRaySpec const& spec);

    // The chord's ends as engine positions (orientation: along the chord, a -> b).
    Position ChordA(WallChord const& c);
    Position ChordB(WallChord const& c);

    // ----------------------------------------------------------------------------------------------------------------
    // The wall-clipped segment (Maraudon KT-MAR, F28: Razorlash's Razor Hedge; pure DungeonKitWallSegmentLogic.h)
    // ----------------------------------------------------------------------------------------------------------------

    struct WallSegmentSpec
    {
        WallRaySpec ray;                    // the walls: maxYd each way (>= startYd + lengthYd), inset, the room clip
        float startYd = 6.f;                // the near end from the origin (Razorlash: 6 yd out)
        float lengthYd = 39.f;              // at most (cut at the front wall)
        float minLengthYd = 0.f;            // a shorter segment is not valid
        float gapYd = 0.f;                  // with `others`: the far end stops this short of the first crossing
    };

    // The segment from `origin` along `bearing`: WallRay(ref, origin, bearing, spec.ray) for the walls both ways (the
    // back wall bounds the near end's heroic growth), then SegmentOnChord. `others` (optional): the hedges already
    // standing that cut the far end (the spec's normal hedges do not; heroic growth does, GrowSegment).
    WallSegment WallSegmentFrom(WorldObject const* ref, Position const& origin, float bearing,
        WallSegmentSpec const& spec, std::vector<WallSegment> const& others = {});

    // A point of the segment as an engine position: t yd along it, z the floor within 6 yd of the segment's z (else
    // its z); orientation along the segment. SegmentNear / SegmentFar / SegmentMid: its near end, far end, middle.
    Position SegmentPoint(WorldObject const* ref, WallSegment const& seg, float t);
    Position SegmentNear(WorldObject const* ref, WallSegment const& seg);
    Position SegmentFar(WorldObject const* ref, WallSegment const& seg);
    Position SegmentMid(WorldObject const* ref, WallSegment const& seg);

    // ----------------------------------------------------------------------------------------------------------------
    // Roamers (F57, F69)
    // ----------------------------------------------------------------------------------------------------------------

    enum class RoamMode : uint8
    {
        Random,     // random clean points in spec.arena, one leg at a time
        PingPong,   // between join.ends (two points: a wall ray's ends), back and forth
        Path,       // join.path once (then holds at its end) or looped
    };

    struct RoamJoin
    {
        RoamMode mode = RoamMode::Random;
        std::vector<Position> path;         // Path: the points in order; PingPong: the two ends (path[0], path[1])
        bool loop = false;                  // Path: start over at the end (else hold at the last point)
        bool glow = true;                   // on the shared staggered glow clock
        // Glow: the first glow this long after joining (nullopt: StaggerPhase over the roamers already glowing).
        std::optional<uint32> firstGlowInMs;
        // A chase first (a storm on its mark): chaseMs > 0 and a mark. The chase runs at chaseSpeed (0: the spec's
        // speed), then `after`: AfterChase::Roam (drift on in `mode`) or AfterChase::End (the unit is despawned).
        ObjectGuid chase;
        uint32 chaseMs = 0;
        float chaseSpeed = 0.f;
        AfterChase after = AfterChase::End;
        float speed = 0.f;                  // this unit's walking pace (0: the spec's)
    };

    struct RoamSpec
    {
        Arena const* arena = nullptr;       // Random: where legs end (required for Random)
        CleanSpot const* clean = nullptr;   // optional: a leg end must be clean (the boss's hazards, the floor)
        float speed = 2.5f;                 // yd/s: walking pace (a player runs 7)
        bool honorSlows = false;            // spectres and storms ignore slows by default
        bool ignorePathfinding = false;     // W25: straight legs (storms over a ramp's lip)
        float minLegYd = 8.f;
        float maxLegYd = 25.f;              // 0: no upper bound
        uint32 candidates = 16;             // random draws per leg
        float floorDeltaYd = 4.f;           // a leg end's floor within this of the arena's z band (CleanSpot::Clean)
        float reach = 1.5f;                 // a leg ends within this (2D)
        uint32 stuckMs = 3000;              // a leg with no progress this long: a new leg
        uint32 periodMs = kRoamPeriodMs;    // the glow clock
        uint32 glowMs = kRoamGlowMs;
        uint32 glowSpell = 0;               // the glow look, cast (triggered) on the unit at each glow start (0: none)
        // At each glow start: register the unit's circle (owner = the Roamers' owner, warn = glowMs) and return its
        // handle (kept, canceled on Remove / Stop); an invalid handle is fine (a look-only glow).
        std::function<BossMechanics::MechanicHandle(Unit* owner, Creature* roamer)> onGlow;
        std::function<void(Unit* owner, Creature* roamer)> onFire;  // the glow ran out
        // A chase ended with AfterChase::End (before the despawn) or the mark went (both modes).
        std::function<void(Unit* owner, Creature* roamer)> onChaseEnd;
        std::string logPrefix = "dungeon-kit roamers";
    };

    class Roamers
    {
    public:
        void Configure(RoamSpec spec) { _spec = std::move(spec); }
        RoamSpec const& Spec() const { return _spec; }

        // Takes `unit` into the set (refused: no owner, not in the world or on another map, dead, already in, or
        // Random with no arena). Starts its first leg (or its chase) at once; a glowing unit gets its stagger.
        bool Add(Unit* owner, Creature* unit, RoamJoin join = {});
        // Drops one unit (its circle canceled, its walk stopped; no despawn).
        void Remove(Unit* owner, ObjectGuid unit);

        // Every tick (the owner's UpdateAI): the legs, the chases, the glow clocks. Units that died or left are
        // dropped (their circles canceled).
        void Update(Unit* owner, uint32 diff);

        // Every exit: every walk and chase stopped, every kept circle canceled; the set is emptied (no despawn).
        void Stop(Unit* owner);
        // Stop, then despawn every unit (W15: the guids move into a local first).
        void DespawnAll(Unit* owner);

        std::size_t Size() const { return _units.size(); }
        bool Empty() const { return _units.empty(); }
        bool Contains(ObjectGuid unit) const;
        bool Glowing(ObjectGuid unit) const;
        std::vector<ObjectGuid> Guids() const;
        // The units glowing now.
        uint32 GlowingCount() const;

    private:
        struct Member
        {
            ObjectGuid guid;
            RoamJoin join;
            Walker walker;
            Chaser chaser;
            GlowClock glow;
            RoamPhaseClock phase;
            BossMechanics::MechanicHandle circle;
            std::size_t pathAt = 0;
            bool towardB = false;
            bool holding = false;       // Path without loop: at its end
            uint32 retryMs = 0;         // no leg end found: the next try
        };

        void NextLeg(Creature* c, Member& u);
        bool StartChase(Creature* c, Member& u);
        void CancelCircle(Unit* owner, Member& u);
        WalkSpec LegSpec(Member const& u) const;
        std::vector<uint32> GlowPhases() const;

        RoamSpec _spec;
        std::vector<Member> _units;
    };
}

#endif
