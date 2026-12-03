/*
 * mod-dungeon-bosses, Zul'Gurub D4: High Priest Thekal (boss_thekal_rework; creature 14509). STUB by WP-S0: a
 * melee placeholder on the raid boss frame (DungeonKit::RaidBossAI: count, health per player, test knobs, pull /
 * kill lines, the one end order). WP-D4 owns this file from now on.
 *
 * TODO(WP-D4): HANDOFF section 3.7.4 (and sections 3.5 rules 1-40, 3.6, 3.8, 3.9, 3.10, 3.12), SPEC lines 1273-1531
 * (Build spec 1494). It replaces the stock scripts:
 *   boss_thekal, npc_zealot_lorkhan, npc_zealot_zath
 * What S0 already does:
 *   - the instance (instance_zulgurub_rework.cpp) keeps the slot, DATA_THEKAL: its stock data id, its
 *     GetGuidData key and the pull latch (ZulGurubRework.h DATA_PULL_ARMED_BASE);
 *   - the hard mode (D4H, Tigers): thekal_hard_mode.cpp fights on this AI through the hooks header
 *     ThekalFight.h this WP writes (SM D4 ThalnosFight.h pattern); the instance keeps the flag, the latch,
 *     the kill slot and the loot bit (rule 32);
 *   - `.dbtest zg thekal info`, `.dbtest zg pull thekal`, the raid frame's knobs (`.dbtest zg health|count`);
 *   - the ScriptName binding (wave 1, bound now) in
 *     apps/dbc-tools source/npcs/zul_gurub/thekal.py; the encounter rows are DT-RH's;
 *   - `RegisterDungeonReworkCreatureAI` always.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "ThekalLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;

struct boss_thekal_rework : public DungeonKit::RaidBossAI
{
    explicit boss_thekal_rework(Creature* creature) : RaidBossAI(creature, ZgThekal::kSlot, MakeSpec()) { }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = ZgThekal::kKey;
        spec.healthPerPlayer = ZgThekal::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = ZgThekal::kHeroicHealthPerPlayer;
        return spec;
    }

    // Df-8, rule 32: the offering latched by the instance at this pull (heroic only; the frame ANDs it with heroic).
    bool IsHardModePull() const override
    {
        return ZulGurubKit::IsHardModePull(me, ZgThekal::kSlot);
    }
};

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, ZgThekal::kEntry, ZgThekal::kSlot);
    }

    ChatCommandTable const& ThekalTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_thekal_rework()
{
    RegisterDungeonReworkCreatureAI(boss_thekal_rework, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(ZgThekal::kKey, ThekalTestCommands());
}
