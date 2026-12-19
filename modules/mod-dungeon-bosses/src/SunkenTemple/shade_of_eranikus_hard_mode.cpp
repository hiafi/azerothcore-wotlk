/*
 * mod-dungeon-bosses, Sunken Temple D6H: the hard mode Wake the Dreamer (heroic only, human only; handoff section 3.7),
 * the stub WP-S0 pre-wired (handoff section 3.2): the package's factory registration (ShadeFight.h) and `.dbtest sunk
 * shadehm info|state`. D6H fills it (the spec's hard mode); the pure half is WakeTheDreamerLogic.h; the trigger is
 * go_essence_font_wake.cpp (the Essence Font's gossip).
 *
 * The stub registers no factory yet: an armed pull runs as the plain heroic and D6 logs `shade shadehm no-package`,
 * while the instance still lights the loot bit (DATA_SHADE_HM_PULL) and writes SLOT_HM_SHADE at the kill. D6H registers
 * its package here.
 */

#include "Chat.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "ShadeFight.h"
#include "WakeTheDreamerLogic.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk shadehm <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return SunkenTempleTest::ShowBossInfo(handler, WakeTheDreamer::kEntry, WakeTheDreamer::kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = SunkenTempleTest::GmInstance(handler);
        if (!instance)
            return false;
        SunkenTempleTest::PrintRunState(handler, instance);
        ShadeRework::ShadeFight* fight = ShadeRework::FindShadeFight(handler->GetPlayer()->GetMap());
        handler->PSendSysMessage("package registered {}; fight live {}; hard mode pull {}",
            ShadeRework::WakeTheDreamerRegistered() ? 1 : 0, fight ? 1 : 0, fight && fight->HardMode() ? 1 : 0);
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

void AddSC_shade_of_eranikus_hard_mode_rework()
{
    SunkenTempleTest::RegisterBoss(WakeTheDreamer::kKey, TestCommands());
}
