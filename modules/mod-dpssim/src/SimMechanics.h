/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef MODULE_DPSSIM_SIMMECHANICS_H
#define MODULE_DPSSIM_SIMMECHANICS_H

#include "Define.h"
#include "Position.h"
#include "SimBossMechanics.h"
#include <map>
#include <string>
#include <utility>
#include <vector>

// The mechanics sim's types (plan .agents/plans/dungeon-mechanics/dungeon-mechanics.STAGE-M4-HANDOFF.md, section 3.4):
// a group of real bots (1 tank, 1 healer, 3 DPS by default) fights a boss stand-in while mod-boss-mechanics runs a
// drill program on it; every bot reports its damage, the failures the module's global failure sink saw for it, and
// the module's own counters. The paired baseline is the same run with the program `none`. Pure types: the scenario is
// SimMechanicsScenario.h, the batch SimDaemon.cpp, the report SimReport.cpp.
namespace SimMechanics
{
    enum class Role : uint8
    {
        Tank,
        Healer,
        Dps
    };

    // "tank" / "healer" / "dps"
    char const* RoleName(Role role);
    // Case-insensitive "tank" / "healer" (or "heal") / "dps"; false for anything else
    bool ParseRole(std::string const& text, Role& out);

    // The default per-iteration programs of a mechanics run (DpsSim.MechanicsPrograms). Iteration i runs entry
    // i % count, so a 5-iteration batch covers every kind once inside 120 s each: Frontal, Spread, Bait, RunOut and
    // Stack; the cookie cones, puddles and run-outs plus a short barrage; soaks and a random minefield; Alexei's rules
    // (one cycle is 156 s, so a 120 s fight sees the first ten slots: hold still, stack, spread, out of bounds, line
    // up, desks and four heroic pairs); a long barrage, a lane set and a U minefield. The program grammar is
    // mod-boss-mechanics' Drill::ParseProgram (MechanicDrillPlan.h). The M5 boss descriptor is a separate slice, not in
    // this rotation: MECHSIM_PROGRAMS="descriptor:2" (tools/mechanics_sweep.py run --descriptor).
    constexpr char const* DEFAULT_PROGRAMS =
        "smite,fenrus,ras; cookie,barrage:15; soaks,minefield:30; alexei; barrage:60,lanes:3,uminefield:20";

    // The baseline program: the encounter and its scope exist (so every bot has the strategy, as in the paired run)
    // but nothing fires
    constexpr char const* BASELINE_PROGRAM = "none";

    // Group sizes the mode accepts (DpsSim.MechanicsGroup)
    constexpr uint32 MIN_GROUP = 2;
    constexpr uint32 MAX_GROUP = 40;
    constexpr uint32 DEFAULT_GROUP = 5;

    // The failure log of one iteration is capped (a 20-bot barrage can post thousands of hits)
    constexpr size_t MAX_FAILURE_LOG = 2000;

    // One member of the group, built from a profile (SimProfile.h). Index order is the group order: the tanks first,
    // then the healers, then the DPS; the member under test sits in its role's first slot.
    struct MemberSpec
    {
        std::string Profile;    // the profile's file name without ".conf"
        Role MemberRole = Role::Dps;
        bool UnderTest = false;
        uint8 Race = 0;
        uint8 Class = 0;
        // Classless Hero HC10: a Hero bot with Class as its profile class (SimActor::Config::HeroProfileClass)
        bool Hero = false;
        std::string Talents;
        bool Glyphs = true;
        std::vector<uint32> GearItemIds;
        int32 SpellPower = 0;
        std::map<uint8, int32> CombatRatings;
        std::map<uint8, float> Stats;
        int32 AttackPower = 0;
        uint32 PetCreatureEntry = 0;
        uint32 PrePullBuffMs = 15000;
    };

    // One logged failure (iteration-relative time; member -1 = a group failure such as MissedSoak)
    struct FailureRecord
    {
        uint32 AtMs = 0;
        int32 Member = -1;
        std::string Type;
        std::string Kind;
        uint32 Tag = 0;
        uint32 MechanicId = 0;
        uint32 Damage = 0;
    };

    // "<Kind>/<tag>", the key failures are counted under (tags are per drill, so the kind keeps them apart)
    std::string FailureKey(std::string const& kind, uint32 tag);

    // One member's iteration
    struct MemberResult
    {
        uint32 Index = 0;
        std::string Profile;
        Role MemberRole = Role::Dps;
        bool UnderTest = false;
        uint8 Race = 0;
        uint8 Class = 0;
        uint8 SpecTab = 0;
        // The bot has the "boss mechanics" strategy after the program started (Sim::ReconcileBot)
        bool StrategyInstalled = false;
        // The strategies the bot ran with, and the follow-type ones the scenario removed (SimMechanicsScenario)
        std::string Strategies;
        std::vector<std::string> Stripped;
        // Damage to the boss stand-in (the member's pet included) and its DPS over the full duration
        uint64 Damage = 0;
        double Dps = 0.0;
        // Healing by the member and its pets: effective heals, overheal and absorbed damage (shields), to any group
        // member; Hps = (HealEffective + HealAbsorb) / duration (the heal mode's headline), over the full duration
        uint64 HealEffective = 0;
        uint64 HealOverheal = 0;
        uint64 HealAbsorb = 0;
        double Hps = 0.0;
        // Deliberate casts (not triggered)
        uint32 Casts = 0;
        // Failures by type, then by FailureKey(); FailureTotal is their sum; Hits and HitDamage the Hit failures
        std::map<std::string, std::map<std::string, uint32>> Failures;
        uint32 FailureTotal = 0;
        uint32 Hits = 0;
        uint64 HitDamage = 0;
        // Sim-side movement: steps in which the member moved more than 0.1 yd, and the path length
        uint32 MovingMs = 0;
        float DistanceYd = 0.0f;
        bool Died = false;
        uint32 DiedAtMs = 0;
        // mod-boss-mechanics' own counters (Sim::ReadBotStats), flattened
        SimMech::Stats ModuleStats;
    };

    // ---- Kill mode (SIM-K, T1 world bosses HANDOFF section 3.12) ----
    // The group fights the REAL boss entry (SimWorldBoss.h) at a map position until the boss dies, the raid wipes past
    // MaxWipes, or a pull runs into the time cap. Times are ms since the first pull.

    // A healer whose mana falls under this percent of its max is out of mana (the heal report's oomAtMs rule)
    constexpr float KILL_OOM_PCT = 5.0f;
    // Healer mana and boss health samples, every this many ms of fight time
    constexpr uint32 KILL_MANA_SAMPLE_MS = 1000;
    constexpr uint32 KILL_BOSS_SAMPLE_MS = 5000;
    // The raid waits this far from the boss (beyond a level 63 boss's aggro range) while the boss is summoned and
    // between pulls, then is moved to its fight spots for the pull
    constexpr float KILL_STAGING_YARDS = 35.0f;
    // After a wipe: how long the sim waits for the boss's evade to end before it forces one
    constexpr uint32 KILL_EVADE_WAIT_MS = 60000;
    // After every member died: how long the boss may stay in its fight before the sim forces the evade
    constexpr uint32 KILL_WIPE_GRACE_MS = 15000;
    // The bots' mechanics strategy gate is re-run this often during a pull (the scope is fed by the boss's 1 s beat)
    constexpr uint32 KILL_RECONCILE_MS = 1000;
    // Kill mode allows at most this many wipes (DpsSim.MechanicsMaxWipes)
    constexpr uint32 KILL_MAX_WIPES = 3;

    // How a pull ended: the frame's reasons ("kill", "wipe", "leash", "other", "reset", "gm", "despawn") plus the
    // sim's own "cap" (the pull reached the time cap) and "error" (the boss went missing)
    struct KillPull
    {
        uint32 Index = 0;
        uint32 StartMs = 0;
        uint32 EndMs = 0;
        std::string End;
        uint32 HealthPct = 100;             // the test health knob in force at the pull
        uint32 BossMaxHealth = 0;           // read 1 s into the pull (the frame sets it from the held count)
        uint32 HeldCount = 0;               // the frame's held raid count at the end
        float BossHealthPctAtEnd = 100.0f;
        uint64 BossDamage = 0;              // the group's damage to the boss in this pull (pets included)
        double RaidDps = 0.0;               // BossDamage / pull seconds
        uint32 Deaths = 0;                  // member deaths in this pull (a member can die more than once)
        uint32 FrameDeaths = 0;             // the frame's own count (players seen in the fight)
    };

    struct KillDeath
    {
        uint32 Member = 0;
        uint32 Pull = 0;
        uint32 AtMs = 0;
    };

    struct KillSample
    {
        uint32 AtMs = 0;
        float Pct = 0.0f;
    };

    // One healer's mana over the attempt (every KILL_MANA_SAMPLE_MS of fight time while it is alive) and, per pull,
    // when it first fell under KILL_OOM_PCT (0 = never; ms since the first pull) and how long it stayed under
    struct KillHealer
    {
        uint32 Member = 0;
        std::vector<KillSample> Mana;
        std::vector<uint32> OomAtMs;
        std::vector<uint32> OomMs;
        std::vector<float> EndPct;
    };

    // Damage every member took (all sources; from the boss itself), and its deaths
    struct KillIntake
    {
        uint32 Member = 0;
        uint64 Taken = 0;
        uint64 FromBoss = 0;
        uint32 Deaths = 0;
    };

    struct KillResult
    {
        bool Enabled = false;
        uint32 BossEntry = 0;
        std::string BossKey;
        uint32 MapId = 0;
        Position Spot;
        uint32 HealthPct = 100;
        uint32 CountFloor = 0;
        uint32 MaxWipes = 1;
        uint32 CapMs = 0;
        // "kill", "wipe" (the last pull ended without a kill and no wipe was left), "cap", "error"
        std::string Outcome;
        std::string Error;
        uint32 KillTimeMs = 0;              // the killing pull's length (0 without a kill)
        uint32 Wipes = 0;
        std::vector<KillPull> Pulls;
        std::vector<KillDeath> Deaths;
        std::vector<KillHealer> Healers;
        std::vector<KillIntake> Intake;
        std::vector<KillSample> BossHealth;
    };
}

#endif
