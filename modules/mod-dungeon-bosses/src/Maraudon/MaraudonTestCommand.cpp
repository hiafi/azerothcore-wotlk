/*
 * mod-dungeon-bosses, Maraudon: the `.dbtest mara` command shell (MaraudonTestCommand.h) and WP-S0's own subcommands
 * (handoff section 3.2):
 *
 *   .dbtest mara status                       the sections (done or not, their LFG ids), the rare, the Spewer and the
 *                                             hard mode (the shell's `state` prints the boss states first)
 *   .dbtest mara rare [show|present|absent]   Meshlok's saved roll (present respawns him; absent despawns him out of
 *                                             combat)
 *   .dbtest mara hardmode [show|on|off]       the Mother of the Centaur flag (heroic only to arm; never while
 *                                             Theradras fights or once she is DONE); the Bound Spirit's real path is
 *                                             D9H's
 *   .dbtest mara boss <slot|key>              teleport 8 yd in front of the boss's fight point, facing it
 *   .dbtest mara go <place>                   teleport: orange, purple, pristine (the Finder starts), scepter,
 *                                             spewer, ritual, split, remains, bound, veng, maraudos, gelk, kolk,
 *                                             magra, dryad-orange, dryad-purple, dryad-pristine, meshlok, a boss key
 *   .dbtest mara where                        the section and the rooms of the GM's position
 *   .dbtest mara slot <id> <state>            set a slot's state past the DONE-stays-DONE rule
 *   .dbtest mara spewer                       the Corruption Spewer's rule and object state
 *   .dbtest mara reset                        every slot NOT_STARTED, the flag and Meshlok's kill cleared, the end
 *                                             summons despawned; the bosses respawned
 *   .dbtest mara <boss key> <mechanic>        each boss WP's own table (the stubs: `info`)
 */

#include "MaraudonTestCommand.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "MaraudonShared.h"
#include "Map.h"
#include "Player.h"
#include "StringFormat.h"
#include <cctype>
#include <cmath>
#include <string>
#include <utility>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;

namespace
{
    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    char const* RollName(uint32 roll)
    {
        switch (roll)
        {
            case DungeonKit::Roll::Present:
                return "present";
            case DungeonKit::Roll::Absent:
                return "absent";
            default:
                return "unrolled";
        }
    }

    // 8 yd in front of a point, facing it.
    Point3 InFrontOf(Point3 const& s)
    {
        return Point3{ s.x + 8.f * std::cos(s.o), s.y + 8.f * std::sin(s.o), s.z, s.o + DungeonKit::kPi };
    }

    bool Teleport(ChatHandler* handler, Point3 const& at, char const* label)
    {
        handler->GetPlayer()->NearTeleportTo(at.x, at.y, at.z + 1.f, at.o);
        handler->PSendSysMessage("{}: ({:.1f}, {:.1f}, {:.1f})", label, at.x, at.y, at.z);
        return true;
    }

    // A slot from "<n>" or a boss key; kBossCount when neither.
    uint32 SlotFrom(std::string const& name)
    {
        for (uint32 slot = 0; slot < kBossCount; ++slot)
            if (name == kBossKeys[slot] || name == std::to_string(slot))
                return slot;
        return kBossCount;
    }
}

namespace MaraudonTest
{
    InstanceScript* GmInstance(ChatHandler* handler)
    {
        if (!RequireMara(handler))
            return nullptr;
        InstanceScript* instance = handler->GetPlayer()->GetInstanceScript();
        if (!instance)
        {
            handler->SendErrorMessage("No instance script on this map.");
            return nullptr;
        }
        // R-1-FW n1: the build's data ids (100+) mean nothing to another script that took the map over.
        InstanceMap const* map = instance->instance->ToInstanceMap();
        if (!map || map->GetScriptName() != kInstanceScriptName)
        {
            handler->SendErrorMessage("This map does not run {}.", kInstanceScriptName);
            return nullptr;
        }
        return instance;
    }

    void PrintRunState(ChatHandler* handler, InstanceScript const* instance)
    {
        for (uint32 section = 0; section < kSectionCount; ++section)
        {
            uint32 const end = kSectionEnd[section];
            handler->PSendSysMessage("{} (LFG {} / heroic {}): end boss {} {}", kSectionNames[section],
                kSectionLfgNormal[section], kSectionLfgHeroic[section], kBossNames[end],
                DungeonTest::StateName(instance->GetBossState(end)));
        }
        handler->PSendSysMessage("Meshlok roll {}, killed {}; Corruption Spewer open {}",
            RollName(instance->GetData(DATA_MESHLOK_ROLL)), instance->GetData(DATA_MESHLOK_KILLED),
            instance->GetData(DATA_SPEWER_OPEN));
        ObjectGuid const shower = instance->GetGuidData(kGuidHardModeShower);
        handler->PSendSysMessage("Mother of the Centaur flag {} (Bound Spirit open {}, this pull {}, shower {})",
            instance->GetData(DATA_HARD_MODE_ARMED), instance->GetData(DATA_HARD_MODE_OPEN),
            instance->GetData(DATA_HARD_MODE_PULL), shower ? shower.ToString() : std::string("none"));
    }
}

namespace
{
    bool HandleStatus(ChatHandler* handler)
    {
        InstanceScript* instance = MaraudonTest::GmInstance(handler);
        if (!instance)
            return false;
        handler->PSendSysMessage("Maraudon ({}): heroic {}", kInstanceScriptName,
            instance->instance->IsHeroic() ? 1 : 0);
        MaraudonTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleRare(ChatHandler* handler, Optional<std::string> verb)
    {
        InstanceScript* instance = MaraudonTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : "show";
        if (v == "present")
            instance->SetData(DATA_GM_RARE, DungeonKit::Roll::Present);
        else if (v == "absent")
            instance->SetData(DATA_GM_RARE, DungeonKit::Roll::Absent);
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest mara rare [show|present|absent]");
            return false;
        }
        MaraudonTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleHardMode(ChatHandler* handler, Optional<std::string> verb)
    {
        InstanceScript* instance = MaraudonTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : "show";
        if (v == "on" || v == "off")
        {
            uint32 const value = v == "on" ? 1 : 0;
            if (!GmHardModeAllowed(instance->instance->IsHeroic(), SlotState(instance, SLOT_THERADRAS), value))
            {
                handler->SendErrorMessage("Refused: heroic only to arm, and never while Theradras fights or once she "
                    "is DONE.");
                return false;
            }
            instance->SetData(DATA_GM_HARD_MODE, value);
        }
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest mara hardmode [show|on|off]");
            return false;
        }
        MaraudonTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleBoss(ChatHandler* handler, std::string name)
    {
        if (!MaraudonTest::RequireMara(handler))
            return false;
        uint32 const slot = SlotFrom(Lower(name));
        if (slot >= kBossCount)
        {
            handler->SendErrorMessage("Usage: .dbtest mara boss <0..{}|noxxion|razorlash|vyletongue|celebras|"
                "landslide|gizlock|rotgrip|theradras>", kBossCount - 1);
            return false;
        }
        return Teleport(handler, InFrontOf(BossSpot(slot)), kBossNames[slot]);
    }

    bool HandleGo(ChatHandler* handler, std::string name)
    {
        if (!MaraudonTest::RequireMara(handler))
            return false;
        name = Lower(name);
        struct Place
        {
            char const* key;
            Point3 at;
            char const* label;
        };
        static Place const places[] =
        {
            { "orange", kStartOrange, "Orange Crystals' Finder start" },
            { "purple", kStartPurple, "Purple Crystals' Finder start" },
            { "pristine", kStartPristine, "Pristine Waters' Finder start" },
            { "scepter", kScepterLanding, "the Scepter portal's landing" },
            { "spewer", Point3{ kSpewerSpot.x - 6.f, kSpewerSpot.y, kSpewerSpot.z, 0.f }, "the Corruption Spewer" },
            { "ritual", kRitualSpot, "the Scepter ritual spot" },
            { "split", kTrunkSplit, "the Pristine trunk split" },
            { "remains", kRemains, "Zaetar's Remains" },
            { "bound", kBoundSpiritSpot, "Zaetar's Bound Spirit" },
            { "veng", kVengSpot, "the Spirit of Veng" },
            { "maraudos", kMaraudosSpot, "the Spirit of Maraudos" },
            { "gelk", kGelkGhostSpot, "the Spirit of Gelk (D9H)" },
            { "kolk", kKolkGhostSpot, "the Spirit of Kolk (D9H)" },
            { "magra", kMagraGhostSpot, "the Spirit of Magra (D9H)" },
            { "dryad-orange", kDryadOrange, "Orange's dryad (Q)" },
            { "dryad-purple", kDryadPurple, "Purple's dryad (Q)" },
            { "dryad-pristine", kDryadPristine, "Pristine's dryad (Q)" },
            { "meshlok", kMeshlokSpot, "Meshlok's pool" },
        };
        for (Place const& place : places)
            if (name == place.key)
                return Teleport(handler, place.at, place.label);
        uint32 const slot = SlotFrom(name);
        if (slot < kBossCount)
            return Teleport(handler, InFrontOf(BossSpot(slot)), kBossNames[slot]);
        handler->SendErrorMessage("Usage: .dbtest mara go <orange|purple|pristine|scepter|spewer|ritual|split|remains|"
            "bound|veng|maraudos|gelk|kolk|magra|dryad-orange|dryad-purple|dryad-pristine|meshlok|a boss key>");
        return false;
    }

    bool HandleWhere(ChatHandler* handler)
    {
        if (!MaraudonTest::RequireMara(handler))
            return false;
        Player* gm = handler->GetPlayer();
        float const x = gm->GetPositionX();
        float const y = gm->GetPositionY();
        float const z = gm->GetPositionZ();
        Vec2 const p{ x, y };
        handler->PSendSysMessage("section: {}", kSectionNames[SectionOf(p, z)]);
        bool any = false;
        for (uint32 slot = 0; slot < kBossCount; ++slot)
            if (ArenaFor(slot).Contains(p, z))
            {
                handler->PSendSysMessage("inside: {}'s room", kBossNames[slot]);
                any = true;
            }
        if (MeshlokArena().Contains(p, z))
        {
            handler->PSendSysMessage("inside: Meshlok's pool");
            any = true;
        }
        float const floorZ = gm->GetMapHeight(x, y, z + 2.f);
        handler->PSendSysMessage("({:.1f}, {:.1f}, {:.1f}) floor {:.1f} wade {:.1f}{}", x, y, z, floorZ,
            WadeDepth(gm, x, y, floorZ), any ? "" : ", in no boss room");
        return true;
    }

    bool HandleSlot(ChatHandler* handler, uint32 id, uint32 state)
    {
        InstanceScript* instance = MaraudonTest::GmInstance(handler);
        if (!instance)
            return false;
        // TO_BE_DECIDED (5) is the loading state: a slot set to it skips the next change's save.
        if (id >= kBossCount || state >= DungeonKit::State::ToBeDecided)
        {
            handler->SendErrorMessage("Usage: .dbtest mara slot <0..{}> <0..4>", kBossCount - 1);
            return false;
        }
        instance->SetData(DATA_GM_SLOT, (id << 8) | state);
        handler->PSendSysMessage("slot {} {}: {}", id, kBossNames[id],
            DungeonTest::StateName(instance->GetBossState(id)));
        return true;
    }

    bool HandleSpewer(ChatHandler* handler)
    {
        InstanceScript* instance = MaraudonTest::GmInstance(handler);
        if (!instance)
            return false;
        GameObject* spewer = instance->instance->GetGameObject(instance->GetGuidData(kGuidSpewer));
        handler->PSendSysMessage("Corruption Spewer {} (spawn {}): rule open {} (Noxxion {}), object {}",
            uint32(GO_CORRUPTION_SPEWER), kSpewerSpawnGuid, instance->GetData(DATA_SPEWER_OPEN),
            DungeonTest::StateName(instance->GetBossState(SLOT_NOXXION)),
            spewer ? (spewer->GetGoState() == GO_STATE_ACTIVE ? "open" : "closed") : "not loaded");
        return true;
    }

    bool HandleReset(ChatHandler* handler)
    {
        InstanceScript* instance = MaraudonTest::GmInstance(handler);
        if (!instance)
            return false;
        instance->SetData(DATA_GM_RESET, 1);
        handler->PSendSysMessage("reset: every slot NOT_STARTED, the hard mode flag and Meshlok's kill cleared, the "
            "end summons despawned; the bosses respawned (the Spewer stays as it is until the next load)");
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
void AddSC_dungeon_bosses_mara_commandscript()
{
    DungeonTest::DungeonShell shell;
    shell.command = kTestCommand;
    shell.mapId = kMapMaraudon;
    shell.dungeonName = "Maraudon";
    shell.bossNames.assign(kBossNames.begin(), kBossNames.end());
    shell.printState = [](ChatHandler* handler, InstanceScript const* instance)
    {
        MaraudonTest::PrintRunState(handler, instance);
    };
    DungeonTest::RegisterDungeon(std::move(shell));
    MaraudonTest::RegisterBoss("status", Single<HandleStatus>());
    MaraudonTest::RegisterBoss("rare", Single<HandleRare>());
    MaraudonTest::RegisterBoss("hardmode", Single<HandleHardMode>());
    MaraudonTest::RegisterBoss("boss", Single<HandleBoss>());
    MaraudonTest::RegisterBoss("go", Single<HandleGo>());
    MaraudonTest::RegisterBoss("where", Single<HandleWhere>());
    MaraudonTest::RegisterBoss("slot", Single<HandleSlot>());
    MaraudonTest::RegisterBoss("spewer", Single<HandleSpewer>());
    MaraudonTest::RegisterBoss("reset", Single<HandleReset>());
}
