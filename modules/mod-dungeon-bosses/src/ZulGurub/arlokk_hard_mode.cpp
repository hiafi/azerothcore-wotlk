/*
 * mod-dungeon-bosses, Zul'Gurub D5H: High Priestess Arlokk's hard mode, Bethekk.
 * STUB by WP-S0: WP-D5H owns this file from now on (`.dbtest zg arlokkhm info` only).
 *
 * TODO(WP-D5H): HANDOFF section 3.7.5 and rule 32; SPEC lines 1532-1777 ("Hard mode"). The effects fight on WP-D5's
 * AI through ArlokkFight.h (the hooks header WP-D5 writes).
 * What S0 already does: the trigger (the offering at the altar of the loa (go_zg_altar, ZulGurubKit.h): heroic
 *   only, held through wipes, ended by the priest's death or a clean); the pull latch (DATA_PULL_ARMED_BASE +
 *   slot); the kill slot (`.dbtest zg arlokkhm`; ZulGurubRework.h HardModeKillSlot) DONE inside the boss's DONE
 *   when the pull was armed; the loot bit at the pull (the raid frame: RaidBossSpec::hardModeLoot); `.dbtest zg
 *   hardmode arlokk on|off`.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "InstanceScript.h"
#include "ArlokkHardModeLogic.h"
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
        uint32 const boss = ZgArlokkHardMode::kBossSlot;
        handler->PSendSysMessage("{}: boss {}, pull latch {}, kill slot {} {}; aspects in force {}",
            kBossNames[ZgArlokkHardMode::kKillSlot], DungeonTest::StateName(ZulGurubKit::SlotState(instance, boss)),
            instance->GetData(PullArmedData(boss)), ZgArlokkHardMode::kKillSlot,
            DungeonTest::StateName(ZulGurubKit::SlotState(instance, ZgArlokkHardMode::kKillSlot)),
            ZulGurubKit::AspectCount(instance));
        return true;
    }

    ChatCommandTable const& ArlokkHardModeTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_zg_arlokk_hard_mode()
{
    ZgTest::RegisterBoss(ZgArlokkHardMode::kKey, ArlokkHardModeTestCommands());
}
