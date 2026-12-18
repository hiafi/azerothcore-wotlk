/*
 * mod-dungeon-bosses, Maraudon D9H: the hard mode Mother of the Centaur (heroic only, human only; handoff section 3.7),
 * the stub WP-S0 pre-wired (handoff section 3.2): the package's factory registration (TheradrasFight.h) and
 * `.dbtest mara mother info|state`. D9H fills it (the fight Khans, the War Standard, Zaetar Freed and the rest of the
 * spec's hard mode); the pure half is MotherOfTheCentaurLogic.h, the trigger is npc_zaetar_bound_spirit.cpp.
 *
 * The stub registers no factory yet: an armed pull runs as her plain heroic and D9 logs `theradras mother no-package`,
 * while the instance still lights the loot bit (DATA_HARD_MODE_PULL) and takes the amulet at the kill. D9H registers
 * its package here.
 */

#include "Chat.h"
#include "InstanceScript.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "Map.h"
#include "MotherOfTheCentaurLogic.h"
#include "Player.h"
#include "TheradrasFight.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara mother <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, NPC_THERADRAS, SLOT_THERADRAS);
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = MaraudonTest::GmInstance(handler);
        if (!instance)
            return false;
        MaraudonTest::PrintRunState(handler, instance);
        TheradrasRework::TheradrasFight* fight = TheradrasRework::FindTheradrasFight(handler->GetPlayer()->GetMap());
        handler->PSendSysMessage("package registered {}; fight live {}; hard mode pull {}",
            TheradrasRework::MotherOfTheCentaurRegistered() ? 1 : 0, fight ? 1 : 0, fight && fight->HardMode() ? 1 : 0);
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

void AddSC_theradras_hard_mode_rework()
{
    MaraudonTest::RegisterBoss(MotherOfTheCentaur::kKey, TestCommands());
}
