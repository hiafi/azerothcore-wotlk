/*
 * mod-dungeon-bosses, Zul'Gurub D10: Hakkar (boss_hakkar_rework; creature 14834). STUB by WP-S0: a melee
 * placeholder on the raid boss frame (DungeonKit::RaidBossAI: count, health per player, test knobs, pull / kill
 * lines, the one end order). WP-D10 owns this file from now on.
 *
 * TODO(WP-D10): HANDOFF section 3.7.10 (and sections 3.5 rules 1-40, 3.6, 3.8, 3.9, 3.10, 3.12), SPEC lines 2593-2852
 * (Build spec 2819). It replaces the stock scripts:
 *   boss_hakkar (its five area trigger speeches and spell_blood_siphon stay; spell_hakkar_power_down retired with
 *   its spell, ruling 9)
 * What S0 already does:
 *   - the instance (instance_zulgurub_rework.cpp) keeps the slot, DATA_HAKKAR: its stock data id, its
 *     GetGuidData key and the pull latch (ZulGurubRework.h DATA_PULL_ARMED_BASE);
 *   - the hard mode (D10H, Aspects): hakkar_hard_mode.cpp fights on this AI through the hooks header
 *     HakkarFight.h this WP writes (SM D4 ThalnosFight.h pattern); the instance keeps the flag, the latch,
 *     the kill slot and the loot bit (rule 32);
 *   - `.dbtest zg hakkar info`, `.dbtest zg pull hakkar`, the raid frame's knobs (`.dbtest zg health|count`);
 *   - the ScriptName binding (wave 2: behind kWave2Bound / BIND_WAVE_2) in
 *     apps/dbc-tools source/npcs/zul_gurub/hakkar.py; the encounter rows are DT-RH's;
 *   - `RegisterDungeonReworkCreatureAI` only while kWave2Bound.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "HakkarLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;

struct boss_hakkar_rework : public DungeonKit::RaidBossAI
{
    explicit boss_hakkar_rework(Creature* creature) : RaidBossAI(creature, ZgHakkar::kSlot, MakeSpec()) { }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = ZgHakkar::kKey;
        spec.healthPerPlayer = ZgHakkar::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = ZgHakkar::kHeroicHealthPerPlayer;
        // Section 7 #7 A: the hard mode items draw into the ladder chest by script (D10H), never by the loot bit.
        spec.hardModeLoot = false;
        return spec;
    }

    // Ruling 9, section 7 #4 A: a heroic pull with at least one aspect is the hard mode (the instance's latch).
    bool IsHardModePull() const override
    {
        return ZulGurubKit::IsHardModePull(me, ZgHakkar::kSlot);
    }

    // The aspects in force at the pull, on the pull line (rule 33).
    int32 PullAspects() const override
    {
        return int32(ZulGurubKit::AspectCount(ZulGurubKit::ZgInstance(me)));
    }
};

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, ZgHakkar::kEntry, ZgHakkar::kSlot);
    }

    ChatCommandTable const& HakkarTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_hakkar_rework()
{
    if (kWave2Bound)
        RegisterDungeonReworkCreatureAI(boss_hakkar_rework, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(ZgHakkar::kKey, HakkarTestCommands());
}
