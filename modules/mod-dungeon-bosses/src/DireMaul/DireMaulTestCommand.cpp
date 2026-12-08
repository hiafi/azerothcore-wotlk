/*
 * mod-dungeon-bosses, Dire Maul: the `.dbtest diremaul` command shell (DireMaulTestCommand.h) and WP-S0's own
 * subcommands (handoff section 3.2):
 *
 *   .dbtest diremaul section <1|2|3>                   teleport to the Finder section's start; prints its Finder ids
 *                                                      and end boss
 *   .dbtest diremaul hardmode <east|west|north> [arm|clear]
 *                                                      a section's hard mode flag (heroic only to arm; never while its
 *                                                      end boss fights or is DONE); no verb prints the three
 *   .dbtest diremaul east pods [repick|place]          the five pods: their spots and state; `repick` picks five new
 *                                                      spots (and clears the use), `place` places them on any
 *                                                      difficulty (normal included, for a look)
 *   .dbtest diremaul west gate|limiter                 the West gate: the Prince, the force field, Immol'thar's flag,
 *                                                      the Limiter
 *   .dbtest diremaul north favors [mask|all|none]      the favor mask (no yield, no slot change; the buffs follow)
 *   .dbtest diremaul north yield <moldar|kreeg|fengus|slipkik|kromcrush>
 *                                                      the yield commit now, the unit part and the throne included
 *   .dbtest diremaul chests [place]                    every chest: earned, placed, looted; `place` places those due
 *   .dbtest diremaul go <place>                        teleport: east, west, north, a boss key, limiter, throne
 *   .dbtest diremaul where                             the section and the rooms of the GM's position
 *   .dbtest diremaul boss <slot> <state>               set a slot's state (0 NOT_STARTED, 1 IN_PROGRESS, 3 DONE ...),
 *                                                      past the DONE-stays-DONE rule
 */

#include "DireMaulTestCommand.h"
#include "Chat.h"
#include "Creature.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include <array>
#include <cctype>
#include <cmath>
#include <string>
#include <utility>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;

namespace
{
    // The keys the boss WPs register under, by slot (also the `go` names).
    std::array<char const*, kEncounterBossCount> constexpr kBossKeys{ { "zevrim", "hydrospawn", "lethtendris",
        "alzzin", "tendris", "illyanna", "kalendris", "prince", "immolthar", "moldar", "kreeg", "fengus", "slipkik",
        "kromcrush", "gordok" } };

    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    uint32 SectionOfName(std::string const& name)
    {
        for (uint32 s = SECTION_EAST; s <= SECTION_NORTH; ++s)
            if (name == kSectionNames[s])
                return s;
        return SECTION_NONE;
    }

    uint32 Slot(InstanceScript const* instance, uint32 slot)
    {
        return SettledSlotState(uint32(instance->GetBossState(slot)));
    }
}

namespace DireMaulTest
{
    InstanceScript* GmInstance(ChatHandler* handler)
    {
        if (!RequireDireMaul(handler))
            return nullptr;
        InstanceScript* instance = handler->GetPlayer()->GetInstanceScript();
        if (!instance)
            handler->SendErrorMessage("No instance script on this map.");
        return instance;
    }

    void PrintRunState(ChatHandler* handler, InstanceScript const* instance)
    {
        handler->PSendSysMessage("words: east {} west {} north {}; section {}; west gate {}",
            instance->GetData(DATA_EAST_WING), instance->GetData(DATA_WEST_WING), instance->GetData(DATA_NORTH_WING),
            instance->GetData(DATA_SECTION), instance->GetData(DATA_WEST_GATE));
        handler->PSendSysMessage("favors {} ({} of 5), yielded {}", instance->GetData(DATA_FAVOR_MASK),
            FavorCount(instance->GetData(DATA_FAVOR_MASK)), instance->GetData(DATA_YIELDED_MASK));
        handler->PSendSysMessage("hard mode flags east {} west {} north {}; pull armed {}/{}/{}; kills {}/{}/{}",
            instance->GetData(DATA_HARD_MODE_EAST), instance->GetData(DATA_HARD_MODE_WEST),
            instance->GetData(DATA_HARD_MODE_NORTH), instance->GetData(DATA_HARD_MODE_PULL_EAST),
            instance->GetData(DATA_HARD_MODE_PULL_WEST), instance->GetData(DATA_HARD_MODE_PULL_NORTH),
            DungeonTest::StateName(instance->GetBossState(BOSS_NIGHTMARE_GROVE)),
            DungeonTest::StateName(instance->GetBossState(BOSS_CHAIN_HIM)),
            DungeonTest::StateName(instance->GetBossState(BOSS_DA_COURT)));
        handler->PSendSysMessage("pods {} {} {} {} {} (spot index + 1), used {}", instance->GetData(DATA_POD_FIRST),
            instance->GetData(DATA_POD_FIRST + 1), instance->GetData(DATA_POD_FIRST + 2),
            instance->GetData(DATA_POD_FIRST + 3), instance->GetData(DATA_POD_FIRST + 4),
            instance->GetData(DATA_POD_USED));
    }
}

namespace
{
    bool HandleSection(ChatHandler* handler, uint32 number)
    {
        InstanceScript* instance = DireMaulTest::GmInstance(handler);
        if (!instance)
            return false;
        FinderSection const* section = SectionByNumber(number);
        if (!section)
        {
            handler->SendErrorMessage("Usage: .dbtest diremaul section <1|2|3>");
            return false;
        }
        handler->GetPlayer()->NearTeleportTo(section->start.x, section->start.y, section->start.z, section->start.o);
        handler->PSendSysMessage("Section {} {} (Finder {} / heroic {}): start ({:.1f}, {:.1f}, {:.1f}); ends on {} "
            "({}); run section now {}", section->number, section->name, section->lfgNormal, section->lfgHeroic,
            section->start.x, section->start.y, section->start.z, kBossNames[section->endSlot],
            DungeonTest::StateName(instance->GetBossState(section->endSlot)), instance->GetData(DATA_SECTION));
        return true;
    }

    bool HandleHardMode(ChatHandler* handler, Optional<std::string> which, Optional<std::string> what)
    {
        InstanceScript* instance = DireMaulTest::GmInstance(handler);
        if (!instance)
            return false;
        if (!which)
        {
            DireMaulTest::PrintRunState(handler, instance);
            return true;
        }
        uint32 const section = SectionOfName(Lower(*which));
        std::string const verb = what ? Lower(*what) : std::string();
        if (!section || (what && verb != "arm" && verb != "clear"))
        {
            handler->SendErrorMessage("Usage: .dbtest diremaul hardmode <east|west|north> [arm|clear]");
            return false;
        }
        if (what)
        {
            uint32 const value = verb == "arm" ? 1 : 0;
            instance->SetData(DATA_GM_HARD_MODE, section * 10 + value);
            if (instance->GetData(HardModeFlagData(section)) != value)
                handler->SendErrorMessage("Refused: heroic only to arm, never while the end boss fights or is DONE.");
        }
        handler->PSendSysMessage("{}: flag {}, end boss {} ({}), kill slot {}", kSectionNames[section],
            instance->GetData(HardModeFlagData(section)), kBossNames[EndSlotOf(section)],
            DungeonTest::StateName(instance->GetBossState(EndSlotOf(section))),
            DungeonTest::StateName(instance->GetBossState(KillSlotOf(section))));
        return true;
    }

    bool HandleFavors(ChatHandler* handler, Optional<std::string> what)
    {
        InstanceScript* instance = DireMaulTest::GmInstance(handler);
        if (!instance)
            return false;
        if (what)
        {
            std::string const w = Lower(*what);
            uint32 mask = 0;
            if (w == "all")
                mask = kFavorMaskAll;
            else if (w == "none")
                mask = 0;
            else if (!w.empty() && w.find_first_not_of("0123456789") == std::string::npos && w.size() < 4)
                mask = uint32(std::stoul(w)) & kFavorMaskAll;
            else
            {
                handler->SendErrorMessage("Usage: .dbtest diremaul north favors [mask 0..31|all|none]");
                return false;
            }
            instance->SetData(DATA_GM_FAVORS, mask);
        }
        uint32 const mask = instance->GetData(DATA_FAVOR_MASK);
        uint32 const yielded = instance->GetData(DATA_YIELDED_MASK);
        for (uint32 f = 0; f < kFavorCount; ++f)
            handler->PSendSysMessage("  {}: favor {}, yielded {}, slot {} ({})", kFavorNames[f],
                (mask & FavorBit(f)) ? 1 : 0, (yielded & FavorBit(f)) ? 1 : 0, SlotOfFavor(f),
                DungeonTest::StateName(instance->GetBossState(SlotOfFavor(f))));
        return true;
    }

    bool HandleYield(ChatHandler* handler, std::string who)
    {
        InstanceScript* instance = DireMaulTest::GmInstance(handler);
        if (!instance)
            return false;
        who = Lower(who);
        for (uint32 f = 0; f < kFavorCount; ++f)
        {
            if (who != kFavorNames[f])
                continue;
            uint32 const slot = SlotOfFavor(f);
            instance->SetData(DATA_GM_YIELD, slot);
            handler->PSendSysMessage("{}: slot {} ({}), favors {}, yielded {}", kFavorNames[f], slot,
                DungeonTest::StateName(instance->GetBossState(slot)), instance->GetData(DATA_FAVOR_MASK),
                instance->GetData(DATA_YIELDED_MASK));
            return true;
        }
        handler->SendErrorMessage("Usage: .dbtest diremaul north yield <moldar|kreeg|fengus|slipkik|kromcrush>");
        return false;
    }

    bool HandlePods(ChatHandler* handler, Optional<std::string> what)
    {
        InstanceScript* instance = DireMaulTest::GmInstance(handler);
        if (!instance)
            return false;
        if (what)
        {
            std::string const w = Lower(*what);
            if (w == "repick")
                instance->SetData(DATA_GM_PODS, 1);
            else if (w == "place")
                instance->SetData(DATA_GM_PODS, 2);
            else
            {
                handler->SendErrorMessage("Usage: .dbtest diremaul east pods [repick|place]");
                return false;
            }
        }
        Map* map = handler->GetPlayer()->GetMap();
        for (uint32 i = 0; i < kPodCount; ++i)
        {
            uint32 const v = instance->GetData(DATA_POD_FIRST + i);
            if (!v || v > kPodSpots.size())
            {
                handler->PSendSysMessage("  pod {}: no spot", i + 1);
                continue;
            }
            PodSpot const& s = kPodSpots[v - 1];
            ObjectGuid const guid = instance->GetGuidData(kGuidPodFirst + i);
            GameObject* go = guid ? map->GetGameObject(guid) : nullptr;
            handler->PSendSysMessage("  pod {}: stock row {} at ({:.1f}, {:.1f}, {:.1f}), {}", i + 1, s.guid, s.x, s.y,
                s.z, !go ? "not placed" : go->GetEntry() == GO_FEL_RIPE_POD_USED ? "used" : "ripe");
        }
        handler->PSendSysMessage("used {}, flag {}, Alzzin {}", instance->GetData(DATA_POD_USED),
            instance->GetData(DATA_HARD_MODE_EAST), DungeonTest::StateName(instance->GetBossState(BOSS_ALZZIN)));
        return true;
    }

    bool HandleGate(ChatHandler* handler)
    {
        InstanceScript* instance = DireMaulTest::GmInstance(handler);
        if (!instance)
            return false;
        Map* map = handler->GetPlayer()->GetMap();
        ObjectGuid const fieldGuid = instance->GetGuidData(kGuidForceField);
        GameObject* field = fieldGuid ? map->GetGameObject(fieldGuid) : nullptr;
        ObjectGuid const immoGuid = instance->GetGuidData(kGuidBossBase + BOSS_IMMOLTHAR);
        Creature* immolthar = immoGuid ? map->GetCreature(immoGuid) : nullptr;
        ObjectGuid const limiterGuid = instance->GetGuidData(kGuidLimiter);
        handler->PSendSysMessage("Prince {}, gate {}, west word {}, west flag {}",
            DungeonTest::StateName(instance->GetBossState(BOSS_PRINCE)), instance->GetData(DATA_WEST_GATE),
            instance->GetData(DATA_WEST_WING), instance->GetData(DATA_HARD_MODE_WEST));
        handler->PSendSysMessage("force field {}, Immol'thar {}, Limiter {}", !field ? "not loaded"
            : field->GetGoState() == GO_STATE_ACTIVE ? "open" : "shut", !immolthar ? "not loaded"
            : immolthar->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) ? "held (not attackable)" : "attackable",
            limiterGuid ? "placed" : "not placed");
        return true;
    }

    bool HandleChests(ChatHandler* handler, Optional<std::string> what)
    {
        InstanceScript* instance = DireMaulTest::GmInstance(handler);
        if (!instance)
            return false;
        if (what && Lower(*what) == "place")
            instance->SetData(DATA_GM_CHESTS, 1);
        else if (what)
        {
            handler->SendErrorMessage("Usage: .dbtest diremaul chests [place]");
            return false;
        }
        ChestInputs in;
        in.yieldedMask = instance->GetData(DATA_YIELDED_MASK);
        for (uint32 s = 0; s < kSectionCount; ++s)
            in.killSlots[s] = Slot(instance, KillSlotOf(s + 1));
        bool const heroic = instance->instance->IsHeroic();
        for (uint32 c = 0; c < kChestCount; ++c)
        {
            Point3 const spot = ChestReloadSpot(c);
            handler->PSendSysMessage("  {} ({}): earned {}, reload spot ({:.1f}, {:.1f}, {:.1f})", kChestNames[c],
                ChestEntry(c, heroic), ChestEarned(c, in) ? 1 : 0, spot.x, spot.y, spot.z);
        }
        return true;
    }

    bool HandleGo(ChatHandler* handler, std::string name)
    {
        if (!DireMaulTest::RequireDireMaul(handler))
            return false;
        name = Lower(name);
        Player* gm = handler->GetPlayer();
        auto teleport = [&](Point3 const& at, char const* label)
        {
            gm->NearTeleportTo(at.x, at.y, at.z, at.o);
            handler->PSendSysMessage("{}: ({:.1f}, {:.1f}, {:.1f})", label, at.x, at.y, at.z);
            return true;
        };
        if (uint32 const section = SectionOfName(name))
            return teleport(SectionByNumber(section)->start, kSectionNames[section]);
        if (name == "limiter")
            return teleport(kLimiterSpot, "limiter");
        if (name == "throne")
            return teleport(kTributeChestSpot, "throne");
        for (uint32 slot = 0; slot < kEncounterBossCount; ++slot)
        {
            if (name != kBossKeys[slot])
                continue;
            // 8 yd in front of his spawn, facing him.
            Point3 const& s = kBossSpawnPoints[slot];
            Point3 const at{ s.x + 8.f * std::cos(s.o), s.y + 8.f * std::sin(s.o), s.z + 1.f,
                s.o + float(M_PI) };
            return teleport(at, kBossKeys[slot]);
        }
        handler->SendErrorMessage("Usage: .dbtest diremaul go <east|west|north|limiter|throne|a boss key "
            "(zevrim ... gordok)>");
        return false;
    }

    bool HandleWhere(ChatHandler* handler)
    {
        if (!DireMaulTest::RequireDireMaul(handler))
            return false;
        Player* gm = handler->GetPlayer();
        float const x = gm->GetPositionX();
        float const y = gm->GetPositionY();
        float const z = gm->GetPositionZ();
        bool any = false;
        for (uint32 slot = 0; slot < kEncounterBossCount; ++slot)
            if (kRooms[slot].Contains(x, y, z))
            {
                handler->PSendSysMessage("inside: {}'s room (first cut)", kBossNames[slot]);
                any = true;
            }
        handler->PSendSysMessage("({:.1f}, {:.1f}, {:.1f}): section {}{}", x, y, z, kSectionNames[SectionAt(x, y)],
            any ? "" : ", in no boss room");
        return true;
    }

    bool HandleBoss(ChatHandler* handler, uint32 id, uint32 state)
    {
        InstanceScript* instance = DireMaulTest::GmInstance(handler);
        if (!instance)
            return false;
        // TO_BE_DECIDED (5) is the loading state: a slot set to it skips the next change's save and switch.
        if (id >= kBossCount || state >= TO_BE_DECIDED)
        {
            handler->SendErrorMessage("Usage: .dbtest diremaul boss <0..{}> <0..4>", kBossCount - 1);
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

    // Section 3.2 item 11: the wing keys.
    ChatCommandTable const& EastCommands()
    {
        static ChatCommandTable const commands =
        {
            { "pods", HandlePods, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }

    ChatCommandTable const& WestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "gate", HandleGate, SEC_GAMEMASTER, Console::No },
            { "limiter", HandleGate, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }

    ChatCommandTable const& NorthCommands()
    {
        static ChatCommandTable const commands =
        {
            { "favors", HandleFavors, SEC_GAMEMASTER, Console::No },
            { "yield", HandleYield, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

// Called from the loader after the boss files (the order does not matter: the tables are built when the command map
// loads, after every script's AddSC_).
void AddSC_dungeon_bosses_diremaul_commandscript()
{
    DungeonTest::DungeonShell shell;
    shell.command = kTestCommand;
    shell.mapId = kMapDireMaul;
    shell.dungeonName = "Dire Maul";
    shell.bossNames.assign(kBossNames.begin(), kBossNames.end());
    shell.printState = [](ChatHandler* handler, InstanceScript const* instance)
    {
        DireMaulTest::PrintRunState(handler, instance);
    };
    DungeonTest::RegisterDungeon(std::move(shell));
    DireMaulTest::RegisterBoss("section", Single<HandleSection>());
    DireMaulTest::RegisterBoss("hardmode", Single<HandleHardMode>());
    DireMaulTest::RegisterBoss("east", EastCommands());
    DireMaulTest::RegisterBoss("west", WestCommands());
    DireMaulTest::RegisterBoss("north", NorthCommands());
    DireMaulTest::RegisterBoss("chests", Single<HandleChests>());
    DireMaulTest::RegisterBoss("go", Single<HandleGo>());
    DireMaulTest::RegisterBoss("where", Single<HandleWhere>());
    DireMaulTest::RegisterBoss("boss", Single<HandleBoss>());
}
