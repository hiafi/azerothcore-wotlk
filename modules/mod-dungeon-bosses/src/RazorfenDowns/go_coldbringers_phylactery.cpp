/*
 * mod-dungeon-bosses, Razorfen Downs D6H: the Coldbringer's Phylactery 301590 (go_coldbringers_phylactery; handoff
 * section 3.7, rule 120, section 7 #27 A and #36 A). It arms The Long Cold at the climb's second landing (kLanding2)
 * before Amnennar's pull and disarms it on a second use before the pull. The pure rules are TheLongColdLogic.h
 * (Refusal, the texts, ActionFor / WantedFor, NearLanding, GlowWanted); the arming rules are the instance's
 * (RazorfenDownsRework.h PhylacteryOpen, LongColdArmAllowed): the instance keeps the GO unselectable while the
 * Phylactery is closed and refuses a write it does not allow.
 *
 * A use: bots are refused silently (rule 34 as substituted: no menu, no line); the dead, a player in combat and a
 * closed Phylactery get a notice; arming is refused while a hostile lives within 12 yd of either landing (section 7
 * #27 A: the climb lands the group there). Otherwise a confirm box (the BFD Twilight Reliquary shape), then the
 * flag (rule 98: the instance flag first), Amnennar's yell on arming (his group 10) and one line to the map. A 2 s poll
 * keeps the armed glow (a stalker 301995 at the Phylactery) on the flag. A click never reaches the engine's goober use.
 *
 * `.dbtest rfd phylactery info|landings`. Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "Chat.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedGossip.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "TheLongColdLogic.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;

namespace
{
    Creature* AmnennarOf(InstanceScript* instance)
    {
        return instance ? instance->GetCreature(kGuidBossBase + SLOT_AMNENNAR) : nullptr;
    }

    bool GlowWantedNow(InstanceScript* instance)
    {
        return instance && TheLongCold::GlowWanted(instance->instance->IsHeroic(),
            instance->GetData(DATA_LONG_COLD_ARMED), instance->GetBossState(SLOT_AMNENNAR));
    }

    // Section 7 #27 A: the living hostile spawns within 12 yd of either landing (the stock trash the group clears on
    // its way up), judged against `player`.
    uint32 HostilesAtLandings(Map* map, Player const* player, std::string* names = nullptr)
    {
        uint32 n = 0;
        for (auto const& [spawnId, unit] : map->GetCreatureBySpawnIdStore())
        {
            if (!unit || !unit->IsInWorld() || !unit->IsAlive() || unit->IsControlledByPlayer()
                || unit->GetCreatureType() == CREATURE_TYPE_CRITTER)
                continue;
            if (!unit->IsHostileTo(player) || !player->IsValidAttackTarget(unit))
                continue;
            TheLongCold::Point3 const p{ unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ() };
            if (!TheLongCold::NearLanding(p))
                continue;
            ++n;
            if (names && n <= 6)
                *names += Acore::StringFormat("{}{} ({}, {:.0f} {:.0f} {:.0f})", names->empty() ? "" : "; ",
                    unit->GetName(), unit->GetEntry(), p.x, p.y, p.z);
        }
        return n;
    }

    void TellMap(Map* map, char const* line)
    {
        map->DoForAllPlayers([line](Player* player)
        {
            ChatHandler(player->GetSession()).SendSysMessage(line);
        });
    }
}

struct go_coldbringers_phylactery : public GameObjectAI
{
    explicit go_coldbringers_phylactery(GameObject* go) : GameObjectAI(go) { }

    void Reset() override
    {
        _pollMs = 0;
    }

    void UpdateAI(uint32 diff) override
    {
        _pollMs += diff;
        if (_pollMs < TheLongCold::Tune::kPhylacteryPollMs)
            return;
        _pollMs = 0;
        if (InstanceScript* instance = RfdInstance(me))
            SyncGlow(GlowWantedNow(instance), "poll");
    }

    // Bots first (no menu, no line), then the dead, combat, a closed Phylactery and (arming only) the landings.
    bool Refused(Player* player, InstanceScript* instance, bool arming, char const* when)
    {
        bool const bot = IsBotPlayer(player);
        uint32 const hostiles = !bot && arming ? HostilesAtLandings(me->GetMap(), player) : 0;
        TheLongCold::Refusal const r = TheLongCold::RefusalFor(bot, player->IsAlive(), player->IsInCombat(),
            instance->GetData(DATA_PHYLACTERY_OPEN) != 0, arming, hostiles);
        if (r == TheLongCold::Refusal::None)
            return false;
        if (!bot)
            ChatHandler(player->GetSession()).SendNotification("{}", TheLongCold::RefusalNotice(r));
        DungeonKit::LogMechanic(kLogDungeon, TheLongCold::kPhylacteryKey, "refused", Acore::StringFormat(
            "{} at={} why={} hostiles={}", player->GetName(), when, uint32(r), hostiles));
        return true;
    }

    bool GossipHello(Player* player, bool reportUse) override
    {
        if (!player || reportUse)       // a report-use follows some clicks
            return true;
        InstanceScript* instance = RfdInstance(me);
        if (!instance)
            return true;
        bool const armed = instance->GetData(DATA_LONG_COLD_ARMED) != 0;
        if (Refused(player, instance, !armed, "hello"))
            return true;
        ClearGossipMenuFor(player);
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, armed ? TheLongCold::kOptionUndo : TheLongCold::kOptionArm,
            GOSSIP_SENDER_MAIN, TheLongCold::ActionFor(armed),
            armed ? TheLongCold::kConfirmUndo : TheLongCold::kConfirmArm, 0, false);
        SendGossipMenuFor(player, armed ? TheLongCold::kPhylacteryTextArmed : TheLongCold::kPhylacteryTextOpen,
            me->GetGUID());
        return true;
    }

    bool GossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        if (!player)
            return true;
        uint32 const action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
        ClearGossipMenuFor(player);     // the engine's own gossip select then finds nothing to do
        CloseGossipMenuFor(player);
        InstanceScript* instance = RfdInstance(me);
        if (!instance)
            return true;
        uint32 const before = instance->GetData(DATA_LONG_COLD_ARMED) ? 1 : 0;
        uint32 const wanted = TheLongCold::WantedFor(action);
        if (Refused(player, instance, wanted != 0, "select"))
            return true;
        if (wanted == before)           // a stale menu (another player used it first)
            return true;
        instance->SetData(DATA_LONG_COLD_ARMED, wanted);
        uint32 const after = instance->GetData(DATA_LONG_COLD_ARMED) ? 1 : 0;
        DungeonKit::LogMechanic(kLogDungeon, TheLongCold::kPhylacteryKey, "use", Acore::StringFormat(
            "{} wanted={} flag={}", player->GetName(), wanted, after));
        if (after == before)            // the instance refused it (logged there)
            return true;
        if (after)
            if (Creature* amnennar = AmnennarOf(instance); amnennar && amnennar->IsAlive() && !amnennar->IsInCombat())
                if (CreatureAI* ai = amnennar->AI())
                    ai->Talk(TheLongCold::YELL_ARMED);
        TellMap(me->GetMap(), after ? TheLongCold::kArmedLine : TheLongCold::kUndoneLine);
        SyncGlow(GlowWantedNow(instance), after ? "armed" : "undone");
        return true;
    }

private:
    // The armed glow follows the flag: a stalker at the Phylactery carrying the glow (the GO's own state stays READY:
    // an active goober may refuse the second click that undoes it).
    void SyncGlow(bool wanted, char const* why)
    {
        Creature* glow = _glow ? me->GetMap()->GetCreature(_glow) : nullptr;
        bool const has = glow && glow->IsAlive();
        if (wanted == has)
        {
            if (has && !glow->HasAura(TheLongCold::SPELL_PHYLACTERY_GLOW))
                glow->CastSpell(glow, TheLongCold::SPELL_PHYLACTERY_GLOW, true);
            return;
        }
        if (wanted)
        {
            TempSummon* stalker = me->SummonCreature(TheLongCold::NPC_PHYLACTERY_GLOW, me->GetPosition(),
                TEMPSUMMON_MANUAL_DESPAWN);
            if (!stalker)
                return;
            stalker->SetReactState(REACT_PASSIVE);
            stalker->CastSpell(stalker, TheLongCold::SPELL_PHYLACTERY_GLOW, true);
            _glow = stalker->GetGUID();
        }
        else
        {
            glow->DespawnOrUnsummon();
            _glow.Clear();
        }
        DungeonKit::LogMechanic(kLogDungeon, TheLongCold::kPhylacteryKey, "glow", Acore::StringFormat("{} why={}",
            wanted ? "on" : "off", why));
    }

    uint32 _pollMs = 0;
    ObjectGuid _glow;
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
            "Coldbringer's Phylactery {} at ({:.1f}, {:.1f}, {:.1f}): open {}, The Long Cold flag {}, used {}, "
            "glow wanted {}",
            uint32(GO_COLDBRINGERS_PHYLACTERY), kLanding2.x, kLanding2.y, kLanding2.z,
            instance->GetData(DATA_PHYLACTERY_OPEN), instance->GetData(DATA_LONG_COLD_ARMED),
            instance->GetData(DATA_PHYLACTERY_USED), GlowWantedNow(instance) ? 1 : 0);
        return true;
    }

    // `landings`: the hostiles that refuse arming now (section 7 #27 A), judged against the GM.
    bool HandleLandings(ChatHandler* handler)
    {
        InstanceScript* instance = RazorfenDownsTest::GmInstance(handler);
        if (!instance)
            return false;
        Player* gm = handler->GetPlayer();
        std::string names;
        uint32 const n = HostilesAtLandings(gm->GetMap(), gm, &names);
        handler->PSendSysMessage("phylactery landings: {} hostile(s) within {:.0f} yd of landing 1 ({:.1f}, {:.1f}) "
            "or 2 ({:.1f}, {:.1f}){}{}", n, TheLongCold::Tune::kLandingClearYd, kLanding1.x, kLanding1.y, kLanding2.x,
            kLanding2.y, n ? ": " : "", names);
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,     SEC_GAMEMASTER, Console::No },
            { "landings", HandleLandings, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_go_coldbringers_phylactery_rework()
{
    RegisterDungeonReworkGameObjectAI(go_coldbringers_phylactery, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(TheLongCold::kPhylacteryKey, TestCommands());
}
