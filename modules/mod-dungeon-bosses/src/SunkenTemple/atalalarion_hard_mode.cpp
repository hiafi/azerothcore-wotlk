/*
 * mod-dungeon-bosses, Sunken Temple D7H: the hard mode The Wardens Return (heroic only, human only; handoff section
 * 3.7), the stub WP-S0 pre-wired (handoff section 3.2): the package's factory registration (AtalalarionFight.h) and
 * `.dbtest sunk atalhm info|state`. D7H fills it (the spec's hard mode); the pure half is WardensReturnLogic.h; the
 * trigger is the sixth statue lit in order on heroic (the instance's).
 *
 * The stub registers no factory yet: an armed pull runs as the plain heroic and D7 logs `atal atalhm no-package`, while
 * the instance still lights the loot bit (DATA_ATAL_HM_PULL) and writes SLOT_HM_ATALALARION at the kill. D7H registers
 * its package here.
 */

#include "Chat.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "AtalalarionFight.h"
#include "WardensReturnLogic.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk atalhm <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return SunkenTempleTest::ShowBossInfo(handler, WardensReturn::kEntry, WardensReturn::kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = SunkenTempleTest::GmInstance(handler);
        if (!instance)
            return false;
        SunkenTempleTest::PrintRunState(handler, instance);
        AtalalarionRework::AtalalarionFight* fight =
            AtalalarionRework::FindAtalalarionFight(handler->GetPlayer()->GetMap());
        handler->PSendSysMessage("package registered {}; fight live {}; hard mode pull {}",
            AtalalarionRework::WardensReturnRegistered() ? 1 : 0, fight ? 1 : 0, fight && fight->HardMode() ? 1 : 0);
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

void AddSC_atalalarion_hard_mode_rework()
{
    SunkenTempleTest::RegisterBoss(WardensReturn::kKey, TestCommands());
}
