/*
 * mod-dungeon-bosses, Razorfen Downs D6H: the Coldbringer's Phylactery 301590 (go_coldbringers_phylactery; handoff
 * section 3.7, rule 120, section 7 #27 A and #36 A), the stub WP-S0 pre-wired. It arms The Long Cold at the climb's
 * second landing (kLanding2) before Amnennar's pull and disarms it on a second use before the pull. D6H owns this file
 * (its visuals, texts, the confirm and the refusal while a hostile lives within 12 yd of either landing, section 7
 * #27 A).
 *
 * The rules are the instance's (RazorfenDownsRework.h PhylacteryOpen, LongColdArmAllowed): the instance keeps the GO
 * unselectable while the Phylactery is closed and refuses a write it does not allow. This script refuses bots (rule 34:
 * bots never use the Phylactery) and a user in combat, then writes the flag (rule 98: the instance flag first). A click
 * never reaches the engine's goober use.
 */

#include "Chat.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "InstanceScript.h"
#include "Player.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "StringFormat.h"
#include "TheLongColdLogic.h"

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;

struct go_coldbringers_phylactery : public GameObjectAI
{
    explicit go_coldbringers_phylactery(GameObject* go) : GameObjectAI(go) { }

    bool GossipHello(Player* player, bool reportUse) override
    {
        if (!player || reportUse)       // a report-use follows some clicks
            return true;
        InstanceScript* instance = RfdInstance(me);
        if (!instance)
            return true;
        if (IsBotPlayer(player) || player->IsInCombat())
        {
            DungeonKit::LogMechanic(kLogDungeon, TheLongCold::kPhylacteryKey, "refused", Acore::StringFormat(
                "{} bot={} combat={}", player->GetName(), IsBotPlayer(player) ? 1 : 0, player->IsInCombat() ? 1 : 0));
            return true;
        }
        uint32 const wanted = instance->GetData(DATA_LONG_COLD_ARMED) ? 0 : 1;
        instance->SetData(DATA_LONG_COLD_ARMED, wanted);
        DungeonKit::LogMechanic(kLogDungeon, TheLongCold::kPhylacteryKey, "use", Acore::StringFormat(
            "{} wanted={} flag={}", player->GetName(), wanted, instance->GetData(DATA_LONG_COLD_ARMED)));
        return true;
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest rfd phylactery <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        InstanceScript* instance = RazorfenDownsTest::GmInstance(handler);
        if (!instance)
            return false;
        handler->PSendSysMessage(
            "Coldbringer's Phylactery {} at ({:.1f}, {:.1f}, {:.1f}): open {}, The Long Cold flag {}, used {}",
            uint32(GO_COLDBRINGERS_PHYLACTERY), kLanding2.x, kLanding2.y, kLanding2.z,
            instance->GetData(DATA_PHYLACTERY_OPEN), instance->GetData(DATA_LONG_COLD_ARMED),
            instance->GetData(DATA_PHYLACTERY_USED));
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

void AddSC_go_coldbringers_phylactery_rework()
{
    RegisterDungeonReworkGameObjectAI(go_coldbringers_phylactery, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(TheLongCold::kPhylacteryKey, TestCommands());
}
