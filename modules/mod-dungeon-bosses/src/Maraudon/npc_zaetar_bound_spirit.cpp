/*
 * mod-dungeon-bosses, Maraudon D9H: Zaetar's Bound Spirit 302107 (npc_zaetar_bound_spirit; handoff section 3.7, rule
 * 127, section 7 #15 A), the stub WP-S0 pre-wired. It arms Mother of the Centaur at kBoundSpiritSpot before Theradras's
 * pull. D9H owns this file (its texts, the npc_text rows, the confirm) and the creature template (its DT file
 * theradras_hard_mode.py).
 *
 * The rules are the instance's (MaraudonRework.h HardModeOpen, HardModeArmCheck): the instance refuses an arming it
 * does not allow and records the shower. This script refuses bots (rule 34: bots never arm the hard mode), shows the
 * arm line only while the hard mode is open and the player carries an Amulet of Union, then sends the player to the
 * instance (rule 98: the instance flag first). With no line to show the engine's menu (the template's) stays.
 */

#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GossipDef.h"
#include "InstanceScript.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "MotherOfTheCentaurLogic.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "StringFormat.h"

using namespace Acore::ChatCommands;
using namespace MaraudonRework;

namespace
{
    uint32 constexpr kActionArm = 1;
    // D9H's text replaces the stub's line (and its npc_text row the default message).
    char constexpr kArmLine[] = "Show Zaetar's spirit the Amulet of Union.";
}

struct npc_zaetar_bound_spirit : public ScriptedAI
{
    explicit npc_zaetar_bound_spirit(Creature* creature) : ScriptedAI(creature) { }

    void UpdateAI(uint32 /*diff*/) override { }     // never fights

    void sGossipHello(Player* player) override
    {
        InstanceScript* instance = MaraInstance(me);
        if (!player || !instance || IsBotPlayer(player))
            return;     // the engine's menu stays
        if (!instance->GetData(DATA_HARD_MODE_OPEN) || !player->HasItemCount(ITEM_AMULET_OF_UNION, 1, false))
            return;
        player->PlayerTalkClass->ClearMenus();
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, kArmLine, GOSSIP_SENDER_MAIN, kActionArm);
        SendGossipMenuFor(player, DEFAULT_GOSSIP_MESSAGE, me->GetGUID());
    }

    void sGossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        if (!player || player->PlayerTalkClass->GetGossipOptionAction(gossipListId) != kActionArm)
            return;
        CloseGossipMenuFor(player);
        InstanceScript* instance = MaraInstance(me);
        if (!instance)
            return;
        if (IsBotPlayer(player))
        {
            DungeonKit::LogMechanic(kLogDungeon, MotherOfTheCentaur::kBoundSpiritKey, "refused", Acore::StringFormat(
                "{} bot=1", player->GetName()));
            return;
        }
        instance->SetGuidData(DATA_HARD_MODE_ARM, player->GetGUID());
        DungeonKit::LogMechanic(kLogDungeon, MotherOfTheCentaur::kBoundSpiritKey, "talk", Acore::StringFormat(
            "{} flag={}", player->GetName(), instance->GetData(DATA_HARD_MODE_ARMED)));
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara bound <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        InstanceScript* instance = MaraudonTest::GmInstance(handler);
        if (!instance)
            return false;
        handler->PSendSysMessage(
            "Zaetar's Bound Spirit {} at ({:.1f}, {:.1f}, {:.1f}): open {}, Mother of the Centaur flag {}",
            uint32(NPC_ZAETAR_BOUND_SPIRIT), kBoundSpiritSpot.x, kBoundSpiritSpot.y, kBoundSpiritSpot.z,
            instance->GetData(DATA_HARD_MODE_OPEN), instance->GetData(DATA_HARD_MODE_ARMED));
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

void AddSC_npc_zaetar_bound_spirit_rework()
{
    RegisterDungeonReworkCreatureAI(npc_zaetar_bound_spirit, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(MotherOfTheCentaur::kBoundSpiritKey, TestCommands());
}
