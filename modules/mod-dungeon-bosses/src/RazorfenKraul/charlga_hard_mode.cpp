/*
 * mod-dungeon-bosses, Razorfen Kraul D8H: Our New Allies (The Plagued Well), Charlga Razorflank's hard mode (heroic,
 * armed by the Vial of Tainted Blood; handoff section 3.7, s7 #7 A, #13 A). WP-S0's stub (section 3.2 item 7): it
 * registers no AI and no package yet, only `.dbtest kraul allies info`. D8H fills: the package
 * (RazorfenKraulCharlga::RegisterCharlgaHardMode from AddSC_charlga_hard_mode, CharlgaFight.h's hooks), the vial's
 * SpellScript (arms through DATA_HARD_MODE_ARM after RazorfenKraulRework::VialArmAllowed: heroic, out of combat, slot 9
 * not DONE, a human user; it sets the flag first, rule 98), the Risen Death's Head 301894, the Plagued Abomination
 * 301895 and the Plague patch stalker 301897, the fall and rise (LethalGuard, Health::kRisenCrone), its texts. Pure
 * rules: CharlgaHardModeLogic.h. Bound by nothing in the DB (apps/dbc-tools source/npcs/razorfen_kraul/
 * charlga_hard_mode.py is a stub). Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "CharlgaFight.h"
#include "CharlgaHardModeLogic.h"
#include "Chat.h"
#include "InstanceScript.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        InstanceScript* instance = RazorfenKraulTest::GmInstance(handler);
        if (!instance)
            return false;
        handler->PSendSysMessage("Our New Allies: package registered {}; flag {} (arm allowed {}), this pull {}, "
            "slot 9 {}", RazorfenKraulCharlga::CharlgaHardModeRegistered() ? 1 : 0, instance->GetData(DATA_HARD_MODE),
            instance->GetData(DATA_HARD_MODE_ARM), instance->GetData(DATA_HARD_MODE_PULL),
            DungeonTest::StateName(instance->GetBossState(BOSS_OUR_NEW_ALLIES)));
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_charlga_hard_mode()
{
    RazorfenKraulTest::RegisterBoss("allies", TestCommands());
}
