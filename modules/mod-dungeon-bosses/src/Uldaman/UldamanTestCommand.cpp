/*
 * mod-dungeon-bosses, Uldaman: the `.dbtest uldaman` command shell (UldamanTestCommand.h) and WP-S0's own subcommands
 * (handoff section 3.2 item 11):
 *
 *   .dbtest uldaman section <1|2|3>            teleport to the Finder section's start; prints its Finder ids, its end
 *                                              boss and the doors on its path
 *   .dbtest uldaman release                    the Keystone's path now: the Keystone used, the Seal open and latched,
 *                                              Ironaya attackable (no 27 s timer, no line)
 *   .dbtest uldaman hardmode <arm|clear>       the committed hard mode flag (heroic only to arm; never while Archaedas
 *                                              fights or is DONE). His next pull still needs D9H's package (the
 *                                              verdict) to arm the fight
 *   .dbtest uldaman trial [reset]              the Stone Keepers' trial: its state, the controller and the four
 *                                              Keepers; `reset` sends it dormant (the controller goes)
 *   .dbtest uldaman chest [0|1]                place the Keepers' chest now (1, the default) or remove it (0) and hold
 *                                              it off until `chest 1` or a reload
 *   .dbtest uldaman endnpc <0|1>               summon the End NPC now (any difficulty), or remove it (0)
 *   .dbtest uldaman doors                      every managed door: its state now and what the rule wants
 *   .dbtest uldaman go <place>                 teleport: entrance, revelosh, dwarves, keystone, ironaya, backdoor,
 *                                              sentinel, stonekeeper, galgann, grimlok, westdoor, altar, archaedas
 *   .dbtest uldaman where                      which Uldaman rooms hold the GM's position, and the floor (the
 *                                              playtest's .gps)
 *   .dbtest uldaman boss <slot> <state>        set a slot's state (0 NOT_STARTED, 1 IN_PROGRESS, 3 DONE ...)
 */

#include "UldamanTestCommand.h"
#include "Chat.h"
#include "Creature.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "UldamanRework.h"
#include <array>
#include <cctype>
#include <optional>
#include <string>
#include <utility>

using namespace Acore::ChatCommands;
using namespace UldamanRework;

namespace UldamanTest
{
    InstanceScript* GmInstance(ChatHandler* handler)
    {
        if (!RequireUldaman(handler))
            return nullptr;
        InstanceScript* instance = handler->GetPlayer()->GetInstanceScript();
        if (!instance)
            handler->SendErrorMessage("No instance script on this map.");
        return instance;
    }

    void PrintRunState(ChatHandler* handler, InstanceScript const* instance)
    {
        uint32 const trial = instance->GetData(DATA_TRIAL_STATE);
        uint32 const chest = instance->GetData(DATA_KEEPERS_CHEST);
        handler->PSendSysMessage("keystone used {}, seal open {}, section {}",
            instance->GetData(DATA_IRONAYA_DOORS) == DONE ? 1 : 0, instance->GetData(DATA_SEAL_OPEN),
            instance->GetData(DATA_SECTION));
        handler->PSendSysMessage("hard mode: conduit latch {}, flag {}, verdict {}, kill {}",
            instance->GetData(DATA_CONDUIT_LATCH), instance->GetData(DATA_HARD_MODE),
            instance->GetData(DATA_HARD_MODE_VERDICT), instance->GetData(DATA_HARD_MODE_KILLED));
        handler->PSendSysMessage("keepers' trial {} ({}), chest {} ({}), end npc {}, stock data 1 {} / 2 {}", trial,
            trial < kTrialNames.size() ? kTrialNames[trial] : "?", chest, chest < kChestNames.size() ?
            kChestNames[chest] : "?", instance->GetData(DATA_END_NPC), instance->GetData(DATA_STONE_KEEPERS),
            instance->GetData(DATA_ARCHAEDAS));
    }
}

namespace
{
    struct Place
    {
        char const* name;
        Point3 at;
    };

    // Where each room is entered from (section 3.8), clear of its boss; z the floor's [navmesh estimate].
    std::array<Place, 13> constexpr kPlaces{ {
        { "entrance",    kSection1Start },
        { "revelosh",    { -227.8f, 168.8f, -44.0f, 3.2f } },          // the hall's largest free disc, facing him
        { "dwarves",     { -355.8f, 118.8f, -45.0f, 0.9f } },          // the dish's free disc
        { "keystone",    kKeystoneHallSpot },
        { "ironaya",     { -234.6f, 300.0f, -47.6f, 1.57f } },         // inside the Seal, facing her
        { "backdoor",    kSection2Start },
        { "sentinel",    { -185.4f, 389.6f, -36.4f, 0.f } },           // the Echomok Door, facing the cavern
        { "stonekeeper", { -45.0f, 221.0f, -48.3f, 0.f } },            // the hall's north end, beside him
        { "galgann",     kCheckpointGalgann },                         // the cave's mouth
        { "grimlok",     { 61.0f, 398.0f, -38.3f, 1.57f } },           // the warren's mouth
        { "westdoor",    kSection3Start },
        { "altar",       { 98.8f, 272.5f, -26.45f, 0.f } },            // 6 yd south of the Keepers' altar
        { "archaedas",   { 78.0f, 259.0f, -52.06f, 0.47f } },          // inside the lower door, facing him
    } };

    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    bool HandleSection(ChatHandler* handler, uint32 number)
    {
        InstanceScript* instance = UldamanTest::GmInstance(handler);
        if (!instance)
            return false;
        FinderSection const* section = SectionByNumber(number);
        if (!section)
        {
            handler->SendErrorMessage("Usage: .dbtest uldaman section <1|2|3>");
            return false;
        }
        Player* gm = handler->GetPlayer();
        gm->NearTeleportTo(section->start.x, section->start.y, section->start.z, section->start.o);
        handler->PSendSysMessage("Section {} {} (Finder {} / heroic {}): start ({:.1f}, {:.1f}, {:.1f}); ends on {} "
            "({}); run section now {}", section->number, section->name, section->lfgNormal, section->lfgHeroic,
            section->start.x, section->start.y, section->start.z, kBossNames[section->endSlot],
            DungeonTest::StateName(instance->GetBossState(section->endSlot)), instance->GetData(DATA_SECTION));
        for (uint32 entry : section->doors)
        {
            if (!entry)
                continue;
            GameObject* door = gm->FindNearestGameObject(entry, 2000.f);
            if (door)
                handler->PSendSysMessage("  door {} {}: state {} at ({:.1f}, {:.1f}, {:.1f})", entry, door->GetName(),
                    uint32(door->GetGoState()), door->GetPositionX(), door->GetPositionY(), door->GetPositionZ());
            else
                handler->PSendSysMessage("  door {}: not loaded (its grid is not active)", entry);
        }
        return true;
    }

    bool HandleRelease(ChatHandler* handler)
    {
        InstanceScript* instance = UldamanTest::GmInstance(handler);
        if (!instance)
            return false;
        instance->SetData(DATA_GM_RELEASE, 1);
        UldamanTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleHardMode(ChatHandler* handler, std::string what)
    {
        InstanceScript* instance = UldamanTest::GmInstance(handler);
        if (!instance)
            return false;
        what = Lower(what);
        if (what != "arm" && what != "clear")
        {
            handler->SendErrorMessage("Usage: .dbtest uldaman hardmode <arm|clear>");
            return false;
        }
        uint32 const value = what == "arm" ? 1 : 0;
        instance->SetData(DATA_GM_HARD_MODE, value);
        if (instance->GetData(DATA_HARD_MODE) != value)
            handler->SendErrorMessage("Refused: heroic only to arm, never while Archaedas fights or is DONE.");
        UldamanTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleTrial(ChatHandler* handler, Optional<std::string> what)
    {
        InstanceScript* instance = UldamanTest::GmInstance(handler);
        if (!instance)
            return false;
        if (what && Lower(*what) == "reset")
            instance->SetData(DATA_GM_TRIAL, 0);
        else if (what)
        {
            handler->SendErrorMessage("Usage: .dbtest uldaman trial [reset]");
            return false;
        }
        uint32 const trial = instance->GetData(DATA_TRIAL_STATE);
        ObjectGuid const controller = instance->GetGuidData(kGuidTrialController);
        handler->PSendSysMessage("trial {} ({}), controller {}", trial, trial < kTrialNames.size() ?
            kTrialNames[trial] : "?", controller ? controller.ToString() : std::string("none"));
        Map* map = handler->GetPlayer()->GetMap();
        for (uint32 i = 0; i < kKeeperCount; ++i)
        {
            ObjectGuid const guid = instance->GetGuidData(kGuidKeeperBase + i);
            Creature* keeper = guid ? map->GetCreature(guid) : nullptr;
            handler->PSendSysMessage("  keeper {} (spawn {}): {}", kKeeperNames[i], kKeeperSpawns[i],
                !keeper ? "not loaded" : keeper->IsAlive() ? (keeper->IsInCombat() ? "fighting" : "alive") : "dead");
        }
        return true;
    }

    bool HandleChest(ChatHandler* handler, Optional<uint32> place)
    {
        InstanceScript* instance = UldamanTest::GmInstance(handler);
        if (!instance)
            return false;
        instance->SetData(DATA_GM_CHEST, place.value_or(1) ? 1 : 0);
        UldamanTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleEndNpc(ChatHandler* handler, uint32 which)
    {
        InstanceScript* instance = UldamanTest::GmInstance(handler);
        if (!instance)
            return false;
        if (which > 1)
        {
            handler->SendErrorMessage("Usage: .dbtest uldaman endnpc <0|1> (0 removes it)");
            return false;
        }
        instance->SetData(DATA_GM_END_NPC, which);
        UldamanTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleDoors(ChatHandler* handler)
    {
        InstanceScript* instance = UldamanTest::GmInstance(handler);
        if (!instance)
            return false;
        DoorInputs in;
        in.ironayaDoors = instance->GetData(DATA_IRONAYA_DOORS);
        in.sealOpen = instance->GetData(DATA_SEAL_OPEN) != 0;
        in.keepersSlot = SettledSlotState(uint32(instance->GetBossState(BOSS_STONE_KEEPERS)));
        in.archaedasSlot = SettledSlotState(uint32(instance->GetBossState(BOSS_ARCHAEDAS)));
        std::array<std::pair<uint32, char const*>, 7> const doors{ {
            { kGuidKeystone, "Keystone" }, { kGuidSeal, "Seal of Khaz'Mul" }, { kGuidEchomokDoor, "Echomok Door" },
            { kGuidTempleDoorEast, "Temple Door (east, the Keepers')" },
            { kGuidTempleDoorWest, "Temple Door (west, section 3)" },
            { kGuidTempleDoorLower, "Temple Door (lower, Archaedas)" }, { kGuidVault, "The Ancient Vault" },
        } };
        Map* map = handler->GetPlayer()->GetMap();
        for (auto const& [key, name] : doors)
        {
            ObjectGuid const guid = instance->GetGuidData(key);
            GameObject* door = guid ? map->GetGameObject(guid) : nullptr;
            if (!door)
            {
                handler->PSendSysMessage("{}: not loaded", name);
                continue;
            }
            std::optional<bool> const wanted = DoorShouldBeOpen(door->GetEntry(), in);
            handler->PSendSysMessage("{} {}: {} (rule: {}), selectable {}", name, door->GetEntry(),
                door->GetGoState() == GO_STATE_ACTIVE ? "open" : "shut", !wanted ? "none" : *wanted ? "open" : "shut",
                door->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE) ? 0 : 1);
        }
        return true;
    }

    bool HandleGo(ChatHandler* handler, std::string name)
    {
        if (!UldamanTest::RequireUldaman(handler))
            return false;
        name = Lower(name);
        for (Place const& place : kPlaces)
        {
            if (name != place.name)
                continue;
            handler->GetPlayer()->NearTeleportTo(place.at.x, place.at.y, place.at.z, place.at.o);
            handler->PSendSysMessage("{}: ({:.1f}, {:.1f}, {:.1f})", place.name, place.at.x, place.at.y, place.at.z);
            return true;
        }
        handler->SendErrorMessage("Usage: .dbtest uldaman go <entrance|revelosh|dwarves|keystone|ironaya|backdoor|"
            "sentinel|stonekeeper|galgann|grimlok|westdoor|altar|archaedas>");
        return false;
    }

    bool HandleWhere(ChatHandler* handler)
    {
        if (!UldamanTest::RequireUldaman(handler))
            return false;
        Player* gm = handler->GetPlayer();
        Vec2 const p{ gm->GetPositionX(), gm->GetPositionY() };
        float const z = gm->GetPositionZ();
        std::array<std::pair<char const*, Arena>, 9> const places{ {
            { "Revelosh's hall", ReveloshArena() },
            { "the Lost Dwarves' dish", DwarvesArena() },
            { "Ironaya's chamber", IronayaArena() },
            { "the Obsidian Sentinel's cavern", SentinelArena() },
            { "the Ancient Stone Keeper's hall", StoneKeeperArena() },
            { "Galgann's cave", GalgannArena() },
            { "Grimlok's warren", GrimlokArena() },
            { "the Hall of the Keepers (upper floor)", KeepersHallArena() },
            { "Archaedas's chamber (lower floor)", ArchaedasChamberArena() },
        } };
        bool any = false;
        for (auto const& [name, arena] : places)
            if (arena.Contains(p, z))
            {
                handler->PSendSysMessage("inside: {}", name);
                any = true;
            }
        handler->PSendSysMessage("({:.1f}, {:.1f}, {:.1f}){}; same floor as the Keepers' hall {}, as Archaedas's "
            "chamber {}", p.x, p.y, z, any ? "" : ": in no Uldaman room", SameFloor(z, kKeepersFloorZ) ? "yes" : "no",
            SameFloor(z, kArchaedasFloorZ) ? "yes" : "no");
        return true;
    }

    bool HandleBoss(ChatHandler* handler, uint32 id, uint32 state)
    {
        InstanceScript* instance = UldamanTest::GmInstance(handler);
        if (!instance)
            return false;
        // TO_BE_DECIDED (5) is the loading state: a slot set to it skips the next change's save and switch.
        if (id >= kBossCount || state >= TO_BE_DECIDED)
        {
            handler->SendErrorMessage("Usage: .dbtest uldaman boss <0..{}> <0..4>", kBossCount - 1);
            return false;
        }
        instance->SetBossState(id, EncounterState(state));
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
void AddSC_dungeon_bosses_uldaman_commandscript()
{
    DungeonTest::DungeonShell shell;
    shell.command = kTestCommand;
    shell.mapId = kMapUldaman;
    shell.dungeonName = "Uldaman";
    shell.bossNames.assign(kBossNames.begin(), kBossNames.end());
    shell.printState = [](ChatHandler* handler, InstanceScript const* instance)
    {
        UldamanTest::PrintRunState(handler, instance);
    };
    DungeonTest::RegisterDungeon(std::move(shell));
    UldamanTest::RegisterBoss("section", Single<HandleSection>());
    UldamanTest::RegisterBoss("release", Single<HandleRelease>());
    UldamanTest::RegisterBoss("hardmode", Single<HandleHardMode>());
    UldamanTest::RegisterBoss("trial", Single<HandleTrial>());
    UldamanTest::RegisterBoss("chest", Single<HandleChest>());
    UldamanTest::RegisterBoss("endnpc", Single<HandleEndNpc>());
    UldamanTest::RegisterBoss("doors", Single<HandleDoors>());
    UldamanTest::RegisterBoss("go", Single<HandleGo>());
    UldamanTest::RegisterBoss("where", Single<HandleWhere>());
    UldamanTest::RegisterBoss("boss", Single<HandleBoss>());
}
