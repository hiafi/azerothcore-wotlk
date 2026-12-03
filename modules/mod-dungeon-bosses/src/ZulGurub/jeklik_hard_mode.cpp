/*
 * mod-dungeon-bosses, Zul'Gurub D1H: High Priestess Jeklik's hard mode, The low flight.
 * STUB by WP-S0: WP-D1H owns this file from now on (`.dbtest zg jeklikhm info` only).
 *
 * TODO(WP-D1H): HANDOFF section 3.7.1 and rule 32; SPEC lines 546-783 ("Hard mode"). The effects fight on WP-D1's
 * AI through JeklikFight.h (the hooks header WP-D1 writes).
 * What S0 already does: the trigger (the offering at the altar of the loa (go_zg_altar, ZulGurubKit.h): heroic
 *   only, held through wipes, ended by the priest's death or a clean); the pull latch (DATA_PULL_ARMED_BASE +
 *   slot); the kill slot (`.dbtest zg jeklikhm`; ZulGurubRework.h HardModeKillSlot) DONE inside the boss's DONE
 *   when the pull was armed; the loot bit at the pull (the raid frame: RaidBossSpec::hardModeLoot); `.dbtest zg
 *   hardmode jeklik on|off`.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "InstanceScript.h"
#include "JeklikHardModeLogic.h"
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
        uint32 const boss = ZgJeklikHardMode::kBossSlot;
        handler->PSendSysMessage("{}: boss {}, pull latch {}, kill slot {} {}; aspects in force {}",
            kBossNames[ZgJeklikHardMode::kKillSlot], DungeonTest::StateName(ZulGurubKit::SlotState(instance, boss)),
            instance->GetData(PullArmedData(boss)), ZgJeklikHardMode::kKillSlot,
            DungeonTest::StateName(ZulGurubKit::SlotState(instance, ZgJeklikHardMode::kKillSlot)),
            ZulGurubKit::AspectCount(instance));
        return true;
    }

    ChatCommandTable const& JeklikHardModeTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_zg_jeklik_hard_mode()
{
    ZgTest::RegisterBoss(ZgJeklikHardMode::kKey, JeklikHardModeTestCommands());
}
