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
 *   (LaneCharge, Walker, SummonSet and CleanSpot's filter now live in the shared kit, src/Kit/DungeonKitLanes.h,
 *   promoted by Blackfathom Deeps KT-BFD F80 with the same code; the names above are using-declarations of them, and
 *   CleanSpot adds the slot's room.)
 *
 * Lambdas kept by these helpers capture guids only, never a Unit*.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_KIT_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_KIT_H

#include "ArenaGuard.h"
#include "Define.h"
#include "Duration.h"
#include "DungeonKit.h"
#include "DungeonKitLanes.h"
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
    // H2 LaneCharge, H3 Walker, SummonSet (W15): promoted to the shared kit (src/Kit/DungeonKitLanes.h, Blackfathom
    // Deeps KT-BFD F80) with the same code; these are Razorfen Kraul's names for them.
    using DungeonKit::kLaneChargePointId;
    using DungeonKit::LaneChargeSpec;
    using DungeonKit::LaneCharge;
    using DungeonKit::kWalkPointId;
    using DungeonKit::WalkSpec;
    using DungeonKit::Walker;
    using DungeonKit::SummonSet;

    // ----------------------------------------------------------------------------------------------------------------
    // CleanSpot (W23): the kit's, with the room of a Razorfen Kraul slot
    // ----------------------------------------------------------------------------------------------------------------
    class CleanSpot : public DungeonKit::CleanSpot
    {
    public:
        // The room of `slot` (ArenaFor) is the filter's room.
        explicit CleanSpot(uint32 slot, float margin = kCleanMarginYd);
    };
}

#endif
