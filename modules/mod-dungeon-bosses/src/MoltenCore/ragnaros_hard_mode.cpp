/*
 * mod-dungeon-bosses, Molten Core D10H: Ragnaros's hard mode, the seven runes (docs/dungeons/
 * molten-core-ragnaros-rework.md "Hard mode"; HANDOFF 3.7 D10H, 3.11). A stub by WP-S0; D10H owns this file. The hooks
 * it fills and the fight calls it makes are RagnarosFight.h; it never edits boss_ragnaros_rework.cpp. The stub package
 * does nothing: a hard mode pull is the heroic fight with the seven brands.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreTestCommand.h"
#include "RagnarosFight.h"
#include "SevenRunesLogic.h"
#include <memory>

using namespace Acore::ChatCommands;

namespace
{
    using namespace McSevenRunes;

    class SevenRunes : public McRagnaros::SevenRunesPackage
    {
    };

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_ragnaros_hard_mode_rework()
{
    McRagnaros::RegisterSevenRunes([](McRagnaros::RagnarosFight& /*fight*/) { return std::make_unique<SevenRunes>(); });
    McTest::RegisterBoss(kHardModeKey, TestCommands());
}
