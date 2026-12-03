/*
 * mod-dungeon-bosses, Zul'Gurub D6: Bloodlord Mandokir (boss_mandokir_rework; creature 11382). STUB by WP-S0: a
 * melee placeholder on the raid boss frame (DungeonKit::RaidBossAI: count, health per player, test knobs, pull /
 * kill lines, the one end order). WP-D6 owns this file from now on.
 *
 * TODO(WP-D6): HANDOFF section 3.7.6 (and sections 3.5 rules 1-40, 3.6, 3.8, 3.9, 3.10, 3.12), SPEC lines 1778-1996
 * (Build spec 1967). It replaces the stock scripts:
 *   boss_mandokir, npc_ohgan, npc_chained_spirit, npc_vilebranch_speaker
 * What S0 already does:
 *   - the instance (instance_zulgurub_rework.cpp) keeps the slot, DATA_MANDOKIR: its stock data id, its
 *     GetGuidData key and the pull latch (ZulGurubRework.h DATA_PULL_ARMED_BASE);
 *   - `.dbtest zg mandokir info`, `.dbtest zg pull mandokir`, the raid frame's knobs (`.dbtest zg health|count`);
 *   - the ScriptName binding (wave 2: behind kWave2Bound / BIND_WAVE_2) in
 *     apps/dbc-tools source/npcs/zul_gurub/mandokir.py; the encounter rows are DT-RH's;
 *   - `RegisterDungeonReworkCreatureAI` only while kWave2Bound.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "MandokirLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;

struct boss_mandokir_rework : public DungeonKit::RaidBossAI
{
    explicit boss_mandokir_rework(Creature* creature) : RaidBossAI(creature, ZgMandokir::kSlot, MakeSpec()) { }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = ZgMandokir::kKey;
        spec.healthPerPlayer = ZgMandokir::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = ZgMandokir::kHeroicHealthPerPlayer;
        return spec;
    }
};

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, ZgMandokir::kEntry, ZgMandokir::kSlot);
    }

    ChatCommandTable const& MandokirTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_mandokir_rework()
{
    if (kWave2Bound)
        RegisterDungeonReworkCreatureAI(boss_mandokir_rework, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(ZgMandokir::kKey, MandokirTestCommands());
}
