/*
 * mod-dungeon-bosses, Blackfathom Deeps: the `.dbtest bfd` command shell (BlackfathomDeepsTestCommand.h) and WP-S0's
 * own subcommands (handoff section 3.1, section 3.2):
 *
 *   .dbtest bfd spawn baron                 Baron's spawn respawned (slot 4 reopened first when DONE)
 *   .dbtest bfd fires [show|lit|unlit]      the Fires of Aku'mai: all four lit (the portal opens once no wave unit is
 *                                           left), or all unlit with the event and the portal closed
 *   .dbtest bfd hardmode [show|arm|clear]   The Void's flag (heroic only to arm; never while Aku'mai fights or once
 *                                           she is DONE); the Reliquary's real path is D8H's
 *   .dbtest bfd go <place>                  teleport: zonein, shaman, shrine, portal, stone, walkway, reliquary,
 *                                           altar, a boss key
 *   .dbtest bfd where                       the rooms of the GM's position
 *   .dbtest bfd slot <id> <state>           set a slot's state (0 NOT_STARTED, 1 IN_PROGRESS, 3 DONE ...), past the
 *                                           DONE-stays-DONE rule
 *   .dbtest bfd reset                       every slot NOT_STARTED, the fires, event, shrine, altar and flag cleared;
 *                                           the bosses respawned
 *   .dbtest bfd <boss key> <mechanic>       each boss WP's own table (the stubs: `info`)
 */

#include "BlackfathomDeepsTestCommand.h"
#include "BlackfathomDeepsShared.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "StringFormat.h"
#include <cctype>
#include <cmath>
#include <string>
#include <utility>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;

namespace
{
    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    char const* Lit(uint32 v)
    {
        return v == DungeonKit::State::Done ? "yes" : "no";
    }
}

namespace BlackfathomDeepsTest
{
    InstanceScript* GmInstance(ChatHandler* handler)
    {
        if (!RequireBfd(handler))
            return nullptr;
        InstanceScript* instance = handler->GetPlayer()->GetInstanceScript();
        if (!instance)
            handler->SendErrorMessage("No instance script on this map.");
        return instance;
    }

    void PrintRunState(ChatHandler* handler, InstanceScript const* instance)
    {
        handler->PSendSysMessage("fires lit: 1 {}, 2 {}, 3 {}, 4 {}; wave units alive {}; portal open {}",
            Lit(instance->GetData(DATA_FIRE_1)), Lit(instance->GetData(DATA_FIRE_2)),
            Lit(instance->GetData(DATA_FIRE_3)), Lit(instance->GetData(DATA_FIRE_4)),
            instance->GetData(DATA_REQUIRED_DEATHS), Lit(instance->GetData(DATA_AKUMAI_EVENT)));
        handler->PSendSysMessage("shrine usable {}; altar usable {}", Lit(instance->GetData(DATA_SHRINE)),
            Lit(instance->GetData(DATA_AKUMAI_DEAD)));
        handler->PSendSysMessage("The Void flag {} (Reliquary open {}, used {}, this pull {})",
            instance->GetData(DATA_VOID_ARMED), instance->GetData(DATA_RELIQUARY_OPEN),
            instance->GetData(DATA_RELIQUARY_USED), instance->GetData(DATA_VOID_PULL));
    }
}

namespace
{
    bool HandleSpawn(ChatHandler* handler, std::string what)
    {
        InstanceScript* instance = BlackfathomDeepsTest::GmInstance(handler);
        if (!instance)
            return false;
        if (Lower(what) != "baron")
        {
            handler->SendErrorMessage("Usage: .dbtest bfd spawn baron");
            return false;
        }
        instance->SetData(DATA_GM_SPAWN_BARON, 1);
        handler->PSendSysMessage("Baron Aquanis respawned (spawn {}); slot 4 {}", kBaronSpawnGuid,
            DungeonTest::StateName(instance->GetBossState(SLOT_BARON)));
        return true;
    }

    bool HandleFires(ChatHandler* handler, Optional<std::string> verb)
    {
        InstanceScript* instance = BlackfathomDeepsTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : "show";
        if (v == "lit")
            instance->SetData(DATA_GM_FIRES, 1);
        else if (v == "unlit")
            instance->SetData(DATA_GM_FIRES, 0);
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest bfd fires [show|lit|unlit]");
            return false;
        }
        BlackfathomDeepsTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleHardMode(ChatHandler* handler, Optional<std::string> verb)
    {
        InstanceScript* instance = BlackfathomDeepsTest::GmInstance(handler);
        if (!instance)
            return false;
        std::string const v = verb ? Lower(*verb) : "show";
        if (v == "arm" || v == "clear")
        {
            uint32 const value = v == "arm" ? 1 : 0;
            if (!GmVoidAllowed(instance->instance->IsHeroic(), SlotState(instance, SLOT_AKUMAI), value))
            {
                handler->SendErrorMessage("Refused: heroic only to arm, and never while Aku'mai fights or once she "
                    "is DONE.");
                return false;
            }
            instance->SetData(DATA_GM_VOID, value);
        }
        else if (v != "show")
        {
            handler->SendErrorMessage("Usage: .dbtest bfd hardmode [show|arm|clear]");
            return false;
        }
        BlackfathomDeepsTest::PrintRunState(handler, instance);
        return true;
    }

    bool HandleGo(ChatHandler* handler, std::string name)
    {
        if (!BlackfathomDeepsTest::RequireBfd(handler))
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
        if (name == "shaman")
            return teleport(kEntranceShamanSpot, "entrance shaman");
        if (name == "shrine")
            return teleport(kShrineOfGelihast, "Shrine of Gelihast");
        if (name == "portal")
            return teleport(Point3{ kPortalOfAkumai.x + 6.f, kPortalOfAkumai.y, kPortalOfAkumai.z, 3.14f },
                "Portal of Aku'Mai (hall side)");
        if (name == "stone")
            return teleport(kFathomStone, "Fathom Stone (the pool floor)");
        if (name == "walkway")
            return teleport(kFathomWalkway, "the walkway over the Fathom Stone");
        if (name == "reliquary")
            return teleport(kTwilightReliquary, "Twilight Reliquary");
        if (name == "altar")
            return teleport(kAltarOfTheDeeps, "Altar of the Deeps");
        for (uint32 slot = 0; slot < kBossCount; ++slot)
        {
            if (name != kBossKeys[slot])
                continue;
            // 8 yd in front of the spot, facing it.
            Point3 const& s = kBossSpots[slot];
            Point3 const at{ s.x + 8.f * std::cos(s.o), s.y + 8.f * std::sin(s.o), s.z, s.o + 3.14159265f };
            return teleport(at, kBossKeys[slot]);
        }
        handler->SendErrorMessage("Usage: .dbtest bfd go <zonein|shaman|shrine|portal|stone|walkway|reliquary|altar|"
            "a boss key (baron, ghamoora, sarevess, gelihast, lorgus, kelris, serrakis, akumai)>");
        return false;
    }

    bool HandleWhere(ChatHandler* handler)
    {
        if (!BlackfathomDeepsTest::RequireBfd(handler))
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
        handler->PSendSysMessage("({:.1f}, {:.1f}, {:.1f}){}; under the first pool's surface {}, under the Forgotten "
            "Pool's surface {}", x, y, z, any ? "" : ", in no boss room",
            BaronArena().Contains(Vec2{ x, y }, z) && z < kFirstPoolSurfaceZ ? 1 : 0,
            SerrakisArena().Contains(Vec2{ x, y }, z) && z < kForgottenPoolSurfaceZ ? 1 : 0);
        return true;
    }

    bool HandleSlot(ChatHandler* handler, uint32 id, uint32 state)
    {
        InstanceScript* instance = BlackfathomDeepsTest::GmInstance(handler);
        if (!instance)
            return false;
        // TO_BE_DECIDED (5) is the loading state: a slot set to it skips the next change's save.
        if (id >= kBossCount || state >= TO_BE_DECIDED)
        {
            handler->SendErrorMessage("Usage: .dbtest bfd slot <0..{}> <0..4>", kBossCount - 1);
            return false;
        }
        instance->SetData(DATA_GM_SLOT, (id << 8) | state);
        handler->PSendSysMessage("slot {} {}: {}", id, kBossNames[id],
            DungeonTest::StateName(instance->GetBossState(id)));
        return true;
    }

    bool HandleReset(ChatHandler* handler)
    {
        InstanceScript* instance = BlackfathomDeepsTest::GmInstance(handler);
        if (!instance)
            return false;
        instance->SetData(DATA_GM_RESET, 1);
        handler->PSendSysMessage("reset: every slot NOT_STARTED, the fires unlit, the portal closed, the shrine, the "
            "altar and The Void's flag cleared; the bosses respawned");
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
void AddSC_dungeon_bosses_bfd_commandscript()
{
    DungeonTest::DungeonShell shell;
    shell.command = kTestCommand;
    shell.mapId = kMapBlackfathomDeeps;
    shell.dungeonName = "Blackfathom Deeps";
    shell.bossNames.assign(kBossNames.begin(), kBossNames.end());
    shell.printState = [](ChatHandler* handler, InstanceScript const* instance)
    {
        BlackfathomDeepsTest::PrintRunState(handler, instance);
    };
    DungeonTest::RegisterDungeon(std::move(shell));
    BlackfathomDeepsTest::RegisterBoss("spawn", Single<HandleSpawn>());
    BlackfathomDeepsTest::RegisterBoss("fires", Single<HandleFires>());
    BlackfathomDeepsTest::RegisterBoss("hardmode", Single<HandleHardMode>());
    BlackfathomDeepsTest::RegisterBoss("go", Single<HandleGo>());
    BlackfathomDeepsTest::RegisterBoss("where", Single<HandleWhere>());
    BlackfathomDeepsTest::RegisterBoss("slot", Single<HandleSlot>());
    BlackfathomDeepsTest::RegisterBoss("reset", Single<HandleReset>());
}
