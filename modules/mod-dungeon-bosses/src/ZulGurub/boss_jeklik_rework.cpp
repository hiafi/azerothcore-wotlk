/*
 * mod-dungeon-bosses, Zul'Gurub D1: High Priestess Jeklik (boss_jeklik_rework; creature 14517). STUB by WP-S0: a
 * melee placeholder on the raid boss frame (DungeonKit::RaidBossAI: count, health per player, test knobs, pull /
 * kill lines, the one end order). WP-D1 owns this file from now on.
 *
 * TODO(WP-D1): HANDOFF section 3.7.1 (and sections 3.5 rules 1-40, 3.6, 3.8, 3.9, 3.10, 3.12), SPEC lines 546-783
 * (Build spec 756). It replaces the stock scripts:
 *   boss_jeklik, npc_batrider (spell_batrider_bomb stays registered)
 * What S0 already does:
 *   - the instance (instance_zulgurub_rework.cpp) keeps the slot, DATA_JEKLIK: its stock data id, its
 *     GetGuidData key and the pull latch (ZulGurubRework.h DATA_PULL_ARMED_BASE);
 *   - the hard mode (D1H, The low flight): jeklik_hard_mode.cpp fights on this AI through the hooks header
 *     JeklikFight.h this WP writes (SM D4 ThalnosFight.h pattern); the instance keeps the flag, the latch,
 *     the kill slot and the loot bit (rule 32);
 *   - `.dbtest zg jeklik info`, `.dbtest zg pull jeklik`, the raid frame's knobs (`.dbtest zg health|count`);
 *   - the ScriptName binding (wave 1, bound now) in
 *     apps/dbc-tools source/npcs/zul_gurub/jeklik.py; the encounter rows are DT-RH's;
 *   - `RegisterDungeonReworkCreatureAI` always.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "JeklikLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;

struct boss_jeklik_rework : public DungeonKit::RaidBossAI
{
    explicit boss_jeklik_rework(Creature* creature) : RaidBossAI(creature, ZgJeklik::kSlot, MakeSpec()) { }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = ZgJeklik::kKey;
        spec.healthPerPlayer = ZgJeklik::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = ZgJeklik::kHeroicHealthPerPlayer;
        return spec;
    }

    // Df-8, rule 32: the offering latched by the instance at this pull (heroic only; the frame ANDs it with heroic).
    bool IsHardModePull() const override
    {
        return ZulGurubKit::IsHardModePull(me, ZgJeklik::kSlot);
    }
};

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, ZgJeklik::kEntry, ZgJeklik::kSlot);
    }

    ChatCommandTable const& JeklikTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_jeklik_rework()
{
    RegisterDungeonReworkCreatureAI(boss_jeklik_rework, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(ZgJeklik::kKey, JeklikTestCommands());
}
