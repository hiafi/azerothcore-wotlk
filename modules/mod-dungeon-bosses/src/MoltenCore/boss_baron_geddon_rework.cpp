/*
 * mod-dungeon-bosses, Molten Core D6: Baron Geddon (docs/dungeons/molten-core-baron-geddon-rework.md; HANDOFF 3.2, 3.6,
 * 3.7). A stub by WP-S0; D6 owns this file. McRaidBossAI (MoltenCoreKit.h) already does the health per player, the
 * pull, evade and kill lines, the reset, the carried brands and the embers; the fight is D6's. No creature is bound to
 * this script yet: D6's data does that.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GeddonLogic.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreTestCommand.h"

using namespace Acore::ChatCommands;

namespace
{
    using namespace McGeddon;

    struct boss_baron_geddon_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_baron_geddon_rework(Creature* creature) : McRaidBossAI(creature, kSlot) { }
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

void AddSC_boss_baron_geddon_rework()
{
    RegisterDungeonReworkCreatureAI(boss_baron_geddon_rework, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
