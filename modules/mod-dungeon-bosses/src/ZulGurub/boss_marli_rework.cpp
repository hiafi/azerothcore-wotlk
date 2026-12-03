/*
 * mod-dungeon-bosses, Zul'Gurub D3: High Priestess Mar'li (boss_marli_rework; creature 14510). STUB by WP-S0: a
 * melee placeholder on the raid boss frame (DungeonKit::RaidBossAI: count, health per player, test knobs, pull /
 * kill lines, the one end order). WP-D3 owns this file from now on.
 *
 * TODO(WP-D3): HANDOFF section 3.7.3 (and sections 3.5 rules 1-40, 3.6, 3.8, 3.9, 3.10, 3.12), SPEC lines 1027-1272
 * (Build spec 1235). It replaces the stock scripts:
 *   boss_marli, npc_spawn_of_marli (spell_hatch_eggs, spell_enveloping_webs, spell_marli_transform stay registered)
 * What S0 already does:
 *   - the instance (instance_zulgurub_rework.cpp) keeps the slot, DATA_MARLI: its stock data id, its
 *     GetGuidData key and the pull latch (ZulGurubRework.h DATA_PULL_ARMED_BASE);
 *   - the hard mode (D3H, Two bodies): marli_hard_mode.cpp fights on this AI through the hooks header
 *     MarliFight.h this WP writes (SM D4 ThalnosFight.h pattern); the instance keeps the flag, the latch,
 *     the kill slot and the loot bit (rule 32);
 *   - `.dbtest zg marli info`, `.dbtest zg pull marli`, the raid frame's knobs (`.dbtest zg health|count`);
 *   - the ScriptName binding (wave 1, bound now) in
 *     apps/dbc-tools source/npcs/zul_gurub/marli.py; the encounter rows are DT-RH's;
 *   - `RegisterDungeonReworkCreatureAI` always.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "MarliLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;

struct boss_marli_rework : public DungeonKit::RaidBossAI
{
    explicit boss_marli_rework(Creature* creature) : RaidBossAI(creature, ZgMarli::kSlot, MakeSpec()) { }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = ZgMarli::kKey;
        spec.healthPerPlayer = ZgMarli::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = ZgMarli::kHeroicHealthPerPlayer;
        return spec;
    }

    // Df-8, rule 32: the offering latched by the instance at this pull (heroic only; the frame ANDs it with heroic).
    bool IsHardModePull() const override
    {
        return ZulGurubKit::IsHardModePull(me, ZgMarli::kSlot);
    }
};

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, ZgMarli::kEntry, ZgMarli::kSlot);
    }

    ChatCommandTable const& MarliTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_marli_rework()
{
    RegisterDungeonReworkCreatureAI(boss_marli_rework, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(ZgMarli::kKey, MarliTestCommands());
}
