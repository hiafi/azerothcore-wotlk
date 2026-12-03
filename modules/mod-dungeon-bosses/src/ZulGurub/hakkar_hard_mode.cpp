/*
 * mod-dungeon-bosses, Zul'Gurub D10H: Hakkar's hard mode, Aspects.
 * STUB by WP-S0: WP-D10H owns this file from now on (`.dbtest zg hakkarhm info` only).
 *
 * TODO(WP-D10H): HANDOFF section 3.7.10 and rule 32; SPEC lines 2593-2852 ("Hard mode"). The effects fight on WP-D10's
 * AI through HakkarFight.h (the hooks header WP-D10 writes).
 * What S0 already does: the trigger (the aspects freed by the priests' hard mode kills (ZulGurubRework.h
 *   EarnedAspectMask, section 7 #4 A), a heroic pull with an aspect); the pull latch (DATA_PULL_ARMED_BASE + slot);
 *   the kill slot (`.dbtest zg hakkarhm`; ZulGurubRework.h HardModeKillSlot) DONE inside the boss's DONE when the
 *   pull was armed; no loot bit (section 7 #7 A: his hard mode items draw into the ladder chest, D10H); Godslayer
 *   through ZulGurubKit::GrantGodslayer (Df-21); `.dbtest zg hardmode hakkar on|off` and `.dbtest zg aspects`.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "InstanceScript.h"
#include "HakkarHardModeLogic.h"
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
        uint32 const boss = ZgHakkarHardMode::kBossSlot;
        handler->PSendSysMessage("{}: boss {}, pull latch {}, kill slot {} {}; aspects in force {}",
            kBossNames[ZgHakkarHardMode::kKillSlot], DungeonTest::StateName(ZulGurubKit::SlotState(instance, boss)),
            instance->GetData(PullArmedData(boss)), ZgHakkarHardMode::kKillSlot,
            DungeonTest::StateName(ZulGurubKit::SlotState(instance, ZgHakkarHardMode::kKillSlot)),
            ZulGurubKit::AspectCount(instance));
        return true;
    }

    ChatCommandTable const& HakkarHardModeTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_zg_hakkar_hard_mode()
{
    ZgTest::RegisterBoss(ZgHakkarHardMode::kKey, HakkarHardModeTestCommands());
}
