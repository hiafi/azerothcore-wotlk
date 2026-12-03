/*
 * mod-dungeon-bosses, T1 world bosses: the `.wbtest` GM command (WorldBossesTestCommand.h; HANDOFF section 3.2 item
 * 12, section 7 #13 A and #14 A). The subcommands and their arguments are listed in the header.
 */

#include "WorldBossesTestCommand.h"
#include "Chat.h"
#include "CommandScript.h"
#include "Creature.h"
#include "LeashMechanics.h"
#include "Log.h"
#include "Map.h"
#include "Player.h"
#include "TemporarySummon.h"
#include "WorldBossKit.h"
#include "WorldBossesRework.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using WorldBossKit::OpenWorldBossAI;
using WorldBossesRework::WorldBossInfo;

namespace
{
    struct RegisteredMechanics
    {
        char const* bossKey;
        ChatCommandTable const* subcommands;
    };

    std::vector<RegisteredMechanics>& MechTables()
    {
        static std::vector<RegisteredMechanics> mechanics;
        return mechanics;
    }

    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    // The selected world boss (of `entry`, 0: either), else the nearest within kTestFindYd: living only with `alive`,
    // else living or dead (FindNearestCreature's flag picks one state, so both are searched; review R-1 m1). nullptr
    // when none. Quiet.
    Creature* LookupBoss(ChatHandler* handler, uint32 entry, bool alive)
    {
        Player* gm = handler->GetPlayer();
        if (!gm)
            return nullptr;
        if (Creature* selected = handler->getSelectedCreature())
            if (WorldBossKit::AIOf(selected) && (!entry || selected->GetEntry() == entry)
                && (!alive || selected->IsAlive()))
                return selected;
        Creature* best = nullptr;
        for (WorldBossInfo const& boss : WorldBossesRework::kBosses)
        {
            if (entry && boss.entry != entry)
                continue;
            for (bool const living : { true, false })
            {
                if (alive && !living)
                    continue;
                Creature* c = gm->FindNearestCreature(boss.entry, WorldBossesRework::kTestFindYd, living);
                if (c && WorldBossKit::AIOf(c) && (!best || gm->GetExactDist(c) < gm->GetExactDist(best)))
                    best = c;
            }
        }
        return best;
    }

    std::string PosText(Position const& p)
    {
        return Acore::StringFormat("({:.1f}, {:.1f}, {:.1f})", p.GetPositionX(), p.GetPositionY(), p.GetPositionZ());
    }

    WorldBossInfo const* BossArg(ChatHandler* handler, std::string const& key, char const* usage)
    {
        WorldBossInfo const* boss = WorldBossesRework::BossByKey(key);
        if (!boss)
            handler->SendErrorMessage(usage);
        return boss;
    }

    bool HandleSpawn(ChatHandler* handler, std::string key, Optional<std::string> where)
    {
        char constexpr usage[] = "Usage: .wbtest spawn <azuregos|kazzak> [here|spot|patrol]";
        WorldBossInfo const* boss = BossArg(handler, key, usage);
        if (!boss)
            return false;
        Player* gm = handler->GetPlayer();
        if (gm->GetMapId() != boss->map)
        {
            handler->SendErrorMessage("{} lives on map {}: `.wbtest go {}` first.", boss->name, boss->map, boss->key);
            return false;
        }
        std::string const mode = Lower(where.value_or("here"));
        WorldBossKit::SummonOptions opt;
        opt.idleDespawnMs = WorldBossesRework::kTestIdleDespawnMs;
        Position at;
        if (mode == "here")
            at = gm->GetPosition();
        else if (mode == "spot" || mode == Lower(boss->testSpotName))
            at = WorldBossKit::TestSpot(*boss, gm->GetMap());
        else if (mode == "patrol")
        {
            at = WorldBossKit::PatrolStart(*boss);
            opt.patrol = true;
        }
        else
        {
            handler->SendErrorMessage(usage);
            return false;
        }
        if (Creature* other = gm->FindNearestCreature(boss->entry, WorldBossesRework::kTestFindYd))
        {
            handler->SendErrorMessage("A living {} ({}) is within {:.0f} yd: select it and `.wbtest despawn` first.",
                boss->name, other->GetGUID().ToString(), WorldBossesRework::kTestFindYd);
            return false;
        }
        Creature* summon = WorldBossKit::SummonBoss(gm->GetMap(), *boss, at, opt);
        if (!summon)
        {
            handler->SendErrorMessage("The summon failed (see the server log: is {} bound to entry {}?).",
                boss->scriptName, boss->entry);
            return false;
        }
        handler->PSendSysMessage("Summoned {} {} at {}{}; the corpse stays lootable {} s, and it despawns after {} min "
            "idle out of combat. `.wbtest pull` to start.", boss->name, summon->GetGUID().ToString(), PosText(at),
            opt.patrol ? ", walking the stock path" : "", WorldBossesRework::kTestCorpseMs / 1000,
            WorldBossesRework::kTestIdleDespawnMs / 60000);
        return true;
    }

    bool HandleGo(ChatHandler* handler, std::string key, Optional<std::string> what)
    {
        char constexpr usage[] = "Usage: .wbtest go <azuregos|kazzak|a2|k2> [spot|spawn|patrol]";
        WorldBossInfo const* boss = BossArg(handler, key, usage);
        if (!boss)
            return false;
        Player* gm = handler->GetPlayer();
        std::string const mode = Lower(what.value_or("spot"));
        Position p;
        if (mode == "spot")
            p = WorldBossKit::TestSpot(*boss, gm->GetMapId() == boss->map ? gm->GetMap() : nullptr);
        else if (mode == "spawn")
            p = Position(boss->spawn.x, boss->spawn.y, boss->spawn.z, boss->spawn.o);
        else if (mode == "patrol")
            p = WorldBossKit::PatrolStart(*boss);
        else
        {
            handler->SendErrorMessage(usage);
            return false;
        }
        // 1.5 yd above the point: the spots' z is a navmesh estimate.
        gm->TeleportTo(boss->map, p.GetPositionX(), p.GetPositionY(), p.GetPositionZ() + 1.5f, p.GetOrientation());
        handler->PSendSysMessage("{} {} {}: map {} {}", boss->name, mode, mode == "spot" ? boss->testSpotName : "",
            boss->map, PosText(p));
        return true;
    }

    bool HandlePull(ChatHandler* handler)
    {
        OpenWorldBossAI* ai = WorldBossTest::FindBossAI(handler);
        if (!ai)
            return false;
        if (ai->InFight())
        {
            handler->SendErrorMessage("{} is already fighting.", ai->Info().name);
            return false;
        }
        ai->PullNow();
        if (ai->InFight())
            handler->PSendSysMessage("{} pulled.", ai->Info().name);
        else
            handler->SendErrorMessage("{} found no living non-GM player within {:.0f} yd (`.gm off` to be the target).",
                ai->Info().name, WorldBossesRework::kPullSearchYd);
        return ai->InFight();
    }

    bool HandleCount(ChatHandler* handler, uint32 floor)
    {
        OpenWorldBossAI* ai = WorldBossTest::FindBossAI(handler);
        if (!ai)
            return false;
        ai->SetTestCountFloor(floor);
        handler->PSendSysMessage("{}: count floor {}{}; held {} (clamped {}), max health {}.", ai->Info().name, floor,
            ai->InFight() ? "" : " for the next pull", ai->Count().Held(), ai->Count().Clamped(),
            ai->InFight() ? ai->Count().Health(ai->PerPlayerHealth()) : 0);
        return true;
    }

    bool HandleHealth(ChatHandler* handler, uint32 pct)
    {
        OpenWorldBossAI* ai = WorldBossTest::FindBossAI(handler);
        if (!ai)
            return false;
        if (!ai->SetTestHealthPct(pct))
        {
            handler->SendErrorMessage("Usage: .wbtest health <{}..{}> (100 removes the scale)",
                WorldBossKit::kMinTestHealthPct, WorldBossKit::kMaxTestHealthPct);
            return false;
        }
        handler->PSendSysMessage("{}: test health {}%{} ({} per player).", ai->Info().name, pct,
            ai->InFight() ? "" : " for the next pull", ai->PerPlayerHealth());
        return true;
    }

    bool HandleClock(ChatHandler* handler, uint32 seconds)
    {
        OpenWorldBossAI* ai = WorldBossTest::FindBossAI(handler);
        if (!ai)
            return false;
        if (!ai->SetTestClock(seconds))
        {
            handler->SendErrorMessage("{} has no fight clock (or it is not running).", ai->Info().name);
            return false;
        }
        handler->PSendSysMessage("{}: clock set to {} s left.", ai->Info().name, seconds);
        return true;
    }

    // `.wbtest force [off]`: opens (or closes) the window in which pull, count, health, clock and mech may act on the
    // real spawn row (review R-1 M1). The mech handlers live in the boss files and take no argument (a trailing
    // `force` would fail the parser's whole-string rule), so the window sits on the boss instead.
    bool HandleForce(ChatHandler* handler, Optional<std::string> off)
    {
        if (off && Lower(*off) != "off")
        {
            handler->SendErrorMessage("Usage: .wbtest force [off]");
            return false;
        }
        Creature* boss = WorldBossTest::FindBoss(handler);
        OpenWorldBossAI* ai = WorldBossKit::AIOf(boss);
        if (!ai)
            return false;
        if (boss->IsSummon())
        {
            handler->SendSysMessage("A `.wbtest` summon needs no force window.");
            return true;
        }
        uint32 const ms = off ? 0 : WorldBossesRework::kTestForceMs;
        ai->AllowTestOnSpawnRow(ms);
        Player* gm = handler->GetPlayer();
        LOG_WARN("module.dungeonbosses", "world-bosses {}: GM {} {} the .wbtest force window on the real spawn row {}",
            ai->Info().key, gm ? gm->GetName() : "?", ms ? "opened" : "closed", boss->GetGUID().ToString());
        if (ms)
            handler->PSendSysMessage("{} {} is the REAL spawn row: pull, count, health, clock and mech act on it for "
                "{} min (`.wbtest force off` to close). Knobs left armed lapse when the window closes.",
                ai->Info().name, boss->GetGUID().ToString(), ms / 60000);
        else
            handler->PSendSysMessage("{}: force window closed.", ai->Info().name);
        return true;
    }

    bool HandleState(ChatHandler* handler)
    {
        std::vector<std::string> const fights = WorldBossKit::DescribeFights();
        if (fights.empty())
            handler->SendSysMessage("No live world boss fight.");
        for (std::string const& line : fights)
            handler->SendSysMessage(line);

        Creature* boss = LookupBoss(handler, 0, false);
        OpenWorldBossAI* ai = WorldBossKit::AIOf(boss);
        if (!ai)
        {
            handler->SendSysMessage("No world boss selected or within 200 yd.");
            return true;
        }
        Position const anchor = ai->PullAnchor();
        handler->PSendSysMessage("{} {} ({}): {}, {}; pulls {}, last end {}", ai->Info().name,
            boss->GetGUID().ToString(), boss->IsSummon() ? "summon" : "spawn row", boss->IsAlive() ? "alive" : "dead",
            ai->InFight() ? "fighting" : "idle", ai->PullCount(),
            ai->LastEnd() ? WorldBossKit::FightEndName(*ai->LastEnd()) : "none");
        handler->PSendSysMessage("count: held {} (reads {}, floor {}), clamped {}; 1 per 5 = {}, 1 per 10 = {}, "
            "loot {}",
            ai->Count().Held(), ai->Count().Raw(), ai->Count().Floor(), ai->Count().Clamped(), ai->Targets(5),
            ai->Targets(10), ai->Count().Loot());
        handler->PSendSysMessage("health {} / {} ({:.1f}%), per player {} (scale {}%{}), fight time {} s",
            boss->GetHealth(), boss->GetMaxHealth(), boss->GetHealthPct(), ai->PerPlayerHealth(),
            ai->Knobs().healthPct, ai->InFight() ? "" : ", armed for the next pull", ai->FightMs() / 1000);
        float lx = 0.f, ly = 0.f, lz = 0.f, lr = 0.f;
        bool const leash = LeashMechanics::Resolve(boss, lx, ly, lz, lr);
        handler->PSendSysMessage("anchor {} ({:.1f} yd away); leash {}", PosText(anchor),
            boss->GetExactDist2d(anchor.GetPositionX(), anchor.GetPositionY()),
            leash ? Acore::StringFormat("{:.0f} yd from ({:.1f}, {:.1f})", lr, lx, ly) : std::string("stock"));
        handler->PSendSysMessage("lockout mark {} effect {}, loot list {}, deaths {}", ai->Spec().lockoutMark,
            ai->Spec().lockoutEffect, ai->Spec().lootListRef, ai->FightDeaths());
        if (boss->IsSummon())
            handler->PSendSysMessage("summon: idle {} s of {} s before it despawns (0 of 0: never)",
                ai->Idle().idleMs / 1000, ai->Idle().limitMs / 1000);
        else
            handler->PSendSysMessage("spawn row: `.wbtest force` window {} s left", ai->TestForceLeftMs() / 1000);
        ai->PrintTestState(handler);
        return true;
    }

    bool HandleGround(ChatHandler* handler, Optional<float> radius)
    {
        Creature* boss = WorldBossTest::FindBoss(handler);
        if (!boss)
            return false;
        float const r = std::clamp(radius.value_or(25.f), 1.f, 60.f);
        handler->PSendSysMessage("{} at {}: the ground rule {:.0f} yd out, each bearing alone:", boss->GetName(),
            PosText(boss->GetPosition()), r);
        // One cell per 45 degrees (a rule with one bearing: no stepping), so every verdict shows.
        WorldBossKit::GroundRule one;
        one.bearings = 1;
        for (uint32 i = 0; i < 8; ++i)
        {
            float const b = WorldBossKit::kPi * float(i) / 4.f;
            Position const at(boss->GetPositionX() + r * std::cos(b), boss->GetPositionY() + r * std::sin(b),
                boss->GetPositionZ());
            std::vector<std::pair<float, WorldBossKit::GroundVerdict>> single;
            WorldBossKit::RingSpot(boss, r, b, one, nullptr, &single);
            handler->PSendSysMessage("  {:3.0f} deg {}: {}", b * 180.f / WorldBossKit::kPi, PosText(at),
                single.empty() ? "?" : WorldBossKit::GroundVerdictName(single.front().second));
        }
        // What a boss gets when it asks for bearing 0 (the stepping rule).
        std::optional<Position> const pick = WorldBossKit::RingSpot(boss, r, 0.f);
        handler->PSendSysMessage("  asked bearing 0, picked: {}", pick ? PosText(*pick) : std::string("none"));
        std::optional<Position> const ring = WorldBossKit::AnnulusSpot(boss, 3.f, 8.f);
        handler->PSendSysMessage("  a 3-8 yd ring spot: {}", ring ? PosText(*ring) : std::string("none"));
        return true;
    }

    bool HandleDespawn(ChatHandler* handler)
    {
        Creature* boss = WorldBossTest::FindBoss(handler, 0, false);
        if (!boss)
            return false;
        TempSummon* summon = boss->ToTempSummon();
        if (!summon)
        {
            handler->SendErrorMessage("{} is a spawn row, not a `.wbtest` summon: use the .npc commands.",
                boss->GetName());
            return false;
        }
        if (OpenWorldBossAI* ai = WorldBossKit::AIOf(boss))
        {
            ai->MarkGmEnd();
            ai->EndFightNow(WorldBossKit::FightEnd::Gm);
        }
        handler->PSendSysMessage("{} {} unsummoned.", boss->GetName(), boss->GetGUID().ToString());
        summon->UnSummon();
        return true;
    }

    class world_bosses_test_commandscript : public CommandScript
    {
    public:
        world_bosses_test_commandscript() : CommandScript("world_bosses_test_commandscript") { }

        ChatCommandTable GetCommands() const override
        {
            // Built once, after every boss file registered its table (the command map loads after the scripts).
            static ChatCommandTable const mech = []
            {
                ChatCommandTable table;
                for (RegisteredMechanics const& m : MechTables())
                    table.emplace_back(m.bossKey, *m.subcommands);
                return table;
            }();
            static ChatCommandTable const commands =
            {
                { "spawn",   HandleSpawn,   SEC_GAMEMASTER, Console::No },
                { "go",      HandleGo,      SEC_GAMEMASTER, Console::No },
                { "pull",    HandlePull,    SEC_GAMEMASTER, Console::No },
                { "count",   HandleCount,   SEC_GAMEMASTER, Console::No },
                { "health",  HandleHealth,  SEC_GAMEMASTER, Console::No },
                { "clock",   HandleClock,   SEC_GAMEMASTER, Console::No },
                { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
                { "ground",  HandleGround,  SEC_GAMEMASTER, Console::No },
                { "despawn", HandleDespawn, SEC_GAMEMASTER, Console::No },
                { "force",   HandleForce,   SEC_GAMEMASTER, Console::No },
                { "mech",    mech },
            };
            static ChatCommandTable const root =
            {
                { WorldBossesRework::kTestCommand, commands },
            };
            return root;
        }
    };
}

namespace WorldBossTest
{
    void RegisterMechanics(char const* bossKey, ChatCommandTable const& subcommands)
    {
        std::vector<RegisteredMechanics>& mechanics = MechTables();
        bool const taken = std::any_of(mechanics.begin(), mechanics.end(), [bossKey](RegisteredMechanics const& m)
        {
            return std::strcmp(m.bossKey, bossKey) == 0;
        });
        if (taken)
        {
            LOG_ERROR("module.dungeonbosses", ".wbtest mech {} registered twice; ignored", bossKey);
            return;
        }
        mechanics.push_back({ bossKey, &subcommands });
    }

    Creature* FindBoss(ChatHandler* handler, uint32 entry, bool alive)
    {
        Creature* boss = LookupBoss(handler, entry, alive);
        if (!boss)
            handler->SendErrorMessage("No {}world boss selected or within {:.0f} yd.", alive ? "living " : "",
                WorldBossesRework::kTestFindYd);
        return boss;
    }

    WorldBossKit::OpenWorldBossAI* FindBossAI(ChatHandler* handler, uint32 entry, bool alive)
    {
        Creature* boss = FindBoss(handler, entry, alive);
        OpenWorldBossAI* ai = WorldBossKit::AIOf(boss);
        if (ai && !ai->TestActionAllowed())
        {
            handler->SendErrorMessage("{} {} is the real spawn row, not a `.wbtest` summon: refused. `.wbtest force` "
                "first to act on it anyway (logged).", ai->Info().name, boss->GetGUID().ToString());
            return nullptr;
        }
        return ai;
    }
}

void AddSC_world_bosses_test_commandscript()
{
    new world_bosses_test_commandscript();
}
