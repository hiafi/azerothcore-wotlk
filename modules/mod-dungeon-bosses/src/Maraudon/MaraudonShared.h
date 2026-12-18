/*
 * mod-dungeon-bosses, Maraudon: the engine glue of the skeleton (WP-S0; handoff section 3.2 "Shared helpers", section
 * 3.11 P2, P10, P11). The pure half is MaraudonRework.h (ids, rules, rooms, the floor filter's SlideInward); the shared
 * kit (src/Kit/) is under all of it (KT-MAR's KillOrderBook, Chaser ramp, Feast, moving mine and wall-clipped segment
 * are kit pieces; there are no MaraudonKit files). Owned by WP-S0 until it reports, then by the orchestrator (a WP asks
 * for a change in its report).
 *
 *   NoAssist              rule 29, LESSONS L1: SetAssistanceTimer(0) every UpdateAI, before UpdateVictim() (the
 *                         template's DONT_CALL_ASSISTANCE stops only the first call). Every boss and boss add, called
 *                         qualified: `MaraudonRework::NoAssist(me);` (tests/mara_test.cpp checks every `struct boss_`
 *                         of every listed boss file).
 *   LeashOptions          the arena guard of a Maraudon boss: the arena leash, no grips (the kit's LeashPreset).
 *   OnBossPull            the pull line: "maraudon-build <boss> pull health=<max> heroic=<0|1> hardmode=<0|1>".
 *   LogFiring             a firing line: "maraudon-build <boss> <mechanic> hp=<pct> t=<s>[ <detail>]".
 *   BoundsOf, FloorBounds the bots' hard bounds (`.Within(...)`): a slot's room (ArenaFor) with its z band (RB-80).
 *   Instance helpers      MaraInstance (the instance or nullptr off map 349 or under another script), SlotState.
 *   RandomPlayer          the "random player" of the specs: the tank included unless the spec says otherwise (rule
 *                         93, "mechanics include the tank"); RandomPlayerRule() for PickPlayers.
 *   IsBotPlayer           a playerbot (no live socket): bots never talk to the Bound Spirit (rule 34).
 *
 *   The floor filter (P2, rule 133; section 7 #20 A, #21 A): every random pick, landing and throw of a Maraudon boss
 *   goes through FloorAt / SlideToFloor / FloorAtBearing with the slot's FloorFilter (FloorFilterFor). A cell passes
 *   when the map floor under it sits within the filter's z band of zRef, inside the room, under water no deeper than
 *   maxWadeYd (WadeDepth: the liquid level over the floor) and, when asked, reachable on the navmesh from `ref`. A
 *   failed pick slides inward toward the centre (SlideInward) down to minFromCenterYd; nothing there: nullopt, and
 *   the caller re-rolls or skips the firing (logged by the caller).
 *
 *   MaraudonShared::CleanSpot   W23: the kit's cover filter (src/Kit/DungeonKitLanes.h) with a slot's room, or any
 *                         arena (Meshlok's: MeshlokArena()).
 *   MaraudonShared::SummonSet, Walker, LaneCharge: the kit's, named here for the boss files.
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_SHARED_H
#define MOD_DUNGEON_BOSSES_MARAUDON_SHARED_H

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Define.h"
#include "DungeonKit.h"
#include "DungeonKitLanes.h"
#include "MaraudonRework.h"
#include "MechanicRegistry.h"
#include "Position.h"
#include <optional>
#include <string>

class Creature;
class InstanceScript;
class Player;
class WorldObject;

namespace MaraudonRework
{
    void NoAssist(Creature* me);

    uint32 constexpr kLeashNoTargetMs = 10000;      // evade after 10 s with no target inside
    uint32 constexpr kLeashBossGraceMs = 2000;      // the boss himself off it this long
    bool constexpr kLeashSwitchToInside = true;

    DungeonKit::ArenaGuardOptions LeashOptions(std::string const& boss);

    void OnBossPull(Creature* boss, char const* bossKey, bool hardMode = false);

    // `fightMs`: the time since the pull (the boss WP's own clock).
    void LogFiring(Creature* boss, char const* bossKey, char const* mechanic, uint32 fightMs,
        std::string const& detail = {});

    BossMechanics::SpotBounds BoundsOf(Arena const& arena);
    BossMechanics::SpotBounds FloorBounds(uint32 slot);

    InstanceScript* MaraInstance(WorldObject const* o);

    uint32 SlotState(InstanceScript const* instance, uint32 slot);

    DungeonKit::PickRule RandomPlayerRule(float maxRange = 100.f);
    Player* RandomPlayer(Creature* me, float maxRange = 100.f);

    bool IsBotPlayer(Player const* player);

    // ----------------------------------------------------------------------------------------------------------------
    // The floor filter (P2, rule 133)
    // ----------------------------------------------------------------------------------------------------------------
    struct FloorFilter
    {
        Arena room;                             // empty: no room test
        float zRef = 0.f;                       // the floor's expected height (the boss's z, a measured floor)
        float zBand = 4.f;                      // a floor more than this above or below zRef is not this floor
        float maxWadeYd = kWadeMaxYd;           // 1.5: water over the floor deeper than this fails the cell
        float minFromCenterYd = kSlideMinYd;    // 10: the slide stops here
        float stepYd = kSlideStepYd;            // 1
        bool reachable = false;                 // also on the navmesh, reachable from `ref`
    };

    // The slot's room (ArenaFor) at zRef; MeshlokFloorFilter for the rare's pool.
    FloorFilter FloorFilterFor(uint32 slot, float zRef);
    FloorFilter MeshlokFloorFilter(float zRef);

    // The liquid over the floor at (x, y): the liquid level minus floorZ, 0 when dry or the level is below the floor.
    float WadeDepth(WorldObject const* ref, float x, float y, float floorZ);

    // The floor cell at `p` (facing 0), or nothing when it fails the filter.
    std::optional<Position> FloorAt(WorldObject const* ref, FloorFilter const& filter, Vec2 p);
    // `wanted` itself, else the first cell inward toward `center` (SlideInward); faces away from `center`.
    std::optional<Position> SlideToFloor(WorldObject const* ref, FloorFilter const& filter, Vec2 center, Vec2 wanted);
    // The point `distance` yd from `center` along `bearing`, slid inward when it fails (a ring point, a throw).
    std::optional<Position> FloorAtBearing(WorldObject const* ref, FloorFilter const& filter, Vec2 center,
        float bearing, float distance);
}

namespace MaraudonShared
{
    using DungeonKit::kLaneChargePointId;
    using DungeonKit::LaneChargeSpec;
    using DungeonKit::LaneCharge;
    using DungeonKit::kWalkPointId;
    using DungeonKit::WalkSpec;
    using DungeonKit::Walker;
    using DungeonKit::SummonSet;

    // CleanSpot (W23): the kit's, with the room of a Maraudon slot or any arena.
    class CleanSpot : public DungeonKit::CleanSpot
    {
    public:
        explicit CleanSpot(uint32 slot, float margin = DungeonKit::kCleanMarginYd);
        CleanSpot(MaraudonRework::Arena room, float margin);
    };
}

#endif
