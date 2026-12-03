/*
 * mod-dungeon-bosses, Zul'Gurub D3H: High Priestess Mar'li's hard mode, Two bodies.
 * STUB by WP-S0: WP-D3H owns this file from now on (`.dbtest zg marlihm info` only).
 *
 * TODO(WP-D3H): HANDOFF section 3.7.3 and rule 32; SPEC lines 1027-1272 ("Hard mode"). The effects fight on WP-D3's
 * AI through MarliFight.h (the hooks header WP-D3 writes).
 * What S0 already does: the trigger (the offering at the altar of the loa (go_zg_altar, ZulGurubKit.h): heroic
 *   only, held through wipes, ended by the priest's death or a clean); the pull latch (DATA_PULL_ARMED_BASE +
 *   slot); the kill slot (`.dbtest zg marlihm`; ZulGurubRework.h HardModeKillSlot) DONE inside the boss's DONE when
 *   the pull was armed; the loot bit at the pull (the raid frame: RaidBossSpec::hardModeLoot); `.dbtest zg hardmode
 *   marli on|off`.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "InstanceScript.h"
#include "MarliHardModeLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        InstanceScript* instance = ZgTest::GmInstance(handler);
        if (!instance)
            return false;
        uint32 const boss = ZgMarliHardMode::kBossSlot;
        handler->PSendSysMessage("{}: boss {}, pull latch {}, kill slot {} {}; aspects in force {}",
            kBossNames[ZgMarliHardMode::kKillSlot], DungeonTest::StateName(ZulGurubKit::SlotState(instance, boss)),
            instance->GetData(PullArmedData(boss)), ZgMarliHardMode::kKillSlot,
            DungeonTest::StateName(ZulGurubKit::SlotState(instance, ZgMarliHardMode::kKillSlot)),
            ZulGurubKit::AspectCount(instance));
        return true;
    }

    ChatCommandTable const& MarliHardModeTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_zg_marli_hard_mode()
{
    ZgTest::RegisterBoss(ZgMarliHardMode::kKey, MarliHardModeTestCommands());
}
