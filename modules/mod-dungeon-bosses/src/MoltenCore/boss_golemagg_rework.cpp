/*
 * mod-dungeon-bosses, Molten Core D8: Golemagg (docs/dungeons/molten-core-golemagg-rework.md; HANDOFF 3.2, 3.6, 3.7). A
 * stub by WP-S0; D8 owns this file. McRaidBossAI (MoltenCoreKit.h) already does the health per player, the pull, evade
 * and kill lines, the reset, the carried brands and the embers; the fight is D8's. No creature is bound to this script
 * yet: D8's data does that.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GolemaggLogic.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreTestCommand.h"

using namespace Acore::ChatCommands;

namespace
{
    using namespace McGolemagg;

    struct boss_golemagg_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_golemagg_rework(Creature* creature) : McRaidBossAI(creature, kSlot) { }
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

void AddSC_boss_golemagg_rework()
{
    RegisterDungeonReworkCreatureAI(boss_golemagg_rework, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
