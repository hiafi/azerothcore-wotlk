/*
 * mod-dungeon-bosses, Blackfathom Deeps D8H: the Twilight Reliquary 301580 (go_twilight_reliquary; handoff section 3.7,
 * rulings 50-57; build spec docs/dungeons/blackfathom-deeps-rework.md "Hard mode: The Void"). It arms The Void after
 * Kelris dies and disarms it on a second use before Aku'mai's pull, each through a confirm box.
 *
 * The rules are the instance's (BlackfathomDeepsRework.h ReliquaryOpen, VoidArmAllowed): the instance keeps the GO
 * unselectable while the Reliquary is closed and refuses a write it does not allow. This script refuses bots first
 * (rule 34 as substituted: bots never use the Reliquary; no menu, no line), then the dead, a user in combat and a
 * closed Reliquary (a notice), then offers one option: "Finish the rite." (unarmed) or "Undo the rite." (armed), with a
 * confirm.
 * The select checks it all again, then writes the flag (rule 98: the instance flag first) and only then shows it:
 *   armed      the pour (a stalker at the Portal of Aku'Mai with the black fog, 15 s), the wreath on Aku'mai, one
 *              line to every player of the map
 *   undone     the wreath off, the line
 * The GO's poll (every 2 s while its grid runs) keeps the wreath on the flag: a reload, a wipe, a GM's `.dbtest bfd
 * hardmode`. A click never reaches the engine's goober use.
 *
 * `.dbtest bfd reliquary info|wreath|pour`. Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "ScriptedGossip.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "TheVoidLogic.h"

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;

namespace
{
    Creature* AkumaiOf(InstanceScript* instance)
    {
        return instance ? instance->GetCreature(kGuidBossBase + SLOT_AKUMAI) : nullptr;
    }

    bool WreathWantedNow(InstanceScript* instance)
    {
        return instance && TheVoid::WreathWanted(instance->instance->IsHeroic(), instance->GetData(DATA_VOID_ARMED),
            instance->GetBossState(SLOT_AKUMAI));
    }

    // The black fog pouring through the Portal of Aku'Mai (SV 94120), 15 s.
    void Pour(WorldObject* source)
    {
        Position const at(kPortalOfAkumai.x, kPortalOfAkumai.y, kPortalOfAkumai.z, kPortalOfAkumai.o);
        if (TempSummon* stalker = source->SummonCreature(TheVoid::NPC_VOID_STALKER, at, TEMPSUMMON_TIMED_DESPAWN,
            TheVoid::Tune::kPourLookMs))
        {
            stalker->SetReactState(REACT_PASSIVE);
            stalker->CastSpell(stalker, TheVoid::SPELL_RELIQUARY_POUR, true);
        }
    }

    void TellMap(Map* map, char const* line)
    {
        map->DoForAllPlayers([line](Player* player)
        {
            ChatHandler(player->GetSession()).SendSysMessage(line);
        });
    }
}

namespace TheVoidRework
{
    void SyncWreath(Creature* akumai, bool wanted, char const* why)
    {
        if (!akumai || !akumai->IsAlive())
            return;
        bool const has = akumai->HasAura(TheVoid::SPELL_WREATHED);
        if (wanted == has)
            return;
        if (wanted)
            akumai->CastSpell(akumai, TheVoid::SPELL_WREATHED, true);
        else
            akumai->RemoveAurasDueToSpell(TheVoid::SPELL_WREATHED);
        DungeonKit::LogMechanic(kLogDungeon, TheVoid::kReliquaryKey, "wreath", Acore::StringFormat("{} why={}",
            wanted ? "on" : "off", why));
    }
}

struct go_twilight_reliquary : public GameObjectAI
{
    explicit go_twilight_reliquary(GameObject* go) : GameObjectAI(go) { }

    void Reset() override
    {
        _pollMs = 0;
    }

    void UpdateAI(uint32 diff) override
    {
        _pollMs += diff;
        if (_pollMs < TheVoid::Tune::kReliquaryPollMs)
            return;
        _pollMs = 0;
        if (InstanceScript* instance = BfdInstance(me))
            Sync(instance, "poll");
    }

    // Bots first (no menu, no line: rule 34 as substituted), then the dead, combat and a closed Reliquary (a notice).
    bool Refused(Player* player, InstanceScript* instance, char const* when)
    {
        bool const bot = IsBotPlayer(player);
        TheVoid::Refusal const r = TheVoid::RefusalFor(bot, player->IsAlive(), player->IsInCombat(),
            instance->GetData(DATA_RELIQUARY_OPEN) != 0);
        if (r == TheVoid::Refusal::None)
            return false;
        if (!bot)
            ChatHandler(player->GetSession()).SendNotification("{}", TheVoid::RefusalNotice(r));
        DungeonKit::LogMechanic(kLogDungeon, TheVoid::kReliquaryKey, "refused", Acore::StringFormat("{} at={} why={}",
            player->GetName(), when, uint32(r)));
        return true;
    }

    bool GossipHello(Player* player, bool reportUse) override
    {
        if (!player || reportUse)       // a report-use follows some clicks
            return true;
        InstanceScript* instance = BfdInstance(me);
        if (!instance || Refused(player, instance, "hello"))
            return true;
        bool const armed = instance->GetData(DATA_VOID_ARMED) != 0;
        ClearGossipMenuFor(player);
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, armed ? TheVoid::kOptionUndo : TheVoid::kOptionArm,
            GOSSIP_SENDER_MAIN, TheVoid::ActionFor(armed), armed ? TheVoid::kConfirmUndo : TheVoid::kConfirmArm, 0,
            false);
        SendGossipMenuFor(player, armed ? TheVoid::kReliquaryTextArmed : TheVoid::kReliquaryTextOpen, me->GetGUID());
        return true;
    }

    bool GossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        if (!player)
            return true;
        uint32 const action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
        ClearGossipMenuFor(player);     // the engine's own gossip select then finds nothing to do
        CloseGossipMenuFor(player);
        InstanceScript* instance = BfdInstance(me);
        if (!instance || Refused(player, instance, "select"))
            return true;
        uint32 const before = instance->GetData(DATA_VOID_ARMED) ? 1 : 0;
        uint32 const wanted = TheVoid::WantedFor(action);
        if (wanted == before)           // a stale menu (another player used it first)
            return true;
        instance->SetData(DATA_VOID_ARMED, wanted);
        uint32 const after = instance->GetData(DATA_VOID_ARMED) ? 1 : 0;
        DungeonKit::LogMechanic(kLogDungeon, TheVoid::kReliquaryKey, "use", Acore::StringFormat("{} wanted={} flag={}",
            player->GetName(), wanted, after));
        if (after == before)            // the instance refused it (logged there)
            return true;
        if (after)
            Pour(me);
        TellMap(me->GetMap(), after ? TheVoid::kArmedLine : TheVoid::kUndoneLine);
        Sync(instance, after ? "armed" : "undone");
        return true;
    }

private:
    // The wreath follows the flag. The GO's own state stays READY: an active goober may refuse the second click
    // that undoes the rite.
    void Sync(InstanceScript* instance, char const* why)
    {
        TheVoidRework::SyncWreath(AkumaiOf(instance), WreathWantedNow(instance), why);
    }

    uint32 _pollMs = 0;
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
        Creature* akumai = AkumaiOf(instance);
        handler->PSendSysMessage(
            "Twilight Reliquary {} at ({:.1f}, {:.1f}, {:.1f}): open {}, The Void flag {}, used {}, wreath wanted {} "
            "on {}",
            uint32(GO_TWILIGHT_RELIQUARY), kTwilightReliquary.x, kTwilightReliquary.y, kTwilightReliquary.z,
            instance->GetData(DATA_RELIQUARY_OPEN), instance->GetData(DATA_VOID_ARMED),
            instance->GetData(DATA_RELIQUARY_USED), WreathWantedNow(instance) ? 1 : 0,
            akumai && akumai->HasAura(TheVoid::SPELL_WREATHED) ? 1 : 0);
        return true;
    }

    // `wreath`: the wreath on the flag now (the poll does it every 2 s).
    bool HandleWreath(ChatHandler* handler)
    {
        InstanceScript* instance = BlackfathomDeepsTest::GmInstance(handler);
        if (!instance)
            return false;
        Creature* akumai = AkumaiOf(instance);
        if (!akumai)
        {
            handler->SendErrorMessage("Aku'mai is not loaded (stand near the Portal of Aku'Mai).");
            return false;
        }
        TheVoidRework::SyncWreath(akumai, WreathWantedNow(instance), "gm");
        handler->PSendSysMessage("reliquary wreath: wanted {}, on {}", WreathWantedNow(instance) ? 1 : 0,
            akumai->HasAura(TheVoid::SPELL_WREATHED) ? 1 : 0);
        return true;
    }

    // `pour`: the pour's look alone (no flag change).
    bool HandlePour(ChatHandler* handler)
    {
        if (!BlackfathomDeepsTest::RequireBfd(handler))
            return false;
        Pour(handler->GetPlayer());
        handler->SendSysMessage("reliquary pour: the fog pours at the Portal of Aku'Mai for 15 s.");
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "wreath", HandleWreath, SEC_GAMEMASTER, Console::No },
            { "pour",   HandlePour,   SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_go_twilight_reliquary_rework()
{
    RegisterDungeonReworkGameObjectAI(go_twilight_reliquary, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(TheVoid::kReliquaryKey, TestCommands());
}
