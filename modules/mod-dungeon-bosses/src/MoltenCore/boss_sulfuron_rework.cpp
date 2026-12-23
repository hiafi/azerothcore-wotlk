/*
 * mod-dungeon-bosses, Molten Core D7: Sulfuron Harbinger (docs/dungeons/molten-core-sulfuron-harbinger-rework.md;
 * HANDOFF 3.2, 3.6, 3.7). A stub by WP-S0; D7 owns this file. McRaidBossAI (MoltenCoreKit.h) already does the health
 * per player, the pull, evade and kill lines, the reset, the carried brands and the embers; the fight is D7's. No
 * creature is bound to this script yet: D7's data does that.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreTestCommand.h"
#include "SulfuronLogic.h"

using namespace Acore::ChatCommands;

namespace
{
    using namespace McSulfuron;

    struct boss_sulfuron_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_sulfuron_rework(Creature* creature) : McRaidBossAI(creature, kSlot) { }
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

void AddSC_boss_sulfuron_rework()
{
    RegisterDungeonReworkCreatureAI(boss_sulfuron_rework, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
