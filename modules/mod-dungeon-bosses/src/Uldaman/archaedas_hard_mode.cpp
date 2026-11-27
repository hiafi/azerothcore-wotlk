/*
 * mod-dungeon-bosses, Uldaman D9H: The Makers' Lights, Archaedas's heroic hard mode (SP 2525-2574, Build spec
 * 2602-2686 HM1 to HM4; handoff sections 3.5 D9H row and 3.7). WP-S0's placeholder: it registers no package yet, so
 * every heroic pull with the flag is plain heroic (the verdict kVerdictPlain) until D9H does, and `.dbtest uldaman
 * makers state` says so.
 *
 * TODO(WP-D9H): the package (ArchaedasFight.h: RegisterArchaedasHardMode from this AddSC_, never an edit of
 * boss_archaedas_rework.cpp): HM1 Infusion and HM3 hammers through D3's MakersLights helpers with Archaedas as the
 * owner (lines 7 to 9), HM2 colored marchers with the own-color stop, HM4 the Wall of Stone (wall stalker 301256),
 * everything undone in OnEnd. Pure half: ArchaedasHardModeLogic.h (namespace UldamanMakers); host test
 * tests/uldaman_hard_mode_test.cpp; spells only inside UldamanRework::kSpellsHardMode.
 */
#include "ArchaedasFight.h"
#include "ArchaedasHardModeLogic.h"
#include "Chat.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"

using namespace Acore::ChatCommands;

namespace
{
    bool HandleState(ChatHandler* handler)
    {
        if (!UldamanTest::RequireUldaman(handler))
            return false;
        handler->PSendSysMessage("makers: S0 stub, no package registered (every heroic pull is plain heroic)");
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_archaedas_hard_mode()
{
    UldamanTest::RegisterBoss("makers", TestCommands());
}
