/*
 * mod-dungeon-bosses, Sunken Temple: the `.dbtest sunk` command shell (SunkenTempleTestCommand.h) and WP-S0's own
 * subcommands (handoff section 3.2):
 *
 *   .dbtest sunk status                        the sections (done or not, their LFG ids), the statues and both hard
 *                                              modes (the shell's `state` prints the slot states first)
 *   .dbtest sunk statues [show|step <0-6>]     the puzzle: each statue's Defender, lit or not, the next one wanted;
 *                                              `step` sets the saved step (the lights follow)
 *   .dbtest sunk boss <slot|key>               teleport 8 yd in front of the boss's fight point, facing it
 *   .dbtest sunk go <place>                    teleport: zonein, stair-a, stair-b, mist, altar, pit, idol, font,
 *                                              focus, statue1 .. statue6, rehome1 .. rehome4, a boss key
 *   .dbtest sunk where                         the rooms of the GM's position
 *   .dbtest sunk slot <id> <state>             set a slot's state past the DONE-stays-DONE rule
 *   .dbtest sunk reset                         every slot NOT_STARTED, both flags and the puzzle cleared, the Idol
 *                                              removed; the bosses respawned
 *   .dbtest sunk <boss key> <mechanic>         each boss WP's own table (the stubs: `info`)
 */

#include "SunkenTempleTestCommand.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "StringFormat.h"
#include "SunkenTempleShared.h"
#include <cctype>
#include <cmath>
#include <string>
#include <utility>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;

namespace
{
    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    // 8 yd in front of a point, facing it.
    Point3 InFrontOf(Point3 const& s)
    {
        return Point3{ s.x + 8.f * std::cos(s.o), s.y + 8.f * std::sin(s.o), s.z, s.o + DungeonKit::kPi };
    }

    bool Teleport(ChatHandler* handler, Point3 const& at, std::string const& label)
    {
        handler->GetPlayer()->NearTeleportTo(at.x, at.y, at.z + 1.f, at.o);
        handler->PSendSysMessage("{}: ({:.1f}, {:.1f}, {:.1f})", label, at.x, at.y, at.z);
        return true;
    }

    // A slot from "<n>" or a slot key; kBossCount when neither.
    uint32 SlotFrom(std::string const& name)
    {
        for (uint32 slot = 0; slot < kBossCount; ++slot)
            if (name == kSlotKeys[slot] || name == std::to_string(slot))
                return slot;
        return kBossCount;
    }

    char const* ArmUsage(bool shade)
    {
        return shade ? "Usage: .dbtest sunk shade hardmode [show|arm|clear]"
            : "Usage: .dbtest sunk atal hardmode [show|arm|clear]";
    }

    bool HandleHardMode(ChatHandler* handler, Optional<std::string> const& verb, bool shade)
    {
        InstanceScript* instance = SunkenTempleTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : "show";
        if (v == "arm" || v == "clear")
        {
            uint32 const value = v == "arm" ? 1 : 0;
            bool const heroic = instance->instance->IsHeroic();
            bool const allowed = shade
                ? GmShadeHardModeAllowed(heroic, SlotState(instance, SLOT_SHADE), value)
                : GmAtalHardModeAllowed(heroic, SlotState(instance, SLOT_ATALALARION), value);
            if (!allowed)
            {
                handler->SendErrorMessage("Refused: heroic only to arm, and never while the boss fights or once he is "
                    "DONE.");
                return false;
            }
            instance->SetData(shade ? DATA_GM_SHADE_HM : DATA_GM_ATAL_HM, value);
        }
        else if (v != "show")
        {
            handler->SendErrorMessage(ArmUsage(shade));
            return false;
        }
        SunkenTempleTest::PrintRunState(handler, instance);
        return true;
    }
}

namespace SunkenTempleTest
{
    InstanceScript* GmInstance(ChatHandler* handler)
    {
        if (!RequireSunk(handler))
            return nullptr;
        InstanceScript* instance = handler->GetPlayer()->GetInstanceScript();
        if (!instance)
            handler->SendErrorMessage("No instance script on this map.");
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
        uint32 const step = instance->GetData(DATA_STATUE_STEP);
        handler->PSendSysMessage("Statues: step {} of 6 (next statue {}), Defenders dead 0x{:02X}; Idol out {}; Shade "
            "selectable {}", step, NextStatue(step), instance->GetData(DATA_DEFENDERS_DEAD),
            instance->GetData(DATA_IDOL_SHOWN), instance->GetData(DATA_SHADE_SELECTABLE));
        ObjectGuid const shadeArmer = instance->GetGuidData(kGuidShadeHmArmer);
        handler->PSendSysMessage("Wake the Dreamer flag {} (font open {}, this pull {}, armer {})",
            instance->GetData(DATA_SHADE_HM_ARMED), instance->GetData(DATA_SHADE_HM_OPEN),
            instance->GetData(DATA_SHADE_HM_PULL), shadeArmer ? shadeArmer.ToString() : std::string("none"));
        ObjectGuid const atalArmer = instance->GetGuidData(kGuidAtalHmArmer);
        handler->PSendSysMessage("The Wardens Return flag {} (this pull {}, armer {})",
            instance->GetData(DATA_ATAL_HM_ARMED), instance->GetData(DATA_ATAL_HM_PULL),
            atalArmer ? atalArmer.ToString() : std::string("none"));
    }

    bool HandleShadeHardMode(ChatHandler* handler, Optional<std::string> verb)
    {
        return HandleHardMode(handler, verb, true);
    }

    bool HandleAtalHardMode(ChatHandler* handler, Optional<std::string> verb)
    {
        return HandleHardMode(handler, verb, false);
    }
}

namespace
{
    bool HandleStatus(ChatHandler* handler)
    {
        InstanceScript* instance = SunkenTempleTest::GmInstance(handler);
        if (!instance)
            return false;
        handler->PSendSysMessage("Sunken Temple ({}): heroic {}", kInstanceScriptName,
            instance->instance->IsHeroic() ? 1 : 0);
        SunkenTempleTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleStatues(ChatHandler* handler, Optional<std::string> verb, Optional<uint32> value)
    {
        InstanceScript* instance = SunkenTempleTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : "show";
        if (v == "step")
        {
            if (!value || *value > kStatueCount)
            {
                handler->SendErrorMessage("Usage: .dbtest sunk statues step <0-6>");
                return false;
            }
            instance->SetData(DATA_GM_STATUE_STEP, *value);
        }
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest sunk statues [show|step <0-6>]");
            return false;
        }
        uint32 const step = instance->GetData(DATA_STATUE_STEP);
        uint32 const dead = instance->GetData(DATA_DEFENDERS_DEAD);
        for (uint32 statue = 1; statue <= kStatueCount; ++statue)
        {
            GameObject const* go = instance->instance->GetGameObject(instance->GetGuidData(kGuidStatueBase + statue
                - 1));
            handler->PSendSysMessage("statue {} ({}): Defender {} {}, order {}, lit {}, usable {}, object {}", statue,
                GO_ATALAI_STATUE_FIRST + statue - 1, kBossNames[SLOT_DEFENDER_FIRST + statue - 1],
                DefenderDead(dead, statue) ? "dead" : "alive", PuzzleIndex(statue) + 1, StatueLit(statue, step) ? 1 : 0,
                StatueSelectable(statue, dead, step) ? 1 : 0, go ? "loaded" : "not loaded");
        }
        handler->PSendSysMessage("step {} of 6, next statue {}", step, NextStatue(step));
        return true;
    }

    bool HandleBoss(ChatHandler* handler, std::string name)
    {
        if (!SunkenTempleTest::RequireSunk(handler))
            return false;
        uint32 const slot = SlotFrom(Lower(name));
        if (slot >= kBossCount || slot == SLOT_UNUSED)
        {
            handler->SendErrorMessage("Usage: .dbtest sunk boss <0..{}|a slot key>", kBossCount - 1);
            return false;
        }
        return Teleport(handler, InFrontOf(BossSpot(slot)), kBossNames[slot]);
    }

    bool HandleGo(ChatHandler* handler, std::string name)
    {
        if (!SunkenTempleTest::RequireSunk(handler))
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
            { "zonein", kZoneIn, "the zone-in (both Finder starts)" },
            { "stair-a", kStairATop, "the top of stair A" },
            { "stair-b", kStairBTop, "the top of stair B" },
            { "mist", kMistLine, "Dreamscythe's mist line" },
            { "altar", kAltar, "the Altar of Hakkar" },
            { "pit", kPitCenter, "the pit's center" },
            { "idol", kIdolStock, "the Idol's stock point" },
            { "font", kEssenceFont, "the Essence Font" },
            { "focus", kAvatarFocus, "the Avatar's focus" },
        };
        for (Place const& place : places)
            if (name == place.key)
                return Teleport(handler, place.at, place.label);
        for (uint32 statue = 1; statue <= kStatueCount; ++statue)
            if (name == "statue" + std::to_string(statue))
                return Teleport(handler, kDefenderSpots[statue - 1], "statue " + std::to_string(statue)
                    + "'s Defender spot");
        for (uint32 i = 0; i < kRingRehomes.size(); ++i)
            if (name == "rehome" + std::to_string(i + 1))
                return Teleport(handler, kRingRehomes[i], "ring re-home " + std::to_string(i + 1));
        uint32 const slot = SlotFrom(name);
        if (slot < kBossCount && slot != SLOT_UNUSED)
            return Teleport(handler, InFrontOf(BossSpot(slot)), kBossNames[slot]);
        handler->SendErrorMessage("Usage: .dbtest sunk go <zonein|stair-a|stair-b|mist|altar|pit|idol|font|focus|"
            "statue1..statue6|rehome1..rehome4|a slot key>");
        return false;
    }

    bool HandleWhere(ChatHandler* handler)
    {
        if (!SunkenTempleTest::RequireSunk(handler))
            return false;
        Player* gm = handler->GetPlayer();
        float const x = gm->GetPositionX();
        float const y = gm->GetPositionY();
        float const z = gm->GetPositionZ();
        Vec2 const p{ x, y };
        bool any = false;
        for (uint32 slot = 0; slot < kBossCount; ++slot)
        {
            if (slot == SLOT_UNUSED || slot == SLOT_HM_SHADE || slot == SLOT_HM_ATALALARION)
                continue;
            if (ArenaFor(slot).Contains(p, z))
            {
                handler->PSendSysMessage("inside: {}'s room (section {})", kBossNames[slot],
                    kSectionNames[SectionOfSlot(slot)]);
                any = true;
            }
        }
        float const floorZ = gm->GetMapHeight(x, y, z + 2.f);
        handler->PSendSysMessage("({:.1f}, {:.1f}, {:.1f}) floor {:.1f}{}", x, y, z, floorZ,
            any ? "" : ", in no boss room");
        return true;
    }

    bool HandleSlot(ChatHandler* handler, uint32 id, uint32 state)
    {
        InstanceScript* instance = SunkenTempleTest::GmInstance(handler);
        if (!instance)
            return false;
        // TO_BE_DECIDED (5) is the loading state: a slot set to it skips the next change's save.
        if (id >= kBossCount || id == SLOT_UNUSED || state >= DungeonKit::State::ToBeDecided)
        {
            handler->SendErrorMessage("Usage: .dbtest sunk slot <0..{} but 4> <0..4>", kBossCount - 1);
            return false;
        }
        instance->SetData(DATA_GM_SLOT, (id << 8) | state);
        handler->PSendSysMessage("slot {} {}: {}", id, kBossNames[id],
            DungeonTest::StateName(instance->GetBossState(id)));
        return true;
    }

    bool HandleReset(ChatHandler* handler)
    {
        InstanceScript* instance = SunkenTempleTest::GmInstance(handler);
        if (!instance)
            return false;
        instance->SetData(DATA_GM_RESET, 1);
        handler->PSendSysMessage("reset: every slot NOT_STARTED, both hard mode flags and the statue puzzle cleared, "
            "the Idol removed; the bosses respawned");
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
void AddSC_dungeon_bosses_sunk_commandscript()
{
    DungeonTest::DungeonShell shell;
    shell.command = kTestCommand;
    shell.mapId = kMapSunkenTemple;
    shell.dungeonName = "Sunken Temple";
    shell.bossNames.assign(kBossNames.begin(), kBossNames.end());
    shell.printState = [](ChatHandler* handler, InstanceScript const* instance)
    {
        SunkenTempleTest::PrintRunState(handler, instance);
    };
    DungeonTest::RegisterDungeon(std::move(shell));
    SunkenTempleTest::RegisterBoss("status", Single<HandleStatus>());
    SunkenTempleTest::RegisterBoss("statues", Single<HandleStatues>());
    SunkenTempleTest::RegisterBoss("boss", Single<HandleBoss>());
    SunkenTempleTest::RegisterBoss("go", Single<HandleGo>());
    SunkenTempleTest::RegisterBoss("where", Single<HandleWhere>());
    SunkenTempleTest::RegisterBoss("slot", Single<HandleSlot>());
    SunkenTempleTest::RegisterBoss("reset", Single<HandleReset>());
}
