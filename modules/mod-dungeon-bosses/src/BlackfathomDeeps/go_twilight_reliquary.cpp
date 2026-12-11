/*
 * mod-dungeon-bosses, Blackfathom Deeps D8H: the Twilight Reliquary 301580 (go_twilight_reliquary; handoff section 3.7,
 * rulings 50-57), the stub WP-S0 pre-wired. It arms The Void after Kelris dies and disarms it on a second use before
 * Aku'mai's pull. D8H owns this file (its visuals, texts and the confirm).
 *
 * The rules are the instance's (BlackfathomDeepsRework.h ReliquaryOpen, VoidArmAllowed): the instance keeps the GO
 * unselectable while the Reliquary is closed and refuses a write it does not allow. This script refuses bots (rule 34
 * as substituted: bots never use the Reliquary) and a user in combat, then writes the flag (rule 98: the instance flag
 * first). A click never reaches the engine's goober use.
 */

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "Chat.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "InstanceScript.h"
#include "Player.h"
#include "StringFormat.h"
#include "TheVoidLogic.h"

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;

struct go_twilight_reliquary : public GameObjectAI
{
    explicit go_twilight_reliquary(GameObject* go) : GameObjectAI(go) { }

    bool GossipHello(Player* player, bool reportUse) override
    {
        if (!player || reportUse)       // a report-use follows some clicks
            return true;
        InstanceScript* instance = BfdInstance(me);
        if (!instance)
            return true;
        if (IsBotPlayer(player) || player->IsInCombat())
        {
            DungeonKit::LogMechanic(kLogDungeon, TheVoid::kReliquaryKey, "refused", Acore::StringFormat("{} bot={} "
                "combat={}", player->GetName(), IsBotPlayer(player) ? 1 : 0, player->IsInCombat() ? 1 : 0));
            return true;
        }
        uint32 const wanted = instance->GetData(DATA_VOID_ARMED) ? 0 : 1;
        instance->SetData(DATA_VOID_ARMED, wanted);
        DungeonKit::LogMechanic(kLogDungeon, TheVoid::kReliquaryKey, "use", Acore::StringFormat("{} wanted={} flag={}",
            player->GetName(), wanted, instance->GetData(DATA_VOID_ARMED)));
        return true;
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest bfd reliquary <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        InstanceScript* instance = BlackfathomDeepsTest::GmInstance(handler);
        if (!instance)
            return false;
        handler->PSendSysMessage(
            "Twilight Reliquary {} at ({:.1f}, {:.1f}, {:.1f}): open {}, The Void flag {}, used {}",
            uint32(GO_TWILIGHT_RELIQUARY), kTwilightReliquary.x, kTwilightReliquary.y, kTwilightReliquary.z,
            instance->GetData(DATA_RELIQUARY_OPEN), instance->GetData(DATA_VOID_ARMED),
            instance->GetData(DATA_RELIQUARY_USED));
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

void AddSC_go_twilight_reliquary_rework()
{
    RegisterDungeonReworkGameObjectAI(go_twilight_reliquary, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(TheVoid::kReliquaryKey, TestCommands());
}
