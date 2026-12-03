/*
 * mod-dungeon-bosses, Zul'Gurub D4H: High Priest Thekal's hard mode, Tigers.
 * STUB by WP-S0: WP-D4H owns this file from now on (`.dbtest zg thekalhm info` only).
 *
 * TODO(WP-D4H): HANDOFF section 3.7.4 and rule 32; SPEC lines 1273-1531 ("Hard mode"). The effects fight on WP-D4's
 * AI through ThekalFight.h (the hooks header WP-D4 writes).
 * What S0 already does: the trigger (the offering at the altar of the loa (go_zg_altar, ZulGurubKit.h): heroic
 *   only, held through wipes, ended by the priest's death or a clean); the pull latch (DATA_PULL_ARMED_BASE +
 *   slot); the kill slot (`.dbtest zg thekalhm`; ZulGurubRework.h HardModeKillSlot) DONE inside the boss's DONE
 *   when the pull was armed; the loot bit at the pull (the raid frame: RaidBossSpec::hardModeLoot); `.dbtest zg
 *   hardmode thekal on|off`.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "InstanceScript.h"
#include "ThekalHardModeLogic.h"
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
        uint32 const boss = ZgThekalHardMode::kBossSlot;
        handler->PSendSysMessage("{}: boss {}, pull latch {}, kill slot {} {}; aspects in force {}",
            kBossNames[ZgThekalHardMode::kKillSlot], DungeonTest::StateName(ZulGurubKit::SlotState(instance, boss)),
            instance->GetData(PullArmedData(boss)), ZgThekalHardMode::kKillSlot,
            DungeonTest::StateName(ZulGurubKit::SlotState(instance, ZgThekalHardMode::kKillSlot)),
            ZulGurubKit::AspectCount(instance));
        return true;
    }

    ChatCommandTable const& ThekalHardModeTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_zg_thekal_hard_mode()
{
    ZgTest::RegisterBoss(ZgThekalHardMode::kKey, ThekalHardModeTestCommands());
}
