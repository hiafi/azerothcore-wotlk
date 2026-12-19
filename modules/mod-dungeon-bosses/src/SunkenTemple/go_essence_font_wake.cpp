/*
 * mod-dungeon-bosses, Sunken Temple D6H: the Essence Font (GO 148512, spawn 14724), Wake the Dreamer's trigger (handoff
 * section 3.7, rule 145; the script name the S0 rev binds: gameobject_template.ScriptName go_essence_font_wake).
 *
 * The font is a type 2 quest object (the stock quest 3373 ends here). Its gossip keeps the quest list and adds one
 * option beside it ("Wake the dreamer." / "Let the dreamer sleep.", each behind a confirm box) for a living human out
 * of combat while the instance holds the option open (DATA_SHADE_HM_OPEN: heroic, the Shade neither fighting nor
 * DONE): the menu is built as the core builds it (PrepareGossipMenu with the quests) and sent as a gossip message
 * (SMSG_GOSSIP_MESSAGE carries the option and the quest list together), so the type 2 object needs no twin (GO 301629
 * stays unused: section 7 #3 A's fallback). Everyone else (bots, the dead, a fight, normal, the Shade DONE) gets the
 * font's stock use (GossipHello returns false: the core's quest dialog).
 *
 * A select sends SetGuidData(DATA_SHADE_HM_TOGGLE, player): the instance checks ShadeHardModeCheck again, toggles
 * the saved flag, keeps the arming player and logs the one line (`armed` / `cleared`). The font tells the map, and on
 * arming the Shade yells (creature_text group 10). Refusals log here (`refused`) with a notice to the player.
 */

#include "Chat.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "GossipDef.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "ScriptedGossip.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "WakeTheDreamerLogic.h"
#include <string>

using namespace SunkenTempleRework;

namespace
{
    void TellMap(Map* map, char const* line)
    {
        map->DoForAllPlayers([line](Player* player)
        {
            ChatHandler(player->GetSession()).SendSysMessage(line);
        });
    }

    void LogFont(char const* mechanic, std::string const& detail)
    {
        DungeonKit::LogMechanic(kLogDungeon, WakeTheDreamer::kKey, mechanic, detail);
    }
}

struct go_essence_font_wake : public GameObjectAI
{
    explicit go_essence_font_wake(GameObject* go) : GameObjectAI(go) { }

    bool GossipHello(Player* player, bool reportUse) override
    {
        if (!player || reportUse)
            return false;               // the core's own report-use (the quest criteria)
        InstanceScript* instance = SunkInstance(me);
        if (!instance)
            return false;
        if (!WakeTheDreamer::FontOffersOption(instance->GetData(DATA_SHADE_HM_OPEN) != 0, IsBotPlayer(player),
            player->IsAlive(), player->IsInCombat()))
            return false;               // the stock use: the quest dialog, never the option (rule 160: bots)
        bool const armed = instance->GetData(DATA_SHADE_HM_ARMED) != 0;
        player->PrepareGossipMenu(me, me->GetGOInfo()->questgiver.gossipID, true);
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, armed ? WakeTheDreamer::kOptionSleep : WakeTheDreamer::kOptionWake,
            GOSSIP_SENDER_MAIN, WakeTheDreamer::ActionFor(armed),
            armed ? WakeTheDreamer::kConfirmSleep : WakeTheDreamer::kConfirmWake, 0, false);
        // A gossip message, never the core's prepared send: with menu 0 and quests it sends the bare quest list.
        SendGossipMenuFor(player, player->GetGossipTextId(me), me->GetGUID());
        return true;
    }

    bool GossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        if (!player)
            return false;
        uint32 const action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
        uint32 const wanted = WakeTheDreamer::WantedFor(action);
        if (wanted > 1)
            return false;               // not the font's option
        ClearGossipMenuFor(player);     // the engine's own gossip select then finds nothing to do
        CloseGossipMenuFor(player);
        InstanceScript* instance = SunkInstance(me);
        if (!instance)
            return true;
        bool const bot = IsBotPlayer(player);
        uint32 const before = instance->GetData(DATA_SHADE_HM_ARMED) ? 1 : 0;
        ArmCheck const check = ShadeHardModeCheck(me->GetMap()->IsHeroic(), instance->GetBossState(SLOT_SHADE), bot,
            player->IsInCombat());
        if (check != ArmCheck::Ok || !player->IsAlive())
        {
            if (!bot)
                ChatHandler(player->GetSession()).SendNotification("{}", WakeTheDreamer::RefusalNotice(check));
            LogFont("refused", Acore::StringFormat("{} why={} alive={} flag={}", player->GetName(),
                ArmCheckName(check), player->IsAlive() ? 1 : 0, before));
            return true;
        }
        if (wanted == before)
            return true;                // a stale menu (another player used it first)
        instance->SetGuidData(DATA_SHADE_HM_TOGGLE, player->GetGUID());
        uint32 const after = instance->GetData(DATA_SHADE_HM_ARMED) ? 1 : 0;
        if (after == before)
            return true;                // the instance refused it (logged there)
        if (after)
            if (Creature* shade = instance->GetCreature(kGuidBossBase + SLOT_SHADE))
                if (shade->IsAlive() && !shade->IsInCombat() && shade->IsAIEnabled)
                    shade->AI()->Talk(WakeTheDreamer::YELL_HM_WAKE);
        TellMap(me->GetMap(), after ? WakeTheDreamer::kArmedLine : WakeTheDreamer::kClearedLine);
        return true;
    }
};

void AddSC_go_essence_font_wake_rework()
{
    RegisterDungeonReworkGameObjectAI(go_essence_font_wake, SunkenTempleRework::kInstanceScriptName);
}
