/*
 * mod-dungeon-bosses, Zul'Gurub D7: Gahz'ranka (boss_gahzranka_rework; creature 15114). STUB by WP-S0: a melee
 * placeholder on the raid boss frame (DungeonKit::RaidBossAI: count, health per player, test knobs, pull / kill
 * lines, the one end order). WP-D7 owns this file from now on.
 *
 * TODO(WP-D7): HANDOFF section 3.7.7 (and sections 3.5 rules 1-40, 3.6, 3.8, 3.9, 3.10, 3.12), SPEC lines 1997-2188
 * (Build spec 2164). It replaces the stock scripts:
 *   boss_gahzranka, spell_pagles_point_cast (the lure: D7 routes it through ZulGurubKit::SummonEncounter)
 * What S0 already does:
 *   - the instance (instance_zulgurub_rework.cpp) keeps the slot, DATA_GAHZRANKA: its stock data id, its
 *     GetGuidData key and the pull latch (ZulGurubRework.h DATA_PULL_ARMED_BASE);
 *   - `.dbtest zg gahzranka info`, `.dbtest zg pull gahzranka`, the raid frame's knobs (`.dbtest zg health|count`);
 *   - the ScriptName binding (wave 2: behind kWave2Bound / BIND_WAVE_2) in
 *     apps/dbc-tools source/npcs/zul_gurub/gahzranka.py; the encounter rows are DT-RH's;
 *   - `RegisterDungeonReworkCreatureAI` only while kWave2Bound.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "GahzrankaLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;

struct boss_gahzranka_rework : public DungeonKit::RaidBossAI
{
    explicit boss_gahzranka_rework(Creature* creature) : RaidBossAI(creature, ZgGahzranka::kSlot, MakeSpec()) { }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = ZgGahzranka::kKey;
        spec.healthPerPlayer = ZgGahzranka::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = ZgGahzranka::kHeroicHealthPerPlayer;
        return spec;
    }
};

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, ZgGahzranka::kEntry, ZgGahzranka::kSlot);
    }

    ChatCommandTable const& GahzrankaTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_gahzranka_rework()
{
    if (kWave2Bound)
        RegisterDungeonReworkCreatureAI(boss_gahzranka_rework, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(ZgGahzranka::kKey, GahzrankaTestCommands());
}
