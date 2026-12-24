/*
 * mod-dungeon-bosses, Molten Core: the `.dbtest mc` command shell (MoltenCoreTestCommand.h has the list) and WP-S0's
 * own subcommands (HANDOFF section 3.2 item 8). The raid frame's knobs are DungeonKitRaid.h's RaidTest; the instance's
 * data ids are MoltenCoreRework.h's.
 */

#include "MoltenCoreTestCommand.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKitRaid.h"
#include "InstanceSaveMgr.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreShared.h"
#include "Player.h"
#include "StringFormat.h"
#include "Timer.h"
#include <cctype>
#include <optional>
#include <string>
#include <utility>

using namespace Acore::ChatCommands;
using namespace MoltenCoreRework;

namespace
{
    char constexpr kLog[] = "module.dungeonbosses";
    McTest::TrashPull trashPull = nullptr;

    std::string Lower(std::string_view text)
    {
        std::string s(text);
        for (char& c : s)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    std::string Names(uint32 mask)
    {
        std::string names;
        for (uint32 b = 0; b < kBrandCount; ++b)
            if (mask & BrandBit(b))
                names += Acore::StringFormat("{}{}", names.empty() ? "" : ", ", BrandName(b));
        return names.empty() ? "none" : names;
    }

    std::string BrandLine(char const* what, uint32 mask)
    {
        return Acore::StringFormat("{} {:#x} ({})", what, mask, Names(mask));
    }

    // The nearest living player who is no game master (a stock AI's pull target).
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

    bool Pull(ChatHandler* handler, uint32 slot)
    {
        Creature* boss = McTest::SlotCreature(handler, slot);
        if (!boss || !boss->IsAlive())
        {
            handler->SendErrorMessage("{} is not alive on this map ({}).", kBossNames[slot], slot >= SLOT_MAJORDOMO ?
                "he is summoned" : "his grid is not loaded, or he is dead");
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
                handler->SendErrorMessage("{} found no living player who is no game master.", kBossNames[slot]);
                return false;
            }
            handler->PSendSysMessage("{} pulled (raid frame): held {}, read {}, scale {}%, hard mode {}.",
                kBossNames[slot], ai->Held(), ai->Read(), ai->HealthScalePct(), ai->HardMode() ? "yes" : "no");
            return true;
        }
        Player* target = NearestPlayer(boss);
        if (!target || !boss->IsAIEnabled || !boss->AI())
        {
            handler->SendErrorMessage("{} (stock AI) found no living player who is no game master.", kBossNames[slot]);
            return false;
        }
        boss->AI()->AttackStart(target);
        LOG_WARN(kLog, "mc {} pull by .dbtest (stock AI) on {}", kBossKeys[slot], target->GetName());
        handler->PSendSysMessage("{} (stock AI, not bound yet) attacks {}.", kBossNames[slot], target->GetName());
        return true;
    }

    // Answers a knob's arm result.
    bool Report(ChatHandler* handler, char const* knob, uint32 value, DungeonKit::Raid::ArmResult result)
    {
        handler->PSendSysMessage("test {} {}: {}", knob, value, DungeonKit::Raid::ArmResultName(result));
        return result == DungeonKit::Raid::ArmResult::Armed || result == DungeonKit::Raid::ArmResult::Cleared;
    }

    bool HoldBrands(ChatHandler* handler, InstanceScript* instance, uint32 mask)
    {
        if (!handler->GetPlayer()->GetMap()->IsHeroic())
        {
            handler->SendErrorMessage("Normal never holds a brand: enter on heroic.");
            return false;
        }
        instance->SetData(DATA_GM_BRANDS, mask);
        handler->SendSysMessage(BrandLine("held until the next boss fight ends:", HeldBrands(instance)));
        return true;
    }

    bool HandleHealth(ChatHandler* handler, uint32 pct)
    {
        return McTest::GmInstance(handler)
            && Report(handler, "health", pct, DungeonKit::RaidTest::ArmHealth(handler->GetPlayer()->GetMap(), pct));
    }

    bool HandleCount(ChatHandler* handler, uint32 count)
    {
        return McTest::GmInstance(handler)
            && Report(handler, "count", count, DungeonKit::RaidTest::ArmCount(handler->GetPlayer()->GetMap(), count));
    }

    bool HandleTrash(ChatHandler* handler, uint32 pull, Tail options)
    {
        if (!McTest::GmInstance(handler))
            return false;
        if (!trashPull)
        {
            handler->SendErrorMessage("The trash frame has not registered its pull handler.");
            return false;
        }
        RunOptions const run = ParseRunOptions(options);
        return McTest::ApplyRunOptions(handler, run) && trashPull(handler, pull);
    }

    bool HandleBrands(ChatHandler* handler, Optional<std::string> value)
    {
        InstanceScript* instance = McTest::GmInstance(handler);
        if (!instance)
            return false;
        if (value)
        {
            if (Lower(*value) == "clear")
                instance->SetData(DATA_GM_BRANDS, kGmBrandsClear);
            else
            {
                std::optional<uint32> const mask = ReadNumber(*value);
                if (!mask || *mask > kBrandMaskAll)
                {
                    handler->SendErrorMessage("Usage: .dbtest mc brands [<0-127>|clear]");
                    return false;
                }
                return HoldBrands(handler, instance, *mask);
            }
        }
        McTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleRune(ChatHandler* handler, std::string name, std::string verb)
    {
        InstanceScript* instance = McTest::GmInstance(handler);
        if (!instance)
            return false;
        uint32 const brand = BrandOfKey(Lower(name));
        verb = Lower(verb);
        if (brand == BRAND_NONE || (verb != "douse" && verb != "burn"))
        {
            handler->SendErrorMessage("Usage: .dbtest mc rune <kress|mohn|blaz|mazj|zeth|koro|theri> <douse|burn>");
            return false;
        }
        uint32 const slot = SlotOfBrand(brand);
        if (verb == "douse")
        {
            instance->SetData(DATA_DOUSE_RUNE, slot);
            handler->PSendSysMessage("Rune of {}: {}", BrandName(brand), DouseText(instance->GetData(DATA_LAST_DOUSE)));
        }
        else
        {
            instance->SetData(DATA_GM_RUNE, (slot << 8) | 1);
            // The instance lights it only for a dead boss on heroic; it is then held (unless a mask is forced).
            bool const lit = handler->GetPlayer()->GetMap()->IsHeroic() && SlotState(instance, slot) == DONE;
            if (!lit)
                handler->SendErrorMessage("Only a dead boss's rune can be lit, and only on heroic.");
        }
        McTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleSlot(ChatHandler* handler, uint32 slot, uint32 state)
    {
        InstanceScript* instance = McTest::GmInstance(handler);
        if (!instance)
            return false;
        if (slot >= kBossCount || state >= TO_BE_DECIDED)
        {
            handler->SendErrorMessage("Usage: .dbtest mc slot <0..{}> <0..4>", kBossCount - 1);
            return false;
        }
        instance->SetData(DATA_GM_SLOT, (slot << 8) | state);
        handler->PSendSysMessage("{}: {}", kBossNames[slot], DungeonTest::StateName(instance->GetBossState(slot)));
        return true;
    }

    bool HandleEmbers(ChatHandler* handler, std::string key)
    {
        InstanceScript* instance = McTest::GmInstance(handler);
        if (!instance)
            return false;
        uint32 const slot = SlotOfKey(Lower(key));
        if (slot >= kBossCount || SlotState(instance, slot) == DONE)
        {
            handler->SendErrorMessage(slot >= kBossCount ? "Usage: .dbtest mc embers <boss>" :
                "Refused: he is DONE, and embers are owed before that.");
            return false;
        }
        LOG_WARN(kLog, "mc {} embers by .dbtest (GM {})", kBossKeys[slot], handler->GetPlayer()->GetName());
        handler->PSendSysMessage("{}: {} ember(s) for every player on the map", kBossNames[slot],
            GrantEmbers(instance, slot));
        return true;
    }

    bool HandleChest(ChatHandler* handler, std::string value)
    {
        if (!McTest::GmInstance(handler))
            return false;
        std::optional<uint32> const mask = ReadNumber(value);
        Creature* at = handler->getSelectedCreature();
        if (!mask || *mask > kBrandMaskAll || !at)
        {
            handler->SendErrorMessage("Usage: select a creature, then .dbtest mc chest <0-127>");
            return false;
        }
        LOG_WARN(kLog, "mc brand chest by .dbtest (GM {}): latch {:#x}", handler->GetPlayer()->GetName(), *mask);
        DungeonKit::RaidLoot const loot = DungeonKit::LootChest(at, GO_BRAND_CHEST, BrandChestDraws(*mask),
            kBrandChestLifeSec);
        handler->PSendSysMessage("{}: {} item(s) asked, {} added, {} chest(s)", BrandLine("latch", *mask), loot.asked,
            loot.added, loot.chests);
        return loot.chests > 0;
    }

    bool HandleGo(ChatHandler* handler, std::string name)
    {
        if (!McTest::RequireMoltenCore(handler))
            return false;
        name = Lower(name);
        auto const travel = [handler](char const* place, Point3 const& at)
        {
            handler->GetPlayer()->NearTeleportTo(at.x, at.y, at.z + 1.f, at.o);
            handler->PSendSysMessage("{}: ({:.1f}, {:.1f}, {:.1f})", place, at.x, at.y, at.z);
            return true;
        };
        if (name == "pool")
            return travel("pool", kRagnarosCheckpoint);
        std::string names = "pool";
        for (Place const& place : kPlaces)
        {
            if (name == place.name)
                return travel(place.name, place.at);
            names += Acore::StringFormat("|{}", place.name);
        }
        handler->SendErrorMessage("Usage: .dbtest mc go <{}>", names);
        return false;
    }

    bool HandleLockout(ChatHandler* handler)
    {
        if (!McTest::GmInstance(handler))
            return false;
        Map* map = handler->GetPlayer()->GetMap();
        Difficulty const difficulty = map->GetDifficulty();
        InstanceSave* save = sInstanceSaveMgr->GetInstanceSave(map->GetInstanceId());
        time_t const reset = save ? save->GetResetTime() : 0;
        handler->PSendSysMessage("instance {} map {} difficulty {} ({}); save {}; reset {}", map->GetInstanceId(),
            map->GetId(), uint32(difficulty), map->IsHeroic() ? "heroic" : "normal", save ? "yes" : "none",
            reset ? Acore::Time::TimeToTimestampStr(Seconds(reset)) : std::string("-"));
        for (MapReference const& ref : map->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p)
                continue;
            InstancePlayerBind const* bind = sInstanceSaveMgr->PlayerGetBoundInstance(p->GetGUID(), map->GetId(),
                difficulty);
            handler->PSendSysMessage("  {}{}: {}", p->GetName(), p->IsGameMaster() ? " (GM)" : "",
                !bind || !bind->save ? std::string("not bound") : Acore::StringFormat("bound to {}{}",
                    bind->save->GetInstanceId(), bind->perm ? ", perm" : ", not perm"));
        }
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

namespace McTest
{
    InstanceScript* GmInstance(ChatHandler* handler)
    {
        if (!RequireMoltenCore(handler))
            return nullptr;
        InstanceScript* instance = McInstance(handler->GetPlayer());
        if (!instance)
            handler->SendErrorMessage("No Molten Core rework instance script on this map.");
        return instance;
    }

    Creature* SlotCreature(ChatHandler* handler, uint32 slot)
    {
        InstanceScript* instance = GmInstance(handler);
        return instance && slot < kBossCount ? instance->GetCreature(slot) : nullptr;
    }

    void PrintRunState(ChatHandler* handler, InstanceScript const* instance)
    {
        handler->SendSysMessage(BrandLine("held", HeldBrands(instance)));
        handler->SendSysMessage(BrandLine("doused", instance->GetData(DATA_DOUSED_MASK)));
        std::string order;
        for (uint32 const b : KillOrderOf(instance->GetData(DATA_BRAND_ORDER)))
            order += Acore::StringFormat("{}{}", order.empty() ? "" : ", ", BrandName(b));
        uint32 const last = instance->GetData(DATA_BRAND_LAST);
        handler->PSendSysMessage("kill order: {}; last brand fired: {}; next: {}", order.empty() ? "none" : order,
            last ? BrandName(last - 1) : "none", BrandName(NextBrandFor(instance, HeldBrands(instance))));
        handler->PSendSysMessage("{}; hard mode pull {}, kill {}; geddon walked {}",
            BrandLine("latched", LatchedBrands(instance)), instance->GetData(DATA_HARD_MODE_PULL),
            instance->GetData(DATA_HARD_MODE_KILL), instance->GetData(DATA_GEDDON_WALKED));
        if (Map const* map = handler->GetPlayer() ? handler->GetPlayer()->GetMap() : nullptr)
            for (std::string const& line : DungeonKit::RaidTest::Describe(map))
                handler->SendSysMessage(line);
    }

    bool ApplyRunOptions(ChatHandler* handler, RunOptions const& options)
    {
        InstanceScript* instance = GmInstance(handler);
        if (!instance)
            return false;
        if (!options.error.empty())
        {
            handler->SendErrorMessage("'{}' does not read: [heroic] [brands=<0-127>] [pull] [health <1-100>]",
                options.error);
            return false;
        }
        Map* map = handler->GetPlayer()->GetMap();
        if (options.heroic && !map->IsHeroic())
        {
            handler->SendErrorMessage("This raid is normal; its difficulty is set before you enter.");
            return false;
        }
        if (options.brands && !HoldBrands(handler, instance, *options.brands))
            return false;
        return !options.health
            || Report(handler, "health", *options.health, DungeonKit::RaidTest::ArmHealth(map, *options.health));
    }

    bool RunBoss(ChatHandler* handler, uint32 slot, Tail options)
    {
        if (slot >= kBossCount)
            return false;
        if (options.empty())
            return ShowBossInfo(handler, kBossEntries[slot], slot);
        RunOptions const run = ParseRunOptions(options);
        return ApplyRunOptions(handler, run) && (!run.pull || Pull(handler, slot));
    }

    bool ArmHardMode(ChatHandler* handler)
    {
        InstanceScript* instance = GmInstance(handler);
        if (!instance)
            return false;
        if (SlotState(instance, SLOT_RAGNAROS) == IN_PROGRESS)
        {
            handler->SendErrorMessage("Ragnaros is fighting: the brands were latched at his pull.");
            return false;
        }
        return HoldBrands(handler, instance, kBrandMaskAll);
    }

    void RegisterTrashPull(TrashPull handler)
    {
        trashPull = handler;
    }
}

void AddSC_dungeon_bosses_mc_commandscript()
{
    DungeonTest::DungeonShell shell;
    shell.command = kTestCommand;
    shell.mapId = kMapMoltenCore;
    shell.dungeonName = "Molten Core";
    shell.bossNames.assign(kBossNames.begin(), kBossNames.end());
    shell.printState = [](ChatHandler* handler, InstanceScript const* instance)
    {
        McTest::PrintRunState(handler, instance);
    };
    DungeonTest::RegisterDungeon(std::move(shell));
    McTest::RegisterBoss(kTrashKey, Single<HandleTrash>());
    McTest::RegisterBoss("brands", Single<HandleBrands>());
    McTest::RegisterBoss("rune", Single<HandleRune>());
    McTest::RegisterBoss("slot", Single<HandleSlot>());
    McTest::RegisterBoss("embers", Single<HandleEmbers>());
    McTest::RegisterBoss("chest", Single<HandleChest>());
    McTest::RegisterBoss("health", Single<HandleHealth>());
    McTest::RegisterBoss("count", Single<HandleCount>());
    McTest::RegisterBoss("go", Single<HandleGo>());
    McTest::RegisterBoss("lockout", Single<HandleLockout>());
}
