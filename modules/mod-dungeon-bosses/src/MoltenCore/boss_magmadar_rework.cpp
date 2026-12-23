/*
 * mod-dungeon-bosses, Molten Core D2: Magmadar (docs/dungeons/molten-core-magmadar-rework.md; HANDOFF 3.2, 3.6, 3.7). A
 * stub by WP-S0; D2 owns this file. McRaidBossAI (MoltenCoreKit.h) already does the health per player, the pull, evade
 * and kill lines, the reset, the carried brands and the embers; the fight is D2's. No creature is bound to this script
 * yet: D2's data does that.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "MagmadarLogic.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreTestCommand.h"

using namespace Acore::ChatCommands;

namespace
{
    using namespace McMagmadar;

    struct boss_magmadar_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_magmadar_rework(Creature* creature) : McRaidBossAI(creature, kSlot) { }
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

void AddSC_boss_magmadar_rework()
{
    RegisterDungeonReworkCreatureAI(boss_magmadar_rework, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
