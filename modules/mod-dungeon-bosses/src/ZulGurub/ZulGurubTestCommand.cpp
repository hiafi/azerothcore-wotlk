/*
 * mod-dungeon-bosses, Zul'Gurub: the `.dbtest zg` command shell (ZulGurubTestCommand.h) and WP-S0's own subcommands
 * (HANDOFF section 3.2.5; the list and their arguments are in the header). The raid frame's knobs are KT-R's
 * (DungeonKitRaid.h RaidTest); the instance's data ids are ZulGurubRework.h's.
 */

#include "ZulGurubTestCommand.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKitRaid.h"
#include "InstanceSaveMgr.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "StringFormat.h"
#include "Timer.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include <array>
#include <cctype>
#include <optional>
#include <string>
#include <utility>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;

namespace ZgTest
{
    InstanceScript* GmInstance(ChatHandler* handler)
    {
        if (!RequireZulGurub(handler))
            return nullptr;
        InstanceScript* instance = ZulGurubKit::ZgInstance(handler->GetPlayer());
        if (!instance)
            handler->SendErrorMessage("No Zul'Gurub rework instance script on this map.");
        return instance;
    }

    Creature* SlotCreature(ChatHandler* handler, uint32 slot)
    {
        InstanceScript* instance = GmInstance(handler);
        if (!instance)
            return nullptr;
        ObjectGuid const guid = instance->GetGuidData(slot);
        return guid ? handler->GetPlayer()->GetMap()->GetCreature(guid) : nullptr;
    }

    void PrintRunState(ChatHandler* handler, InstanceScript const* instance)
    {
        std::string offerings;
        for (Priest const& p : kPriests)
            offerings += Acore::StringFormat(" {}={}", p.loaName, instance->GetData(OfferingData(p.slot)));
        handler->PSendSysMessage("offerings:{}", offerings);
        std::string latches;
        for (uint32 slot = 0; slot <= DATA_HAKKAR; ++slot)
            latches += Acore::StringFormat(" {}={}", kBossKeys[slot], instance->GetData(PullArmedData(slot)));
        handler->PSendSysMessage("pull latches:{}", latches);
        handler->PSendSysMessage("aspects in force {:#x} ({}), earned {:#x}; hakkar ladder {}",
            instance->GetData(DATA_ASPECT_MASK), instance->GetData(DATA_ASPECTS),
            instance->GetData(DATA_ASPECTS_EARNED), instance->GetData(DATA_HAKKAR_LADDER));
        handler->PSendSysMessage("summons: edge {} (entry), gahz'ranka {}, last answer {}; wave 2 bound {}",
            instance->GetData(DATA_EDGE_SUMMONED), instance->GetData(DATA_GAHZ_SUMMONED),
            instance->GetData(DATA_SUMMON), instance->GetData(DATA_WAVE_2_BOUND));
        if (Map const* map = handler->GetPlayer() ? handler->GetPlayer()->GetMap() : nullptr)
            for (std::string const& line : DungeonKit::RaidTest::Describe(map))
                handler->SendSysMessage(line);
    }

    bool ArmHardMode(ChatHandler* handler, uint32 slot, bool on)
    {
        InstanceScript* instance = GmInstance(handler);
        if (!instance)
            return false;
        if (!HasHardMode(slot))
        {
            handler->SendErrorMessage("{} has no hard mode.", slot < kBossCount ? kBossNames[slot] : "?");
            return false;
        }
        instance->SetData(DATA_GM_HARD_MODE, (slot << 8) | (on ? 1u : 0u));
        uint32 const refusal = instance->GetData(DATA_GM_LAST_REFUSAL);
        if (refusal != ALTAR_ACCEPTED && refusal != ALTAR_ALREADY)
            handler->SendErrorMessage("Refused: {}", AltarRefusalText(AltarVerdict(refusal)));
        PrintRunState(handler, instance);
        return refusal == ALTAR_ACCEPTED || refusal == ALTAR_ALREADY;
    }
}

namespace
{
    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    char const* SummonVerdictName(uint32 v)
    {
        switch (v)
        {
            case SUMMON_DONE_NOW: return "summoned";
            case SUMMON_NONE: return "no answer";
            case SUMMON_UNKNOWN: return "unknown encounter";
            case SUMMON_SLOT_DONE: return "refused: the encounter is DONE in this instance";
            case SUMMON_SLOT_FIGHTING: return "refused: the encounter is in progress";
            case SUMMON_STANDS: return "refused: its body already stands (it waits at its home)";
            case SUMMON_FAILED: return "failed (see the server log)";
            default: return "?";
        }
    }

    bool HandleHealth(ChatHandler* handler, uint32 pct)
    {
        if (!ZgTest::GmInstance(handler))
            return false;
        Map const* map = handler->GetPlayer()->GetMap();
        DungeonKit::Raid::ArmResult const r = DungeonKit::RaidTest::ArmHealth(map, pct);
        handler->PSendSysMessage("test health {}%: {}", pct, DungeonKit::Raid::ArmResultName(r));
        return r == DungeonKit::Raid::ArmResult::Armed || r == DungeonKit::Raid::ArmResult::Cleared;
    }

    bool HandleCount(ChatHandler* handler, uint32 count)
    {
        if (!ZgTest::GmInstance(handler))
            return false;
        Map const* map = handler->GetPlayer()->GetMap();
        DungeonKit::Raid::ArmResult const r = DungeonKit::RaidTest::ArmCount(map, count);
        handler->PSendSysMessage("test count {}: {}", count, DungeonKit::Raid::ArmResultName(r));
        return r == DungeonKit::Raid::ArmResult::Armed || r == DungeonKit::Raid::ArmResult::Cleared;
    }

    // The nearest living non-GM player on the GM's map (a stock AI's pull target).
    Player* NearestPlayer(Creature* boss)
    {
        Player* best = nullptr;
        for (MapReference const& ref : boss->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsAlive() || p->IsGameMaster())
                continue;
            if (!best || boss->GetExactDist(p) < boss->GetExactDist(best))
                best = p;
        }
        return best;
    }

    bool HandlePull(ChatHandler* handler, std::string key)
    {
        uint32 const slot = SlotOfKey(Lower(key));
        if (!IsEncounterSlot(slot))
        {
            handler->SendErrorMessage("Usage: .dbtest zg pull <jeklik|venoxis|marli|arlokk|thekal|hakkar|mandokir|"
                "jindo|gahzranka|edge>");
            return false;
        }
        Creature* boss = ZgTest::SlotCreature(handler, slot);
        if (!boss || !boss->IsAlive())
        {
            handler->SendErrorMessage("{} is not alive on this map ({}).", kBossNames[slot], slot == DATA_ARLOKK ?
                "ring the gong" : slot == DATA_GAHZRANKA || slot == DATA_EDGE_OF_MADNESS ? "`.dbtest zg summon` first"
                : "its grid is not loaded, or it is dead");
            return false;
        }
        if (boss->IsInCombat())
        {
            handler->SendErrorMessage("{} is already fighting.", kBossNames[slot]);
            return false;
        }
        if (DungeonKit::RaidBossAI* ai = DungeonKit::RaidAIOf(boss))
        {
            ai->PullNow();
            if (!ai->InFight())
            {
                handler->SendErrorMessage("{} found no living non-GM player on the map (`.gm off`, or bring a bot).",
                    kBossNames[slot]);
                return false;
            }
            handler->PSendSysMessage("{} pulled (raid frame): held {}, read {}, scale {}%.", kBossNames[slot],
                ai->Held(), ai->Read(), ai->HealthScalePct());
            return true;
        }
        Player* target = NearestPlayer(boss);
        if (!target || !boss->IsAIEnabled || !boss->AI())
        {
            handler->SendErrorMessage("{} (stock AI) found no living non-GM player on the map.", kBossNames[slot]);
            return false;
        }
        boss->AI()->AttackStart(target);
        LOG_WARN("module.dungeonbosses", "zg {} pull by .dbtest (stock AI) on {}", kBossKeys[slot], target->GetName());
        handler->PSendSysMessage("{} (stock AI: wave {} unbound) attacks {}.", kBossNames[slot], kSlotWave[slot],
            target->GetName());
        return true;
    }

    bool HandleSummon(ChatHandler* handler, std::string what)
    {
        InstanceScript* instance = ZgTest::GmInstance(handler);
        if (!instance)
            return false;
        what = Lower(what);
        uint32 const which = what == "edge" ? kSummonEdge : (what == "gahz" || what == "gahzranka") ?
            kSummonGahzranka : 0;
        if (!which)
        {
            handler->SendErrorMessage("Usage: .dbtest zg summon <edge|gahz>");
            return false;
        }
        LOG_WARN("module.dungeonbosses", "zg summon {} by .dbtest (GM {}): equals the item summon (Df-36)", what,
            handler->GetPlayer()->GetName());
        SummonVerdict const v = ZulGurubKit::SummonEncounter(instance, which | kSummonByGm);
        handler->PSendSysMessage("summon {}: {}", what, SummonVerdictName(v));
        return v == SUMMON_DONE_NOW;
    }

    bool HandleHardMode(ChatHandler* handler, std::string key, std::string onOff)
    {
        key = Lower(key);
        onOff = Lower(onOff);
        uint32 const slot = SlotOfKey(key);
        if (!HasHardMode(slot) || (onOff != "on" && onOff != "off"))
        {
            handler->SendErrorMessage("Usage: .dbtest zg hardmode <jeklik|venoxis|marli|arlokk|thekal|hakkar> "
                "<on|off>");
            return false;
        }
        return ZgTest::ArmHardMode(handler, slot, onOff == "on");
    }

    bool HandleAspects(ChatHandler* handler, std::string value)
    {
        InstanceScript* instance = ZgTest::GmInstance(handler);
        if (!instance)
            return false;
        value = Lower(value);
        uint32 n = kAspectsClear;
        if (value != "clear")
        {
            if (value.size() != 1 || value[0] < '0' || value[0] > '5')
            {
                handler->SendErrorMessage("Usage: .dbtest zg aspects <0-5|clear>");
                return false;
            }
            n = uint32(value[0] - '0');
        }
        instance->SetData(DATA_GM_ASPECTS, n);
        if (instance->GetData(DATA_GM_LAST_REFUSAL) != ALTAR_ACCEPTED)
            handler->SendErrorMessage("Refused: Hakkar is fighting.");
        ZgTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleLockout(ChatHandler* handler)
    {
        if (!ZgTest::GmInstance(handler))
            return false;
        Player* gm = handler->GetPlayer();
        Map* map = gm->GetMap();
        Difficulty const difficulty = map->GetDifficulty();
        InstanceSave* save = sInstanceSaveMgr->GetInstanceSave(map->GetInstanceId());
        time_t const reset = save ? save->GetResetTime() : 0;
        handler->PSendSysMessage("instance {} map {} difficulty {} ({}); save {}; reset {}", map->GetInstanceId(),
            map->GetId(), uint32(difficulty), map->IsHeroic() ? "heroic" : "normal", save ? "yes" : "none",
            reset ? Acore::Time::TimeToTimestampStr(Seconds(reset)) : std::string("-"));
        uint32 players = 0;
        for (MapReference const& ref : map->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p)
                continue;
            ++players;
            InstancePlayerBind const* bind = sInstanceSaveMgr->PlayerGetBoundInstance(p->GetGUID(), map->GetId(),
                difficulty);
            handler->PSendSysMessage("  {}{}: {}", p->GetName(), p->IsGameMaster() ? " (GM)" : "",
                !bind || !bind->save ? std::string("not bound") : Acore::StringFormat("bound to {}{}{}",
                    bind->save->GetInstanceId(), bind->perm ? ", perm" : ", not perm",
                    bind->extended ? ", extended" : ""));
        }
        handler->PSendSysMessage("{} player(s) on the map", players);
        return true;
    }

    bool HandleWave(ChatHandler* handler)
    {
        if (!ZgTest::GmInstance(handler))
            return false;
        handler->PSendSysMessage("kWave2Bound {} (DT BIND_WAVE_2 must agree)", kWave2Bound ? "true" : "false");
        std::array<uint32, kEncounterCount> const entries{ { NPC_JEKLIK, NPC_VENOXIS, NPC_MARLI, NPC_ARLOKK,
            NPC_THEKAL, NPC_HAKKAR, NPC_MANDOKIR, NPC_JINDO, NPC_GAHZRANKA, kEdgeSummonEntry } };
        for (uint32 slot = 0; slot < kEncounterCount; ++slot)
        {
            CreatureTemplate const* t = sObjectMgr->GetCreatureTemplate(entries[slot]);
            handler->PSendSysMessage("  {} wave {} {}: {} ({})", kBossKeys[slot], kSlotWave[slot],
                SlotBound(slot) ? "bound" : "stock", t ? sObjectMgr->GetScriptName(t->ScriptID) : std::string("?"),
                entries[slot]);
        }
        return true;
    }

    bool HandleGo(ChatHandler* handler, std::string name)
    {
        if (!ZgTest::RequireZulGurub(handler))
            return false;
        name = Lower(name);
        for (Place const& place : kPlaces)
        {
            if (name != place.name)
                continue;
            handler->GetPlayer()->NearTeleportTo(place.at.x, place.at.y, place.at.z + 1.f, place.at.o);
            handler->PSendSysMessage("{}: ({:.1f}, {:.1f}, {:.1f})", place.name, place.at.x, place.at.y, place.at.z);
            return true;
        }
        std::string names;
        for (Place const& place : kPlaces)
            names += Acore::StringFormat("{}{}", names.empty() ? "" : "|", place.name);
        handler->SendErrorMessage("Usage: .dbtest zg go <{}>", names);
        return false;
    }

    bool HandleBoss(ChatHandler* handler, uint32 id, uint32 state)
    {
        InstanceScript* instance = ZgTest::GmInstance(handler);
        if (!instance)
            return false;
        if (id >= kBossCount || state >= TO_BE_DECIDED)
        {
            handler->SendErrorMessage("Usage: .dbtest zg boss <0..{}> <0..4>", kBossCount - 1);
            return false;
        }
        instance->SetData(DATA_GM_SLOT, (id << 8) | state);
        handler->PSendSysMessage("boss {} {}: {}", id, kBossNames[id],
            DungeonTest::StateName(instance->GetBossState(id)));
        return true;
    }

    template <auto Handler>
    ChatCommandTable const& Single()
    {
        static ChatCommandTable const commands =
        {
            { "", *Handler, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

// Called from the loader after the boss files (the order does not matter: the tables are built when the command map
// loads, after every script's AddSC_).
void AddSC_dungeon_bosses_zg_commandscript()
{
    DungeonTest::DungeonShell shell;
    shell.command = kTestCommand;
    shell.mapId = kMapZulGurub;
    shell.dungeonName = "Zul'Gurub";
    shell.bossNames.assign(kBossNames.begin(), kBossNames.end());
    shell.printState = [](ChatHandler* handler, InstanceScript const* instance)
    {
        ZgTest::PrintRunState(handler, instance);
    };
    DungeonTest::RegisterDungeon(std::move(shell));
    ZgTest::RegisterBoss("health", Single<HandleHealth>());
    ZgTest::RegisterBoss("count", Single<HandleCount>());
    ZgTest::RegisterBoss("pull", Single<HandlePull>());
    ZgTest::RegisterBoss("summon", Single<HandleSummon>());
    ZgTest::RegisterBoss("hardmode", Single<HandleHardMode>());
    ZgTest::RegisterBoss("aspects", Single<HandleAspects>());
    ZgTest::RegisterBoss("lockout", Single<HandleLockout>());
    ZgTest::RegisterBoss("wave", Single<HandleWave>());
    ZgTest::RegisterBoss("go", Single<HandleGo>());
    ZgTest::RegisterBoss("boss", Single<HandleBoss>());
}
