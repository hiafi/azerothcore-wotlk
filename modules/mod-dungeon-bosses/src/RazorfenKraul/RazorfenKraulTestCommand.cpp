/*
 * mod-dungeon-bosses, Razorfen Kraul: the `.dbtest kraul` command shell (RazorfenKraulTestCommand.h) and WP-S0's own
 * subcommands (handoff section 3.2 item 8):
 *
 *   .dbtest kraul spawn <halmgar|hunter|tainted>   a rare's roll set present (and him respawned if not DONE, the
 *                                                  `.dc test` force, rule 97); `tainted` respawns the Tainted Blood
 *                                                  (slot 8 not DONE)
 *   .dbtest kraul hardmode [show|arm|clear]        Our New Allies' flag (heroic only to arm; never while Charlga
 *                                                  fights or once she is DONE); the vial's real path is D8H's
 *   .dbtest kraul door open                        the ward door opened and Agathelos's walk started (his
 *                                                  SetData(1, 0), as the door's SmartAI sends it)
 *   .dbtest kraul willix [show|start|reset]        Willix's defense state (start: Running and Willix's AI told,
 *                                                  reset: Idle from any state)
 *   .dbtest kraul body                             the Stolen Body probe (s7 #10 A): the GM casts Clone Me! 45204
 *                                                  (triggered) on the selected creature, or on a summoned Stolen
 *                                                  Body (301882, D2's) in front of the GM for 60 s
 *   .dbtest kraul go <place>                       teleport: zonein, junction, door, ramp, goblin, willix, a boss key
 *   .dbtest kraul where                            the rooms of the GM's position
 *   .dbtest kraul slot <id> <state>                set a slot's state (0 NOT_STARTED, 1 IN_PROGRESS, 3 DONE ...),
 *                                                  past the DONE-stays-DONE rule
 *   .dbtest kraul reset                            every slot NOT_STARTED, the flag off, the walk Penned, Willix
 *                                                  Idle, the rolls kept; the stock bosses respawned (rares as rolled)
 *   .dbtest kraul <boss key> <mechanic>            each boss WP's own table (the stubs: `info`)
 */

#include "RazorfenKraulTestCommand.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "RazorfenKraulKit.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <cctype>
#include <cmath>
#include <string>
#include <utility>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;

namespace
{
    uint32 constexpr kSpellCloneMe = 45204;         // s7 #10 A: the caster's look on the target (GM-probed)
    uint32 constexpr kBodyProbeDespawnMs = 60000;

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
}

namespace RazorfenKraulTest
{
    InstanceScript* GmInstance(ChatHandler* handler)
    {
        if (!RequireKraul(handler))
            return nullptr;
        InstanceScript* instance = handler->GetPlayer()->GetInstanceScript();
        if (!instance)
            handler->SendErrorMessage("No instance script on this map.");
        return instance;
    }

    void PrintRunState(ChatHandler* handler, InstanceScript const* instance)
    {
        uint32 const walk = instance->GetData(DATA_AGATHELOS_WALK);
        uint32 const willix = instance->GetData(DATA_WILLIX_DEFENSE);
        handler->PSendSysMessage("rolls: Halmgar {}, Blind Hunter {}", RollName(instance->GetData(DATA_HALMGAR_ROLL)),
            RollName(instance->GetData(DATA_HUNTER_ROLL)));
        handler->PSendSysMessage("hard mode flag {} (arm allowed {}, vial used {}, this pull {}, killed {})",
            instance->GetData(DATA_HARD_MODE), instance->GetData(DATA_HARD_MODE_ARM),
            instance->GetData(DATA_VIAL_USED), instance->GetData(DATA_HARD_MODE_PULL),
            instance->GetData(DATA_HARD_MODE_KILLED));
        handler->PSendSysMessage("Agathelos walk {}; Willix defense {}; end goblin present {}",
            walk < kAgathelosWalkCount ? kAgathelosWalkNames[walk] : "?",
            willix < kWillixStateCount ? kWillixStateNames[willix] : "?", instance->GetData(DATA_END_GOBLIN_PRESENT));
    }
}

namespace
{
    bool HandleSpawn(ChatHandler* handler, std::string what)
    {
        InstanceScript* instance = RazorfenKraulTest::GmInstance(handler);
        if (!instance)
            return false;
        what = Lower(what);
        uint32 slot = kBossCount;
        if (what == "halmgar")
            slot = BOSS_HALMGAR;
        else if (what == "hunter")
            slot = BOSS_BLIND_HUNTER;
        else if (what == "tainted")
            slot = BOSS_TAINTED_BLOOD;
        if (slot == kBossCount)
        {
            handler->SendErrorMessage("Usage: .dbtest kraul spawn <halmgar|hunter|tainted>");
            return false;
        }
        instance->SetData(DATA_GM_RARE, (slot << 8) | DungeonKit::Roll::Present);
        handler->PSendSysMessage("{}: {}{}", kBossNames[slot], IsRareSlot(slot) ? "roll present; " : "respawned; ",
            DungeonTest::StateName(instance->GetBossState(slot)));
        return true;
    }

    bool HandleHardMode(ChatHandler* handler, Optional<std::string> verb)
    {
        InstanceScript* instance = RazorfenKraulTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : "show";
        if (v == "arm" || v == "clear")
        {
            uint32 const value = v == "arm" ? 1 : 0;
            if (!GmHardModeAllowed(instance->instance->IsHeroic(), SlotState(instance, BOSS_CHARLGA), value))
            {
                handler->SendErrorMessage("Refused: heroic only to arm, and never while Charlga fights or once she is "
                    "DONE.");
                return false;
            }
            instance->SetData(DATA_GM_HARD_MODE, value);
        }
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest kraul hardmode [show|arm|clear]");
            return false;
        }
        RazorfenKraulTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleDoor(ChatHandler* handler, std::string verb)
    {
        InstanceScript* instance = RazorfenKraulTest::GmInstance(handler);
        if (!instance)
            return false;
        if (Lower(verb) != "open")
        {
            handler->SendErrorMessage("Usage: .dbtest kraul door open");
            return false;
        }
        instance->SetData(DATA_GM_DOOR, 1);
        uint32 const walk = instance->GetData(DATA_AGATHELOS_WALK);
        handler->PSendSysMessage("ward door opened; Agathelos walk {}",
            walk < kAgathelosWalkCount ? kAgathelosWalkNames[walk] : "?");
        return true;
    }

    bool HandleWillix(ChatHandler* handler, Optional<std::string> verb)
    {
        InstanceScript* instance = RazorfenKraulTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : "show";
        if (v == "start")
            instance->SetData(DATA_GM_WILLIX, WILLIX_RUNNING);
        else if (v == "reset")
            instance->SetData(DATA_GM_WILLIX, WILLIX_IDLE);
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest kraul willix [show|start|reset]");
            return false;
        }
        uint32 const state = instance->GetData(DATA_WILLIX_DEFENSE);
        handler->PSendSysMessage("Willix's defense: {}", state < kWillixStateCount ? kWillixStateNames[state] : "?");
        return true;
    }

    bool HandleBody(ChatHandler* handler)
    {
        if (!RazorfenKraulTest::RequireKraul(handler))
            return false;
        Player* gm = handler->GetPlayer();
        Creature* body = handler->getSelectedCreature();
        bool summoned = false;
        if (!body)
        {
            if (!sObjectMgr->GetCreatureTemplate(NPC_STOLEN_BODY))
            {
                handler->SendErrorMessage("No Stolen Body template ({}) yet: select a creature to probe on.",
                    uint32(NPC_STOLEN_BODY));
                return false;
            }
            Position at = gm->GetPosition();
            at.m_positionX += 4.f * std::cos(gm->GetOrientation());
            at.m_positionY += 4.f * std::sin(gm->GetOrientation());
            at.SetOrientation(gm->GetOrientation() + float(M_PI));
            body = gm->SummonCreature(NPC_STOLEN_BODY, at, TEMPSUMMON_TIMED_DESPAWN, kBodyProbeDespawnMs);
            summoned = body != nullptr;
            if (!body)
            {
                handler->SendErrorMessage("The Stolen Body summon failed.");
                return false;
            }
        }
        SpellCastResult const result = gm->CastSpell(body, kSpellCloneMe, true);
        DungeonKit::LogMechanic(kLogDungeon, "jargba", "body-probe", Acore::StringFormat("target={} entry={} "
            "summoned={} result={}", body->GetName(), body->GetEntry(), summoned ? 1 : 0, uint32(result)));
        handler->PSendSysMessage("Clone Me! {} on {} ({}): result {} (0 is OK); look at it", kSpellCloneMe,
            body->GetName(), body->GetEntry(), uint32(result));
        return true;
    }

    bool HandleGo(ChatHandler* handler, std::string name)
    {
        if (!RazorfenKraulTest::RequireKraul(handler))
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
        if (name == "junction")
            return teleport(kTrunkJunction, "trunk junction");
        if (name == "door")
        {
            Point3 const hallSide{ kWardDoor.x + 6.f, kWardDoor.y - 6.f, kWardDoor.z, 2.36f };
            return teleport(hallSide, "ward door (hall side)");
        }
        if (name == "ramp")
            return teleport(kCharlgaRampFoot, "Charlga's ramp foot");
        if (name == "goblin")
            return teleport(kEndGoblinSpot, "end goblin");
        if (name == "willix")
            return teleport(kWillixSpot, "Willix");
        for (uint32 slot = 0; slot < BOSS_OUR_NEW_ALLIES; ++slot)
        {
            if (name != kBossKeys[slot])
                continue;
            // 8 yd in front of his spot, facing him.
            Point3 const& s = kBossSpots[slot];
            Point3 const at{ s.x + 8.f * std::cos(s.o), s.y + 8.f * std::sin(s.o), s.z, s.o + 3.14159265f };
            return teleport(at, kBossKeys[slot]);
        }
        handler->SendErrorMessage("Usage: .dbtest kraul go <zonein|junction|door|ramp|goblin|willix|a boss key "
            "(roogug ... tainted)>");
        return false;
    }

    bool HandleWhere(ChatHandler* handler)
    {
        if (!RazorfenKraulTest::RequireKraul(handler))
            return false;
        Player* gm = handler->GetPlayer();
        float const x = gm->GetPositionX();
        float const y = gm->GetPositionY();
        float const z = gm->GetPositionZ();
        bool any = false;
        for (uint32 slot = 0; slot < BOSS_OUR_NEW_ALLIES; ++slot)
            if (ArenaFor(slot).Contains(Vec2{ x, y }, z))
            {
                handler->PSendSysMessage("inside: {}'s room", kBossNames[slot]);
                any = true;
            }
        bool const pen = AgathelosPenRegion().Contains(Vec2{ x, y }, z);
        bool const willix = WillixArena().Contains(Vec2{ x, y }, z);
        bool const platform = CharlgaPlatformRegion().Contains(Vec2{ x, y }, z);
        handler->PSendSysMessage("({:.1f}, {:.1f}, {:.1f}){}; Agathelos's pen {}, Charlga's platform {}, Willix's cave "
            "{}", x, y, z, any ? "" : ", in no boss room", pen ? 1 : 0, platform ? 1 : 0, willix ? 1 : 0);
        return true;
    }

    bool HandleSlot(ChatHandler* handler, uint32 id, uint32 state)
    {
        InstanceScript* instance = RazorfenKraulTest::GmInstance(handler);
        if (!instance)
            return false;
        // TO_BE_DECIDED (5) is the loading state: a slot set to it skips the next change's save.
        if (id >= kBossCount || state >= TO_BE_DECIDED)
        {
            handler->SendErrorMessage("Usage: .dbtest kraul slot <0..{}> <0..4>", kBossCount - 1);
            return false;
        }
        instance->SetData(DATA_GM_SLOT, (id << 8) | state);
        handler->PSendSysMessage("slot {} {}: {}", id, kBossNames[id],
            DungeonTest::StateName(instance->GetBossState(id)));
        return true;
    }

    bool HandleReset(ChatHandler* handler)
    {
        InstanceScript* instance = RazorfenKraulTest::GmInstance(handler);
        if (!instance)
            return false;
        instance->SetData(DATA_GM_RESET, 1);
        handler->PSendSysMessage("reset: every slot NOT_STARTED, the flag off, the walk penned, Willix idle, the "
            "rolls kept; the stock bosses respawned (the rares as rolled)");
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
void AddSC_dungeon_bosses_kraul_commandscript()
{
    DungeonTest::DungeonShell shell;
    shell.command = kTestCommand;
    shell.mapId = kMapRazorfenKraul;
    shell.dungeonName = "Razorfen Kraul";
    shell.bossNames.assign(kBossNames.begin(), kBossNames.end());
    shell.printState = [](ChatHandler* handler, InstanceScript const* instance)
    {
        RazorfenKraulTest::PrintRunState(handler, instance);
    };
    DungeonTest::RegisterDungeon(std::move(shell));
    RazorfenKraulTest::RegisterBoss("spawn", Single<HandleSpawn>());
    RazorfenKraulTest::RegisterBoss("hardmode", Single<HandleHardMode>());
    RazorfenKraulTest::RegisterBoss("door", Single<HandleDoor>());
    RazorfenKraulTest::RegisterBoss("willix", Single<HandleWillix>());
    RazorfenKraulTest::RegisterBoss("body", Single<HandleBody>());
    RazorfenKraulTest::RegisterBoss("go", Single<HandleGo>());
    RazorfenKraulTest::RegisterBoss("where", Single<HandleWhere>());
    RazorfenKraulTest::RegisterBoss("slot", Single<HandleSlot>());
    RazorfenKraulTest::RegisterBoss("reset", Single<HandleReset>());
}
