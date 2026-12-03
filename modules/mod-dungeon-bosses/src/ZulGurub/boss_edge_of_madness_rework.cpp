/*
 * mod-dungeon-bosses, Zul'Gurub D8: The Edge of Madness (boss_edge_of_madness_rework; creature 15082, 15083,
 * 15084, 15085). STUB by WP-S0: a melee placeholder on the raid boss frame (DungeonKit::RaidBossAI: count, health
 * per player, test knobs, pull / kill lines, the one end order). WP-D8 owns this file from now on.
 *
 * TODO(WP-D8): HANDOFF section 3.7.8 (and sections 3.5 rules 1-40, 3.6, 3.8, 3.9, 3.10, 3.12), SPEC lines 2189-2398
 * (Build spec 2366). It replaces the stock scripts:
 *   boss_grilek, boss_hazzarah, boss_renataki, boss_wushoolay, go_brazier_of_madness (D8 routes the brazier through
 *   ZulGurubKit::SummonEncounter)
 * What S0 already does:
 *   - the instance (instance_zulgurub_rework.cpp) keeps the slot, DATA_EDGE_OF_MADNESS: its stock data id, its
 *     GetGuidData key and the pull latch (ZulGurubRework.h DATA_PULL_ARMED_BASE);
 *   - `.dbtest zg edge info`, `.dbtest zg pull edge`, the raid frame's knobs (`.dbtest zg health|count`);
 *   - the ScriptName binding (wave 2: behind kWave2Bound / BIND_WAVE_2) in
 *     apps/dbc-tools source/npcs/zul_gurub/edge.py; the encounter rows are DT-RH's;
 *   - `RegisterDungeonReworkCreatureAI` only while kWave2Bound.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "EdgeOfMadnessLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;

struct boss_edge_of_madness_rework : public DungeonKit::RaidBossAI
{
    explicit boss_edge_of_madness_rework(Creature* creature) : RaidBossAI(creature, ZgEdge::kSlot, MakeSpec()) { }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = ZgEdge::kKey;
        spec.healthPerPlayer = ZgEdge::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = ZgEdge::kHeroicHealthPerPlayer;
        return spec;
    }
};

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, ZgEdge::kEntry, ZgEdge::kSlot);
    }

    ChatCommandTable const& EdgeOfMadnessTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_edge_of_madness_rework()
{
    if (kWave2Bound)
        RegisterDungeonReworkCreatureAI(boss_edge_of_madness_rework, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(ZgEdge::kKey, EdgeOfMadnessTestCommands());
}
