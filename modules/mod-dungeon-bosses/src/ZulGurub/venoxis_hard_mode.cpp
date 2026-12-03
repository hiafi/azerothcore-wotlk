/*
 * mod-dungeon-bosses, Zul'Gurub D2H: High Priest Venoxis's hard mode, Serenity.
 * STUB by WP-S0: WP-D2H owns this file from now on (`.dbtest zg venoxishm info` only).
 *
 * TODO(WP-D2H): HANDOFF section 3.7.2 and rule 32; SPEC lines 784-1026 ("Hard mode"). The effects fight on WP-D2's
 * AI through VenoxisFight.h (the hooks header WP-D2 writes).
 * What S0 already does: the trigger (the offering at the altar of the loa (go_zg_altar, ZulGurubKit.h): heroic
 *   only, held through wipes, ended by the priest's death or a clean); the pull latch (DATA_PULL_ARMED_BASE +
 *   slot); the kill slot (`.dbtest zg venoxishm`; ZulGurubRework.h HardModeKillSlot) DONE inside the boss's DONE
 *   when the pull was armed; the loot bit at the pull (the raid frame: RaidBossSpec::hardModeLoot); `.dbtest zg
 *   hardmode venoxis on|off`.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "InstanceScript.h"
#include "VenoxisHardModeLogic.h"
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
        uint32 const boss = ZgVenoxisHardMode::kBossSlot;
        handler->PSendSysMessage("{}: boss {}, pull latch {}, kill slot {} {}; aspects in force {}",
            kBossNames[ZgVenoxisHardMode::kKillSlot], DungeonTest::StateName(ZulGurubKit::SlotState(instance, boss)),
            instance->GetData(PullArmedData(boss)), ZgVenoxisHardMode::kKillSlot,
            DungeonTest::StateName(ZulGurubKit::SlotState(instance, ZgVenoxisHardMode::kKillSlot)),
            ZulGurubKit::AspectCount(instance));
        return true;
    }

    ChatCommandTable const& VenoxisHardModeTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_zg_venoxis_hard_mode()
{
    ZgTest::RegisterBoss(ZgVenoxisHardMode::kKey, VenoxisHardModeTestCommands());
}
