/*
 * mod-dungeon-bosses, Molten Core D3: Gehennas (docs/dungeons/molten-core-gehennas-rework.md; HANDOFF 3.2, 3.6, 3.7). A
 * stub by WP-S0; D3 owns this file. McRaidBossAI (MoltenCoreKit.h) already does the health per player, the pull, evade
 * and kill lines, the reset, the carried brands and the embers; the fight is D3's. No creature is bound to this script
 * yet: D3's data does that.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GehennasLogic.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreTestCommand.h"

using namespace Acore::ChatCommands;

namespace
{
    using namespace McGehennas;

    struct boss_gehennas_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_gehennas_rework(Creature* creature) : McRaidBossAI(creature, kSlot) { }
    };

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
            { "info", McTest::BossInfo<kSlot>, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_gehennas_rework()
{
    RegisterDungeonReworkCreatureAI(boss_gehennas_rework, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
