/*
 * mod-dungeon-bosses, Blackfathom Deeps D8H: the hard mode The Void (heroic only, human only; handoff section 3.7),
 * the stub WP-S0 pre-wired (handoff section 3.2): the package's factory registration (AkumaiFight.h) and
 * `.dbtest bfd void info|state`. D8H fills it (the Dark Protection shield at 50%, the four Voidspawn, the Void kit);
 * the pure half is TheVoidLogic.h, the Reliquary is go_twilight_reliquary.cpp.
 *
 * The stub registers no factory yet: an armed pull runs as her plain heroic and D8 logs `akumai void no-package`,
 * while the instance still lights the loot bit (DATA_VOID_PULL). D8H registers its package here.
 */

#include "AkumaiFight.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "Chat.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "TheVoidLogic.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest bfd void <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_AKUMAI, SLOT_AKUMAI);
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = BlackfathomDeepsTest::GmInstance(handler);
        if (!instance)
            return false;
        BlackfathomDeepsTest::PrintRunState(handler, instance);
        AkumaiRework::AkumaiFight* fight = AkumaiRework::FindAkumaiFight(handler->GetPlayer()->GetMap());
        handler->PSendSysMessage("package registered {}; fight live {}; hard mode pull {}",
            AkumaiRework::AkumaiHardModeRegistered() ? 1 : 0, fight ? 1 : 0, fight && fight->HardMode() ? 1 : 0);
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_akumai_hard_mode_rework()
{
    BlackfathomDeepsTest::RegisterBoss(TheVoid::kKey, TestCommands());
}
