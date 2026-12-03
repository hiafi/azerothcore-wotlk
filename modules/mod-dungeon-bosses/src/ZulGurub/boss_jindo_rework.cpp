/*
 * mod-dungeon-bosses, Zul'Gurub D9: Jin'do the Hexxer (boss_jindo_rework; creature 11380). STUB by WP-S0: a melee
 * placeholder on the raid boss frame (DungeonKit::RaidBossAI: count, health per player, test knobs, pull / kill
 * lines, the one end order). WP-D9 owns this file from now on.
 *
 * TODO(WP-D9): HANDOFF section 3.7.9 (and sections 3.5 rules 1-40, 3.6, 3.8, 3.9, 3.10, 3.12), SPEC lines 2399-2592
 * (Build spec 2567). It replaces the stock scripts:
 *   boss_jindo, npc_shade_of_jindo, npc_healing_ward, npc_brain_wash_totem
 * What S0 already does:
 *   - the instance (instance_zulgurub_rework.cpp) keeps the slot, DATA_JINDO: its stock data id, its
 *     GetGuidData key and the pull latch (ZulGurubRework.h DATA_PULL_ARMED_BASE);
 *   - `.dbtest zg jindo info`, `.dbtest zg pull jindo`, the raid frame's knobs (`.dbtest zg health|count`);
 *   - the ScriptName binding (wave 2: behind kWave2Bound / BIND_WAVE_2) in
 *     apps/dbc-tools source/npcs/zul_gurub/jindo.py; the encounter rows are DT-RH's;
 *   - `RegisterDungeonReworkCreatureAI` only while kWave2Bound.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "JindoLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;

struct boss_jindo_rework : public DungeonKit::RaidBossAI
{
    explicit boss_jindo_rework(Creature* creature) : RaidBossAI(creature, ZgJindo::kSlot, MakeSpec()) { }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = ZgJindo::kKey;
        spec.healthPerPlayer = ZgJindo::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = ZgJindo::kHeroicHealthPerPlayer;
        return spec;
    }
};

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, ZgJindo::kEntry, ZgJindo::kSlot);
    }

    ChatCommandTable const& JindoTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_jindo_rework()
{
    if (kWave2Bound)
        RegisterDungeonReworkCreatureAI(boss_jindo_rework, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(ZgJindo::kKey, JindoTestCommands());
}
