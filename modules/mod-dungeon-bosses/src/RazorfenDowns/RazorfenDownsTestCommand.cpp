/*
 * mod-dungeon-bosses, Razorfen Downs: the `.dbtest rfd` command shell (RazorfenDownsTestCommand.h) and WP-S0's own
 * subcommands (handoff section 3.2):
 *
 *   .dbtest rfd spawn ragglesnout            the rare forced present and his spawn respawned
 *   .dbtest rfd gong [show|reset]            the gong phase; reset: back to 0 (rings again)
 *   .dbtest rfd fires [show|done|clear]      the idol fires; done: the three fire objects deleted (the brazier comes
 *                                            only with slot 4 DONE); clear: back on the next load
 *   .dbtest rfd rare [show|present|absent]   Ragglesnout's saved roll (absent despawns him out of combat)
 *   .dbtest rfd hardmode [show|arm|undo]     The Long Cold's flag (heroic only to arm; never while Amnennar fights or
 *                                            once he is DONE); the Phylactery's real path is D6H's
 *   .dbtest rfd go <place>                   teleport: zonein, entrance, checkpoint, gong, web, brazier, malcin,
 *                                            landing1, landing2, exit, end, a boss key, ragglesnout
 *   .dbtest rfd where                        the rooms of the GM's position
 *   .dbtest rfd slot <id> <state>            set a slot's state past the DONE-stays-DONE rule
 *   .dbtest rfd reset                        every slot NOT_STARTED, the gong, fires, flag and kill flag cleared; the
 *                                            bosses respawned
 *   .dbtest rfd <boss key> <mechanic>        each boss WP's own table (the stubs: `info`)
 */

#include "RazorfenDownsTestCommand.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "RazorfenDownsShared.h"
#include "StringFormat.h"
#include <cctype>
#include <cmath>
#include <string>
#include <utility>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;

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

    // Where `.dbtest rfd go <boss key>` lands: 8 yd in front of the boss's fight spot, facing it.
    Point3 const& BossSpot(uint32 slot)
    {
        switch (slot)
        {
            case SLOT_TUTENKASH:
                return kWebFightSpot;
            case SLOT_MORDRESH:
                return kMordreshFoot;
            case SLOT_GLUTTON:
                return kGluttonSpawn;
            case SLOT_AMNENNAR:
                return kAmnennarSpawn;
            default:
                return kChannelPoint;
        }
    }
}

namespace RazorfenDownsTest
{
    InstanceScript* GmInstance(ChatHandler* handler)
    {
        if (!RequireRfd(handler))
            return nullptr;
        InstanceScript* instance = handler->GetPlayer()->GetInstanceScript();
        if (!instance)
            handler->SendErrorMessage("No instance script on this map.");
        return instance;
    }

    void PrintRunState(ChatHandler* handler, InstanceScript const* instance)
    {
        handler->PSendSysMessage("gong phase {} (0 not rung, 1 rung, 3 done); idol fires {}",
            instance->GetData(DATA_GONG), DungeonTest::StateName(instance->GetData(DATA_FIRES)));
        handler->PSendSysMessage("Ragglesnout roll {}, killed {}", RollName(instance->GetData(DATA_RAGGLESNOUT_ROLL)),
            instance->GetData(DATA_RAGGLESNOUT_KILLED));
        handler->PSendSysMessage("The Long Cold flag {} (Phylactery open {}, used {}, this pull {})",
            instance->GetData(DATA_LONG_COLD_ARMED), instance->GetData(DATA_PHYLACTERY_OPEN),
            instance->GetData(DATA_PHYLACTERY_USED), instance->GetData(DATA_LONG_COLD_PULL));
    }
}

namespace
{
    bool HandleSpawn(ChatHandler* handler, std::string what)
    {
        InstanceScript* instance = RazorfenDownsTest::GmInstance(handler);
        if (!instance)
            return false;
        if (Lower(what) != kRagglesnoutKey)
        {
            handler->SendErrorMessage("Usage: .dbtest rfd spawn ragglesnout");
            return false;
        }
        instance->SetData(DATA_GM_SPAWN_RAGGLESNOUT, 1);
        handler->PSendSysMessage("Ragglesnout forced present and respawned (spawn {})", kRagglesnoutSpawnGuid);
        return true;
    }

    bool HandleGong(ChatHandler* handler, Optional<std::string> verb)
    {
        InstanceScript* instance = RazorfenDownsTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : "show";
        if (v == "reset")
            instance->SetData(DATA_GM_GONG, 0);
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest rfd gong [show|reset]");
            return false;
        }
        RazorfenDownsTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleFires(ChatHandler* handler, Optional<std::string> verb)
    {
        InstanceScript* instance = RazorfenDownsTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : "show";
        if (v == "done")
            instance->SetData(DATA_GM_FIRES, 1);
        else if (v == "clear")
            instance->SetData(DATA_GM_FIRES, 0);
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest rfd fires [show|done|clear]");
            return false;
        }
        RazorfenDownsTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleRare(ChatHandler* handler, Optional<std::string> verb)
    {
        InstanceScript* instance = RazorfenDownsTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : "show";
        if (v == "present")
            instance->SetData(DATA_GM_RARE, DungeonKit::Roll::Present);
        else if (v == "absent")
            instance->SetData(DATA_GM_RARE, DungeonKit::Roll::Absent);
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest rfd rare [show|present|absent]");
            return false;
        }
        RazorfenDownsTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleHardMode(ChatHandler* handler, Optional<std::string> verb)
    {
        InstanceScript* instance = RazorfenDownsTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : "show";
        if (v == "arm" || v == "undo")
        {
            uint32 const value = v == "arm" ? 1 : 0;
            if (!GmLongColdAllowed(instance->instance->IsHeroic(), SlotState(instance, SLOT_AMNENNAR), value))
            {
                handler->SendErrorMessage("Refused: heroic only to arm, and never while Amnennar fights or once he "
                    "is DONE.");
                return false;
            }
            instance->SetData(DATA_GM_LONG_COLD, value);
        }
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest rfd hardmode [show|arm|undo]");
            return false;
        }
        RazorfenDownsTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleGo(ChatHandler* handler, std::string name)
    {
        if (!RazorfenDownsTest::RequireRfd(handler))
            return false;
        name = Lower(name);
        Player* gm = handler->GetPlayer();
        auto teleport = [&](Point3 const& at, char const* label)
        {
            gm->NearTeleportTo(at.x, at.y, at.z + 1.f, at.o);
            handler->PSendSysMessage("{}: ({:.1f}, {:.1f}, {:.1f})", label, at.x, at.y, at.z);
            return true;
        };
        if (name == "zonein")
            return teleport(kZoneIn, "zone-in");
        if (name == "entrance")
            return teleport(kEntranceNpcSpot, "the entrance quest giver's spot");
        if (name == "checkpoint")
            return teleport(kCheckpointCell6, "checkpoint CP-RFD");
        if (name == "gong")
            return teleport(Point3{ kGong.x - 5.f, kGong.y, kGong.z, 0.f }, "the gong");
        if (name == "web")
            return teleport(kWebFightSpot, "Tuten'kash's fight spot (the room west of the gong)");
        if (name == "brazier")
            return teleport(kBrazierSpot, "Belnistrasz's brazier (the idol room)");
        if (name == "malcin")
            return teleport(kMalcinSpot, "Malcin's spot (Mordresh's mound)");
        if (name == "landing1")
            return teleport(kLanding1, "the climb's first landing");
        if (name == "landing2")
            return teleport(kLanding2, "the climb's second landing (the Phylactery)");
        if (name == "exit")
            return teleport(kAmnennarExit, "Amnennar's room exit");
        if (name == "end")
            return teleport(kEndNpcSpot, "the end NPC's spot");
        if (name == kRagglesnoutKey)
            return teleport(kRagglesnoutLeash, "Ragglesnout's cave (the leash spot)");
        for (uint32 slot = 0; slot < kBossCount; ++slot)
        {
            if (name != kBossKeys[slot])
                continue;
            Point3 const& s = BossSpot(slot);
            Point3 const at{ s.x + 8.f * std::cos(s.o), s.y + 8.f * std::sin(s.o), s.z, s.o + 3.14159265f };
            return teleport(at, kBossKeys[slot]);
        }
        handler->SendErrorMessage("Usage: .dbtest rfd go <zonein|entrance|checkpoint|gong|web|brazier|malcin|landing1|"
            "landing2|exit|end|ragglesnout|a boss key (idol, tutenkash, mordresh, glutton, amnennar)>");
        return false;
    }

    bool HandleWhere(ChatHandler* handler)
    {
        if (!RazorfenDownsTest::RequireRfd(handler))
            return false;
        Player* gm = handler->GetPlayer();
        float const x = gm->GetPositionX();
        float const y = gm->GetPositionY();
        float const z = gm->GetPositionZ();
        bool any = false;
        for (uint32 slot = 0; slot < kBossCount; ++slot)
            if (ArenaFor(slot).Contains(Vec2{ x, y }, z))
            {
                handler->PSendSysMessage("inside: {}'s room", kBossNames[slot]);
                any = true;
            }
        if (RagglesnoutArena().Contains(Vec2{ x, y }, z))
        {
            handler->PSendSysMessage("inside: Ragglesnout's cave");
            any = true;
        }
        handler->PSendSysMessage("({:.1f}, {:.1f}, {:.1f}){}", x, y, z, any ? "" : ", in no boss room");
        return true;
    }

    bool HandleSlot(ChatHandler* handler, uint32 id, uint32 state)
    {
        InstanceScript* instance = RazorfenDownsTest::GmInstance(handler);
        if (!instance)
            return false;
        // TO_BE_DECIDED (5) is the loading state: a slot set to it skips the next change's save.
        if (id >= kBossCount || state >= TO_BE_DECIDED)
        {
            handler->SendErrorMessage("Usage: .dbtest rfd slot <0..{}> <0..4>", kBossCount - 1);
            return false;
        }
        instance->SetData(DATA_GM_SLOT, (id << 8) | state);
        handler->PSendSysMessage("slot {} {}: {}", id, kBossNames[id],
            DungeonTest::StateName(instance->GetBossState(id)));
        return true;
    }

    bool HandleReset(ChatHandler* handler)
    {
        InstanceScript* instance = RazorfenDownsTest::GmInstance(handler);
        if (!instance)
            return false;
        instance->SetData(DATA_GM_RESET, 1);
        handler->PSendSysMessage("reset: every slot NOT_STARTED, the gong back to 0, the fires cleared (back on the "
            "next load), The Long Cold's flag and the rare's kill flag cleared; the bosses respawned");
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
void AddSC_dungeon_bosses_rfd_commandscript()
{
    DungeonTest::DungeonShell shell;
    shell.command = kTestCommand;
    shell.mapId = kMapRazorfenDowns;
    shell.dungeonName = "Razorfen Downs";
    shell.bossNames.assign(kBossNames.begin(), kBossNames.end());
    shell.printState = [](ChatHandler* handler, InstanceScript const* instance)
    {
        RazorfenDownsTest::PrintRunState(handler, instance);
    };
    DungeonTest::RegisterDungeon(std::move(shell));
    RazorfenDownsTest::RegisterBoss("spawn", Single<HandleSpawn>());
    RazorfenDownsTest::RegisterBoss("gong", Single<HandleGong>());
    RazorfenDownsTest::RegisterBoss("fires", Single<HandleFires>());
    RazorfenDownsTest::RegisterBoss("rare", Single<HandleRare>());
    RazorfenDownsTest::RegisterBoss("hardmode", Single<HandleHardMode>());
    RazorfenDownsTest::RegisterBoss("go", Single<HandleGo>());
    RazorfenDownsTest::RegisterBoss("where", Single<HandleWhere>());
    RazorfenDownsTest::RegisterBoss("slot", Single<HandleSlot>());
    RazorfenDownsTest::RegisterBoss("reset", Single<HandleReset>());
}
