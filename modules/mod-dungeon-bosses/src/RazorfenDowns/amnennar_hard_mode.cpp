/*
 * mod-dungeon-bosses, Razorfen Downs D6H: the hard mode The Long Cold (heroic only, human only; handoff section 3.7),
 * the stub WP-S0 pre-wired (handoff section 3.2): the package's factory registration (AmnennarFight.h) and
 * `.dbtest rfd longcold info|state`. D6H fills it (Cast Down through KT-RFD's Climb, Deepening Cold, the ramp storms
 * and spectres, Death and Decay that never fades); the pure half is TheLongColdLogic.h, the Phylactery is
 * go_coldbringers_phylactery.cpp.
 *
 * The stub registers no factory yet: an armed pull runs as his plain heroic and D6 logs `amnennar longcold
 * no-package`, while the instance still lights the loot bit (DATA_LONG_COLD_PULL). D6H registers its package here.
 */

#include "AmnennarFight.h"
#include "Chat.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "TheLongColdLogic.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest rfd longcold <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenDownsTest::ShowBossInfo(handler, NPC_AMNENNAR, SLOT_AMNENNAR);
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = RazorfenDownsTest::GmInstance(handler);
        if (!instance)
            return false;
        RazorfenDownsTest::PrintRunState(handler, instance);
        AmnennarRework::AmnennarFight* fight = AmnennarRework::FindAmnennarFight(handler->GetPlayer()->GetMap());
        handler->PSendSysMessage("package registered {}; fight live {}; hard mode pull {}",
            AmnennarRework::AmnennarHardModeRegistered() ? 1 : 0, fight ? 1 : 0, fight && fight->HardMode() ? 1 : 0);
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

void AddSC_amnennar_hard_mode_rework()
{
    RazorfenDownsTest::RegisterBoss(TheLongCold::kKey, TestCommands());
}
