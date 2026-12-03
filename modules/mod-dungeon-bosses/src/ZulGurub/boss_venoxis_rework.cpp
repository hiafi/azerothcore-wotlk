/*
 * mod-dungeon-bosses, Zul'Gurub D2: High Priest Venoxis (boss_venoxis_rework; creature 14507). STUB by WP-S0: a
 * melee placeholder on the raid boss frame (DungeonKit::RaidBossAI: count, health per player, test knobs, pull /
 * kill lines, the one end order). WP-D2 owns this file from now on.
 *
 * TODO(WP-D2): HANDOFF section 3.7.2 (and sections 3.5 rules 1-40, 3.6, 3.8, 3.9, 3.10, 3.12), SPEC lines 784-1026
 * (Build spec 999). It replaces the stock scripts:
 *   boss_venoxis and the four linked cobra rows 52323-52326 (Df-30)
 * What S0 already does:
 *   - the instance (instance_zulgurub_rework.cpp) keeps the slot, DATA_VENOXIS: its stock data id, its
 *     GetGuidData key and the pull latch (ZulGurubRework.h DATA_PULL_ARMED_BASE);
 *   - the hard mode (D2H, Serenity): venoxis_hard_mode.cpp fights on this AI through the hooks header
 *     VenoxisFight.h this WP writes (SM D4 ThalnosFight.h pattern); the instance keeps the flag, the latch,
 *     the kill slot and the loot bit (rule 32);
 *   - `.dbtest zg venoxis info`, `.dbtest zg pull venoxis`, the raid frame's knobs (`.dbtest zg health|count`);
 *   - the ScriptName binding (wave 1, bound now) in
 *     apps/dbc-tools source/npcs/zul_gurub/venoxis.py; the encounter rows are DT-RH's;
 *   - `RegisterDungeonReworkCreatureAI` always.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "VenoxisLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;

struct boss_venoxis_rework : public DungeonKit::RaidBossAI
{
    explicit boss_venoxis_rework(Creature* creature) : RaidBossAI(creature, ZgVenoxis::kSlot, MakeSpec()) { }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = ZgVenoxis::kKey;
        spec.healthPerPlayer = ZgVenoxis::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = ZgVenoxis::kHeroicHealthPerPlayer;
        return spec;
    }

    // Df-8, rule 32: the offering latched by the instance at this pull (heroic only; the frame ANDs it with heroic).
    bool IsHardModePull() const override
    {
        return ZulGurubKit::IsHardModePull(me, ZgVenoxis::kSlot);
    }
};

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, ZgVenoxis::kEntry, ZgVenoxis::kSlot);
    }

    ChatCommandTable const& VenoxisTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_venoxis_rework()
{
    RegisterDungeonReworkCreatureAI(boss_venoxis_rework, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(ZgVenoxis::kKey, VenoxisTestCommands());
}
