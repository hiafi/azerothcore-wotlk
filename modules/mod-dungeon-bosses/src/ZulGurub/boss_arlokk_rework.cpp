/*
 * mod-dungeon-bosses, Zul'Gurub D5: High Priestess Arlokk (boss_arlokk_rework; creature 14515). STUB by WP-S0: a
 * melee placeholder on the raid boss frame (DungeonKit::RaidBossAI: count, health per player, test knobs, pull /
 * kill lines, the one end order). WP-D5 owns this file from now on.
 *
 * TODO(WP-D5): HANDOFF section 3.7.5 (and sections 3.5 rules 1-40, 3.6, 3.8, 3.9, 3.10, 3.12), SPEC lines 1532-1777
 * (Build spec 1745). It replaces the stock scripts:
 *   boss_arlokk, npc_zulian_prowler, go_gong_of_bethekk
 * What S0 already does:
 *   - the instance (instance_zulgurub_rework.cpp) keeps the slot, DATA_ARLOKK: its stock data id, its
 *     GetGuidData key and the pull latch (ZulGurubRework.h DATA_PULL_ARMED_BASE);
 *   - the hard mode (D5H, Bethekk): arlokk_hard_mode.cpp fights on this AI through the hooks header
 *     ArlokkFight.h this WP writes (SM D4 ThalnosFight.h pattern); the instance keeps the flag, the latch,
 *     the kill slot and the loot bit (rule 32);
 *   - `.dbtest zg arlokk info`, `.dbtest zg pull arlokk`, the raid frame's knobs (`.dbtest zg health|count`);
 *   - the ScriptName binding (wave 1, bound now) in
 *     apps/dbc-tools source/npcs/zul_gurub/arlokk.py; the encounter rows are DT-RH's;
 *   - `RegisterDungeonReworkCreatureAI` always.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "ArlokkLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;

struct boss_arlokk_rework : public DungeonKit::RaidBossAI
{
    explicit boss_arlokk_rework(Creature* creature) : RaidBossAI(creature, ZgArlokk::kSlot, MakeSpec()) { }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = ZgArlokk::kKey;
        spec.healthPerPlayer = ZgArlokk::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = ZgArlokk::kHeroicHealthPerPlayer;
        return spec;
    }

    // Df-8, rule 32: the offering latched by the instance at this pull (heroic only; the frame ANDs it with heroic).
    bool IsHardModePull() const override
    {
        return ZulGurubKit::IsHardModePull(me, ZgArlokk::kSlot);
    }
};

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, ZgArlokk::kEntry, ZgArlokk::kSlot);
    }

    ChatCommandTable const& ArlokkTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_arlokk_rework()
{
    RegisterDungeonReworkCreatureAI(boss_arlokk_rework, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(ZgArlokk::kKey, ArlokkTestCommands());
}
