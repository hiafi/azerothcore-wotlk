/*
 * mod-dungeon-bosses, Stormwind Stockade: the `.dbtest stockade` command shell (StockadeTestCommand.h) and WP-S0's own
 * subcommands (handoff section 3.2 item 11):
 *
 *   .dbtest stockade hostages                  the committed mask and count, then each trio: its boss's state, its
 *                                              live bits, and each hostage (bound, freed, dead, lost, not summoned)
 *   .dbtest stockade hostages mask <m>         set the committed mask (0 to 4095, saved; a GM path: any bits)
 *   .dbtest stockade hostages kill <bit>       kill that bound hostage now (0 to 11; counted lost)
 *   .dbtest stockade spawn bruegal [absent]    the saved roll to present (and respawn him), or to absent
 *   .dbtest stockade gate [summon|clear]       the Bazil gate: Bazil, his Insurgent and Convict, the dialogue guard;
 *                                              `summon` brings them now (as at Hamhock's DONE), `clear` removes them
 *   .dbtest stockade hardmode [arm|clear]      the armed flag and the offer (heroic only to arm; never while Bazil
 *                                              fights or is DONE; the GM path skips the 9-rescued check)
 *   .dbtest stockade roster                    the door roster: each committed bit's Rescued Stockade Guard
 *   .dbtest stockade go <place>                teleport: landing, targorr, bruegal, westhall, dextren, kam, hamhock,
 *                                              door, bazil, hallway, marlowe
 *   .dbtest stockade where                     which Stockade rooms hold the GM's position (the playtest's .gps)
 *   .dbtest stockade slot <slot> <state>       set a slot's state (0 NOT_STARTED, 1 IN_PROGRESS, 3 DONE ...)
 *   .dbtest stockade reset                     every slot NOT_STARTED, the mask and the flag 0 (the roll kept), the
 *                                              summons rebuilt, the dead bosses respawned
 */

#include "StockadeTestCommand.h"
#include "Chat.h"
#include "Creature.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "StockadeKit.h"
#include "StockadeRework.h"
#include <array>
#include <cctype>
#include <string>
#include <utility>

using namespace Acore::ChatCommands;
using namespace StockadeRework;

namespace StockadeTest
{
    InstanceScript* GmInstance(ChatHandler* handler)
    {
        if (!RequireStockade(handler))
            return nullptr;
        InstanceScript* instance = handler->GetPlayer()->GetInstanceScript();
        if (!instance)
            handler->SendErrorMessage("No instance script on this map.");
        return instance;
    }

    void PrintRunState(ChatHandler* handler, InstanceScript const* instance)
    {
        uint32 const mask = instance->GetData(DATA_RESCUED_MASK);
        uint32 const roll = instance->GetData(DATA_BRUEGAL_ROLL);
        handler->PSendSysMessage("rescued mask 0x{:03X} ({} of 12, hard mode threshold {}), lost this life 0x{:03X}",
            mask, instance->GetData(DATA_RESCUED_COUNT), kHardModeThreshold, instance->GetData(DATA_LOST_MASK));
        handler->PSendSysMessage("trios live now: targorr {} dextren {} kam {} hamhock {}",
            instance->GetData(DATA_LIVE_TRIO_BASE + uint32(TRIO_TARGORR)),
            instance->GetData(DATA_LIVE_TRIO_BASE + uint32(TRIO_DEXTREN)),
            instance->GetData(DATA_LIVE_TRIO_BASE + uint32(TRIO_KAM)),
            instance->GetData(DATA_LIVE_TRIO_BASE + uint32(TRIO_HAMHOCK)));
        handler->PSendSysMessage("bruegal roll {} ({}), bazil gate {}, bazil present {}, companions dead {}", roll,
            roll == DungeonKit::Roll::Present ? "present" : roll == DungeonKit::Roll::Absent ? "absent" : "unrolled",
            instance->GetData(DATA_BAZIL_GATE), instance->GetData(DATA_BAZIL_PRESENT),
            instance->GetData(DATA_COMPANIONS_DEAD));
        handler->PSendSysMessage("hard mode: flag {}, offered {}, stand down {}, verdict {}, kill {}",
            instance->GetData(DATA_HARD_MODE), instance->GetData(DATA_HARD_MODE_OFFERED),
            instance->GetData(DATA_STAND_DOWN_OFFERED), instance->GetData(DATA_HARD_MODE_VERDICT),
            instance->GetData(DATA_HARD_MODE_KILLED));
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
    std::array<Place, 11> constexpr kPlaces{ {
        { "landing",  kFinderStart },
        { "targorr",  { 154.8f, 0.8f, -25.6f, 0.f } },              // the room's largest free disc, facing north
        { "bruegal",  { 139.5f, 44.4f, -34.8f, 0.f } },             // inside the cell door, 13.9 yd from his spawn
        { "westhall", { 153.2f, 108.3f, -35.12f, 1.07f } },         // the west hall's center, facing the chamber door
        { "dextren",  { 165.2f, 130.8f, -33.94f, 0.24f } },         // the chamber's largest free disc
        { "kam",      { 133.0f, -67.0f, -34.86f, 0.f } },           // inside his door
        { "hamhock",  { 110.0f, -95.0f, -35.19f, 4.21f } },         // inside the wing door, facing him
        { "door",     { 101.9f, -112.3f, -35.1f, 4.24f } },         // behind the door roster, facing Bazil's door
        { "bazil",    { 92.8f, -129.2f, -33.94f, 4.1f } },          // his chamber's largest free disc
        { "hallway",  kHallway },                                   // the rescued guards' run-in start
        { "marlowe",  kMarloweSpot },                               // the quest NPC's spot (Q)
    } };

    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    char const* HostageState(Creature const* hostage, bool lost)
    {
        if (!hostage)
            return lost ? "lost (gone)" : "not summoned";
        if (!hostage->IsAlive())
            return "dead";
        if (lost)
            return "lost";
        return hostage->HasAura(SPELL_SHACKLED) ? "bound" : "freed";
    }

    bool HandleHostages(ChatHandler* handler, Optional<std::string> what, Optional<uint32> value)
    {
        InstanceScript* instance = StockadeTest::GmInstance(handler);
        if (!instance)
            return false;
        if (what)
        {
            std::string const verb = Lower(*what);
            if (verb == "mask" && value && *value <= kMaskAll)
                instance->SetData(DATA_GM_MASK, *value);
            else if (verb == "kill" && value && *value < kHostageCount)
                instance->SetData(DATA_GM_KILL_HOSTAGE, *value);
            else
            {
                handler->SendErrorMessage("Usage: .dbtest stockade hostages [mask <0-4095> | kill <0-11>]");
                return false;
            }
        }
        uint32 const lost = instance->GetData(DATA_LOST_MASK);
        handler->PSendSysMessage("rescued mask 0x{:03X} ({} of 12)", instance->GetData(DATA_RESCUED_MASK),
            instance->GetData(DATA_RESCUED_COUNT));
        for (uint32 trio = 0; trio < kTrioCount; ++trio)
        {
            handler->PSendSysMessage("trio {} {}: boss {}, live {}, committed {}", trio, kTrioNames[trio],
                DungeonTest::StateName(instance->GetBossState(kTrioSlot[trio])),
                instance->GetData(DATA_LIVE_TRIO_BASE + trio), TrioBits(instance->GetData(DATA_RESCUED_MASK), trio));
            for (uint32 guard = 0; guard < kGuardsPerTrio; ++guard)
            {
                uint32 const bit = HostageBit(trio, guard);
                Creature const* hostage = HostageGuard(instance, bit);
                handler->PSendSysMessage("  bit {} guard {}: {}", bit, guard, HostageState(hostage,
                    (lost & (1u << bit)) != 0));
            }
        }
        return true;
    }

    bool HandleSpawn(ChatHandler* handler, std::string who, Optional<std::string> how)
    {
        InstanceScript* instance = StockadeTest::GmInstance(handler);
        if (!instance)
            return false;
        if (Lower(who) != "bruegal" || (how && Lower(*how) != "absent" && Lower(*how) != "present"))
        {
            handler->SendErrorMessage("Usage: .dbtest stockade spawn bruegal [present|absent]");
            return false;
        }
        bool const absent = how && Lower(*how) == "absent";
        instance->SetData(DATA_GM_BRUEGAL, absent ? DungeonKit::Roll::Absent : DungeonKit::Roll::Present);
        handler->PSendSysMessage("Bruegal's roll is now {} (slot 5 {}).", absent ? "absent" : "present",
            DungeonTest::StateName(instance->GetBossState(BOSS_BRUEGAL)));
        return true;
    }

    bool HandleGate(ChatHandler* handler, Optional<std::string> what)
    {
        InstanceScript* instance = StockadeTest::GmInstance(handler);
        if (!instance)
            return false;
        if (what)
        {
            std::string const verb = Lower(*what);
            if (verb != "summon" && verb != "clear")
            {
                handler->SendErrorMessage("Usage: .dbtest stockade gate [summon|clear]");
                return false;
            }
            instance->SetData(DATA_GM_BAZIL, verb == "summon" ? 1 : 0);
        }
        Map* map = handler->GetPlayer()->GetMap();
        auto describe = [&](char const* name, uint32 key)
        {
            ObjectGuid const guid = instance->GetGuidData(key);
            Creature* unit = guid ? map->GetCreature(guid) : nullptr;
            handler->PSendSysMessage("  {}: {}", name, !unit ? "none" : unit->IsAlive() ?
                (unit->IsInCombat() ? "fighting" : "standing") : "dead");
        };
        handler->PSendSysMessage("gate {} (Hamhock {}, Bazil {}), companions dead {}",
            instance->GetData(DATA_BAZIL_GATE), DungeonTest::StateName(instance->GetBossState(BOSS_HAMHOCK)),
            DungeonTest::StateName(instance->GetBossState(BOSS_BAZIL)), instance->GetData(DATA_COMPANIONS_DEAD));
        describe("Bazil", kGuidBossBase + BOSS_BAZIL);
        describe("Insurgent", kGuidInsurgent);
        describe("Convict", kGuidConvict);
        describe("dialogue guard", kGuidDialogueGuard);
        return true;
    }

    bool HandleHardMode(ChatHandler* handler, Optional<std::string> what)
    {
        InstanceScript* instance = StockadeTest::GmInstance(handler);
        if (!instance)
            return false;
        if (what)
        {
            std::string const verb = Lower(*what);
            if (verb != "arm" && verb != "clear")
            {
                handler->SendErrorMessage("Usage: .dbtest stockade hardmode [arm|clear]");
                return false;
            }
            uint32 const value = verb == "arm" ? 1 : 0;
            instance->SetData(DATA_GM_HARD_MODE, value);
            if (instance->GetData(DATA_HARD_MODE) != value)
                handler->SendErrorMessage("Refused: heroic only to arm, never while Bazil fights or is DONE.");
        }
        StockadeTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleRoster(ChatHandler* handler)
    {
        InstanceScript* instance = StockadeTest::GmInstance(handler);
        if (!instance)
            return false;
        uint32 const mask = instance->GetData(DATA_RESCUED_MASK);
        handler->PSendSysMessage("door roster: stands {} (Hamhock {}), mask 0x{:03X}, rioters stopped per wave {}",
            DoorRosterStands(SettledSlotState(uint32(instance->GetBossState(BOSS_HAMHOCK)))) ? 1 : 0,
            DungeonTest::StateName(instance->GetBossState(BOSS_HAMHOCK)), mask, RioterStopCount(RescuedCount(mask)));
        for (uint32 bit = 0; bit < kHostageCount; ++bit)
        {
            if (!(mask & (1u << bit)))
                continue;
            Creature const* guard = RescuedGuard(instance, bit);
            handler->PSendSysMessage("  bit {} (trio {}): {}", bit, kTrioNames[TrioOfBit(bit)], !guard ? "none" :
                guard->IsAlive() ? (guard->IsInCombat() ? "fighting" : "at the door") : "dead");
        }
        return true;
    }

    bool HandleGo(ChatHandler* handler, std::string name)
    {
        if (!StockadeTest::RequireStockade(handler))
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
        handler->SendErrorMessage("Usage: .dbtest stockade go <landing|targorr|bruegal|westhall|dextren|kam|hamhock|"
            "door|bazil|hallway|marlowe>");
        return false;
    }

    bool HandleWhere(ChatHandler* handler)
    {
        if (!StockadeTest::RequireStockade(handler))
            return false;
        Player* gm = handler->GetPlayer();
        Vec2 const p{ gm->GetPositionX(), gm->GetPositionY() };
        float const z = gm->GetPositionZ();
        std::array<std::pair<char const*, Arena>, 6> const places{ {
            { "Targorr's room", TargorrArena() },
            { "Bruegal's cell", BruegalArena() },
            { "Dextren's chamber and the west hall", DextrenArena() },
            { "Kam's room", KamArena() },
            { "Hamhock's hall (Bazil's arena)", HamhockArena() },
            { "Bazil's chamber and door neck", BazilPullArena() },
        } };
        bool any = false;
        for (auto const& [name, arena] : places)
            if (arena.Contains(p, z))
            {
                handler->PSendSysMessage("inside: {}", name);
                any = true;
            }
        if (InsideProp(p))
        {
            handler->PSendSysMessage("inside: an open-frame prop (rule 50: no spot, landing or pick here)");
            any = true;
        }
        handler->PSendSysMessage("({:.2f}, {:.2f}, {:.2f}){}", p.x, p.y, z, any ? "" : ": in no Stockade room");
        return true;
    }

    bool HandleSlot(ChatHandler* handler, uint32 id, uint32 state)
    {
        InstanceScript* instance = StockadeTest::GmInstance(handler);
        if (!instance)
            return false;
        // TO_BE_DECIDED (5) is the loading state: a slot set to it skips the next change's save and switch.
        if (id >= kBossCount || state >= TO_BE_DECIDED)
        {
            handler->SendErrorMessage("Usage: .dbtest stockade slot <0..{}> <0..4>", kBossCount - 1);
            return false;
        }
        instance->SetBossState(id, EncounterState(state));
        handler->PSendSysMessage("slot {} {}: {}", id, kBossNames[id],
            DungeonTest::StateName(instance->GetBossState(id)));
        return true;
    }

    bool HandleReset(ChatHandler* handler)
    {
        InstanceScript* instance = StockadeTest::GmInstance(handler);
        if (!instance)
            return false;
        instance->SetData(DATA_GM_RESET, 1);
        StockadeTest::PrintRunState(handler, instance);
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
void AddSC_dungeon_bosses_stockade_commandscript()
{
    DungeonTest::DungeonShell shell;
    shell.command = kTestCommand;
    shell.mapId = kMapStockade;
    shell.dungeonName = "the Stormwind Stockade";
    shell.bossNames.assign(kBossNames.begin(), kBossNames.end());
    shell.printState = [](ChatHandler* handler, InstanceScript const* instance)
    {
        StockadeTest::PrintRunState(handler, instance);
    };
    DungeonTest::RegisterDungeon(std::move(shell));
    StockadeTest::RegisterBoss("hostages", Single<HandleHostages>());
    StockadeTest::RegisterBoss("spawn", Single<HandleSpawn>());
    StockadeTest::RegisterBoss("gate", Single<HandleGate>());
    StockadeTest::RegisterBoss("hardmode", Single<HandleHardMode>());
    StockadeTest::RegisterBoss("roster", Single<HandleRoster>());
    StockadeTest::RegisterBoss("go", Single<HandleGo>());
    StockadeTest::RegisterBoss("where", Single<HandleWhere>());
    StockadeTest::RegisterBoss("slot", Single<HandleSlot>());
    StockadeTest::RegisterBoss("reset", Single<HandleReset>());
}
