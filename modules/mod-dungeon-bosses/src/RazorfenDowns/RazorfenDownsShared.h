/*
 * mod-dungeon-bosses, Razorfen Downs: the engine glue of the skeleton (WP-S0; handoff section 3.2 "Shared helpers",
 * section 3.11 F76). The pure half is RazorfenDownsRework.h (ids, rules, rooms); the shared patterns P3, P6 and P8 and
 * KT-RFD's Climb are RazorfenDownsKit.h; the shared kit (src/Kit/) is under all of it. Owned by WP-S0 until it reports,
 * then by the orchestrator (a WP asks for a change in its report).
 *
 *   NoAssist              rule 29, LESSONS L1: SetAssistanceTimer(0) every UpdateAI, before UpdateVictim() (the
 *                         template's DONT_CALL_ASSISTANCE stops only the first call). Every boss and boss add, called
 *                         qualified: `RazorfenDownsRework::NoAssist(me);` (tests/razorfen_downs_test.cpp checks every
 *                         `struct boss_` of every listed boss file).
 *   LeashOptions          the arena guard of a Razorfen Downs boss: the arena leash, no grips (the kit's LeashPreset).
 *   OnBossPull            the pull line: "razorfen-downs-build <boss> pull health=<max> heroic=<0|1> hardmode=<0|1>".
 *   LogFiring             a firing line: "razorfen-downs-build <boss> <mechanic> hp=<pct> t=<s>[ <detail>]".
 *   BoundsOf, FloorBounds the bots' hard bounds (`.Within(...)`): a slot's room (ArenaFor) with its z band (RB-80).
 *   Instance helpers      RfdInstance (the instance or nullptr off map 129 or under another script), SlotState.
 *   RandomPlayer          the "random player" of the specs: the tank included unless the spec says otherwise (rule
 *                         93); RandomPlayerRule() for PickPlayers.
 *   IsBotPlayer           a playerbot (no live socket): bots never use the Phylactery; they start the Idol only
 *                         through DC's gossip event ("Begin the ritual", action 1001).
 *
 *   RazorfenDownsShared::CleanSpot   W23: the kit's cover filter (src/Kit/DungeonKitLanes.h) with a slot's room, or
 *                         any arena (Ragglesnout's: RagglesnoutArena()).
 *   RazorfenDownsShared::SummonSet, Walker, LaneCharge: the kit's, named here for the boss files.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_SHARED_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_SHARED_H

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Define.h"
#include "DungeonKit.h"
#include "DungeonKitLanes.h"
#include "MechanicRegistry.h"
#include "RazorfenDownsRework.h"
#include <string>

class Creature;
class InstanceScript;
class Player;
class WorldObject;

namespace RazorfenDownsRework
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

    InstanceScript* RfdInstance(WorldObject const* o);

    uint32 SlotState(InstanceScript const* instance, uint32 slot);

    DungeonKit::PickRule RandomPlayerRule(float maxRange = 100.f);
    Player* RandomPlayer(Creature* me, float maxRange = 100.f);

    bool IsBotPlayer(Player const* player);
}

namespace RazorfenDownsShared
{
    using DungeonKit::kLaneChargePointId;
    using DungeonKit::LaneChargeSpec;
    using DungeonKit::LaneCharge;
    using DungeonKit::kWalkPointId;
    using DungeonKit::WalkSpec;
    using DungeonKit::Walker;
    using DungeonKit::SummonSet;

    // CleanSpot (W23): the kit's, with the room of a Razorfen Downs slot or any arena.
    class CleanSpot : public DungeonKit::CleanSpot
    {
    public:
        explicit CleanSpot(uint32 slot, float margin = DungeonKit::kCleanMarginYd);
        CleanSpot(RazorfenDownsRework::Arena room, float margin);
    };
}

#endif
