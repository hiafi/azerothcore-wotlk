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

#include "Config.h"
#include "DpsSim.h"
#include "GameTime.h"
#include "HeroMechanics.h"
#include "HeroProfileRules.h"
#include "Log.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SimActor.h"
#include "SimBuffSet.h"
#include "SimDaemon.h"
#include "SimMechanicsConfig.h"
#include "SimProfile.h"
#include "SimReport.h"
#include "SimTests.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "Timer.h"
#include "Util.h"
#include <algorithm>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace
{
    // The level whose class buff values the raid buff scrolls carry (DpsSim.BuffSet standard and full_raid)
    constexpr uint8 RAID_SCROLL_LEVEL = 60;

    // Derives iteration i's own report path from the single DpsSim.ReportPath the conf gives -
    // "<base>.json" -> "<base>.iter<i>.json" (or "<base>.iter<i>" if ReportPath didn't end in
    // ".json" to begin with, though by convention it always does - see that key's own conf doc
    // comment). modules/mod-dpssim/tools/run-sim.sh globs for exactly this pattern after a
    // DpsSim.Iterations > 1 run to collect every iteration's file - see its own comment on that.
    std::string IterationReportPath(std::string const& basePath, uint32 iteration)
    {
        std::string const suffix = ".json";
        std::string const iterTag = ".iter" + std::to_string(iteration);
        if (basePath.size() >= suffix.size() && basePath.compare(basePath.size() - suffix.size(), suffix.size(), suffix) == 0)
            return basePath.substr(0, basePath.size() - suffix.size()) + iterTag + suffix;
        return basePath + iterTag;
    }

    // CharacterDatabaseInfo is "host;port;user;password;database"; AC_CHARACTER_DATABASE_INFO overrides it. Returns
    // the database name, or an empty string if the value is malformed.
    std::string CharactersDatabaseName()
    {
        std::string const info = sConfigMgr->GetOption<std::string>("CharacterDatabaseInfo", "");
        size_t const lastSep = info.rfind(';');
        return lastSep == std::string::npos ? std::string() : info.substr(lastSep + 1);
    }

    // DpsSim.DrainPulseMs: a whole number of at least 100 (SimProfile::Load()'s rule for the profile key)
    bool ParseDrainPulseMs(std::string const& text, uint32& out)
    {
        try
        {
            size_t used = 0;
            if (text.find_first_not_of("0123456789") != std::string::npos)
                return false;

            unsigned long const value = std::stoul(text, &used);
            if (used != text.size() || value < 100 || value > std::numeric_limits<uint32>::max())
                return false;

            out = uint32(value);
            return true;
        }
        catch (std::exception const&)
        {
            return false;
        }
    }

    // DpsSim.DrainNoise: a number from 0 to 1
    bool ParseDrainNoise(std::string const& text, float& out)
    {
        try
        {
            size_t used = 0;
            float const value = std::stof(text, &used);
            if (used != text.size() || !(value >= 0.0f && value <= 1.0f))
                return false;

            out = value;
            return true;
        }
        catch (std::exception const&)
        {
            return false;
        }
    }
}

DpsSimWorldScript::DpsSimWorldScript() : WorldScript(MODULE_STRING, {WORLDHOOK_ON_DPS_SIM_RUN}) { }

void DpsSimWorldScript::OnDpsSimRun()
{
    // Fail closed: the sim creates level-up mail, pets and items that draw ids from sequences shared with the live
    // server, so it may only ever run on a disposable characters schema (run-sim.sh creates acore_characters_sim_*).
    // A sim pointed at the live DB, or at a conf with no readable name, refuses to start.
    std::string const charactersDb = CharactersDatabaseName();
    if (charactersDb.empty() || charactersDb == "acore_characters" ||
        charactersDb.rfind("acore_characters_sim", 0) != 0)
    {
        LOG_FATAL("server.dpssim", "mod-dpssim: refusing to run: the characters database is '{}', not a throwaway "
            "'acore_characters_sim*' schema. Use modules/mod-dpssim/tools/run-sim.sh.", charactersDb);
        return;
    }

    // M1 skeleton: this is not the sim daemon yet (SimDaemon/SimActor/SimTarget/SimClock land in
    // follow-up work on this same module, once this foundation is confirmed to boot, build, and
    // link correctly). What this smoke-tests, end to end, in one run:
    //   - the Main.cpp sim-mode branch actually reaches this hook (core patch 4);
    //   - core patch 2 (Timer.h sim-clock override) decouples GameTime/getMSTime() from the real
    //     wall clock, which is the load-bearing fix the "Critical finding" section of the plan
    //     doc is about.
    LOG_INFO("server.dpssim", "mod-dpssim: OnDpsSimRun() reached - sim-mode boot branch is working.");

    // Advance the sim clock in large (accelerated) steps and confirm GameTime/getMSTime() track
    // the override rather than real elapsed wall time - the actual point of core patch 2.
    for (uint32 simMs = 0; simMs <= 5000; simMs += 1000)
    {
        Acore::Time::SetSimClockOverride(Milliseconds(simMs));
        GameTime::UpdateGameTimers();
        LOG_INFO("server.dpssim", "mod-dpssim: sim clock override={}ms -> getMSTime()={}ms, GameTime::GetGameTimeMS()={}ms",
            simMs, getMSTime(), uint32(GameTime::GetGameTimeMS().count()));
    }

    Acore::Time::ClearSimClockOverride();
    LOG_INFO("server.dpssim", "mod-dpssim: M1 skeleton smoke test complete.");

    // DpsSim.RunTests=1 runs Phase 1's four required tests (SimTests::RunAll()); DpsSim.RunPlayerbot=1
    // runs the Phase 2 (M2a) harness instead (SimDaemon::RunPlayerbot() - a real mod-playerbots
    // Engine/Strategy selector driving the actor, see SimBot.h); neither set runs the Phase 1
    // hardcoded-Frostbolt smoke-test job (SimDaemon::Run()) by default. See dpssim.conf.dist,
    // SimTests.h, SimDaemon.h. Read once here rather than cached at LoadConfigSettings() time like
    // a normal hot-path config value would be (per .agents/docs/cpp-guidelines.md) - this only ever
    // runs once per process, at the very end of a one-shot sim-mode boot, so there's no hot path to
    // worry about.
    if (sConfigMgr->GetOption<bool>("DpsSim.RunTests", false))
        SimTests::RunAll();
    else if (sConfigMgr->GetOption<bool>("DpsSim.RunPlayerbot", false))
    {
        // DpsSim.PlayerbotLevel drives both actor and target level (the common case: exercise a
        // bracket's own rotation against that bracket's own dummy - see
        // SimTarget::EntryForLevel()). Defaults to 80, matching RunConfig{}'s own default, so
        // leaving this unset changes nothing about existing behavior.
        SimDaemon::RunConfig config;
        uint32 const level = sConfigMgr->GetOption<uint32>("DpsSim.PlayerbotLevel", 80);
        config.ActorLevel = level;
        config.TargetLevel = level;
        // DpsSim.PlayerbotRace - see RunConfig::ActorRace's own doc comment for why this exists
        // at all (a real, previously-hardcoded RACE_TROLL was firing Berserking mid-run and
        // showing up as an unidentified haste buff in reports before this was found, 2026-09-11).
        config.ActorRace = uint8(sConfigMgr->GetOption<uint32>("DpsSim.PlayerbotRace", 1 /* RACE_HUMAN */));

        // DpsSim.DurationSeconds - overrides RunConfig{}'s own 30s (30000ms) default. Independent
        // of DpsSim.Profile (a profile owns class/talents/gear/stats, never run length).
        config.DurationMs = sConfigMgr->GetOption<uint32>("DpsSim.DurationSeconds", 30) * 1000;

        // DpsSim.StepMs - overrides RunConfig{}'s own 10ms default fixed-timestep size (see
        // SimClock.h). Added 2026-09-13 to make a batch of many iterations (run-sim.sh's
        // [iterations]/stat_weights.py) cheaper to run: fewer, larger Map::Update() calls for the
        // same simulated duration. SimTests::RunTimestepTest() already found 10ms/50ms/1ms agree
        // (exact cast counts, damage within 5%) - but only for Phase 1's hardcoded-Frostbolt
        // RunOnce() rotation, never for the real Engine/Strategy-driven RunPlayerbotOnce() path
        // this key actually affects, so treat a non-default value here as unverified for accuracy
        // until checked against a matching 10ms run.
        config.StepMs = sConfigMgr->GetOption<uint32>("DpsSim.StepMs", 10);

        // DpsSim.TargetCount / TargetSpreadYards / TargetRank - multi-target runs, see RunConfig::TargetCount and
        // dpssim.conf.dist. Run settings like the duration, so the same profile runs at any count.
        bool ready = true;
        uint32 const targetCount = sConfigMgr->GetOption<uint32>("DpsSim.TargetCount", 1);
        config.TargetCount = std::clamp(targetCount, 1u, 10u);
        if (config.TargetCount != targetCount)
            LOG_WARN("server.dpssim", "mod-dpssim: DpsSim.TargetCount {} is outside 1-10 - using {}.", targetCount,
                config.TargetCount);

        // 5 yd is the smallest AoE cluster radius any bot strategy uses (Fire's Flamestrike), so a wider ring would
        // leave dummies outside it
        float const spread = sConfigMgr->GetOption<float>("DpsSim.TargetSpreadYards", 3.0f);
        config.TargetSpreadYards = std::clamp(spread, 0.0f, 5.0f);
        if (config.TargetSpreadYards != spread)
            LOG_WARN("server.dpssim", "mod-dpssim: DpsSim.TargetSpreadYards {} is outside 0-5 - using {}.", spread,
                config.TargetSpreadYards);

        // auto: the boss dummy for one target, so single-target baselines are untouched; elite pack dummies for 2+
        std::string const rank = sConfigMgr->GetOption<std::string>("DpsSim.TargetRank", "auto");
        if (StringEqualI(rank, "boss"))
            config.TargetRank = SimTarget::Rank::Boss;
        else if (StringEqualI(rank, "elite"))
            config.TargetRank = SimTarget::Rank::Elite;
        else if (StringEqualI(rank, "auto"))
            config.TargetRank = config.TargetCount > 1 ? SimTarget::Rank::Elite : SimTarget::Rank::Boss;
        else
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.TargetRank '{}' is not auto, boss or elite - aborting "
                "DpsSim.RunPlayerbot job.", rank);
            ready = false;
        }

        // DpsSim.Profile - see SimProfile.h and dpssim.conf.dist's own doc comment. When set, it
        // owns ActorClass/PlayerbotTalents/PlayerbotGlyphs/GearItemIds/SpellPower/CombatRatings/Stats/AttackPower,
        // the hunter pet, the dummy and pre-pull settings outright (a bad
        // profile aborts the job rather than silently falling back to the flat keys below, so a
        // typo'd profile path never quietly reruns whatever the flat keys happen to say instead).
        // When unset, behavior is unchanged from before profiles existed: DpsSim.PlayerbotTalents
        // directly, ActorClass/GearItemIds/SpellPower/CombatRatings/Stats/AttackPower all at their RunConfig{}
        // defaults (CLASS_MAGE, no gear, no stats - a naked caster) - gear/stats have no flat
        // conf-key equivalent, they only exist via a profile.
        std::string const profilePath = sConfigMgr->GetOption<std::string>("DpsSim.Profile", "");
        std::string profileBuffSet;
        if (!profilePath.empty())
        {
            SimProfile::Profile profile;
            if (!SimProfile::Load(profilePath, profile))
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: DpsSim.Profile '{}' failed to load - aborting DpsSim.RunPlayerbot job "
                    "(see SimProfile::Load()'s own error above for why).", profilePath);
                ready = false;
            }
            else
            {
                config.ActorClass = profile.Class;
                // Classless Hero HC10 WP-D: the profile's HeroProfile key, overridden by DpsSim.HeroProfile when that
                // is set (run-sim.sh DPSSIM_HERO=1), so any stock profile runs as its Hero twin
                config.HeroProfile = profile.HeroProfile;
                std::string const heroText = sConfigMgr->GetOption<std::string>("DpsSim.HeroProfile", "");
                if (StringEqualI(heroText, "1") || StringEqualI(heroText, "true"))
                    config.HeroProfile = true;
                else if (StringEqualI(heroText, "0") || StringEqualI(heroText, "false"))
                    config.HeroProfile = false;
                else if (!heroText.empty())
                {
                    LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.HeroProfile '{}' is not true or false - aborting "
                        "DpsSim.RunPlayerbot job.", heroText);
                    ready = false;
                }

                if (config.HeroProfile && !ai::hero_profile::IsValidProfileClass(config.ActorClass))
                {
                    LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.HeroProfile is on but profile '{}' is class {}, "
                        "not a stock playable class a Hero can take as its profile - aborting DpsSim.RunPlayerbot "
                        "job.", profilePath, uint32(config.ActorClass));
                    ready = false;
                }
                else if (config.HeroProfile)
                    LOG_INFO("server.dpssim", "mod-dpssim: Hero twin - the actor is a Classless Hero (class {}) bot "
                        "with profile class {}.", uint32(Hero::CLASS_HERO), uint32(config.ActorClass));

                config.PlayerbotTalents = profile.PlayerbotTalents;
                config.GearItemIds = profile.GearItemIds;
                config.SpellPower = profile.SpellPower;
                config.CombatRatings = profile.CombatRatings;
                config.Stats = profile.Stats;
                config.AttackPower = profile.AttackPower;
                config.DummyHealthDrain = profile.DummyHealthDrain;
                config.DummyMaxHealth = profile.DummyMaxHealth;
                config.DummyStartHealthPct = profile.DummyStartHealthPct;
                config.TargetArmor = profile.TargetArmor;
                config.PrePullBuffMs = profile.PrePullBuffMs;
                config.AuraSampleIds = profile.AuraSampleIds;
                config.PlayerbotGlyphs = profile.PlayerbotGlyphs;
                config.PetCreatureEntry = profile.PetCreatureEntry;
                profileBuffSet = profile.BuffSet;
                if (profile.HealMode)
                {
                    // DpsSim.HealGroup / DpsSim.HealTargets in the conf override the profile's HealGroup / HealTargets
                    // (run-sim.sh sets them per run, so one profile covers every scenario)
                    std::string groupText = sConfigMgr->GetOption<std::string>("DpsSim.HealGroup", "");
                    std::string targetsText = sConfigMgr->GetOption<std::string>("DpsSim.HealTargets", "");
                    if (groupText.empty())
                        groupText = profile.HealGroup;
                    if (targetsText.empty())
                        targetsText = profile.HealTargets;

                    std::string error;
                    bool valid = !groupText.empty() && !targetsText.empty();
                    if (!valid)
                        error = "a Heal profile needs HealGroup and HealTargets (in the profile or as "
                            "DpsSim.HealGroup / DpsSim.HealTargets)";
                    else
                        valid = SimHeal::ParseGroup(groupText, config.HealGroupSize, error) &&
                            SimHeal::ParseTargets(targetsText, config.HealTargets, error) &&
                            SimHeal::Validate(config.HealGroupSize, config.HealTargets, error);
                    if (valid && profile.AllyTankTalents.empty())
                    {
                        valid = false;
                        error = "AllyTankTalents is empty - the tank allies need a Protection talent string";
                    }

                    if (valid && config.DurationMs > SimHeal::MAX_HEAL_DURATION_MS)
                    {
                        // A dead ally releases its spirit after 6 minutes and leaves its slot
                        valid = false;
                        error = Acore::StringFormat("DpsSim.DurationSeconds {} is over the {} s limit of a heal run (a "
                            "dead ally would release its spirit after 6 minutes)", config.DurationMs / 1000,
                            SimHeal::MAX_HEAL_DURATION_MS / 1000);
                    }

                    if (!valid)
                    {
                        LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.Profile '{}': {} - aborting DpsSim.RunPlayerbot "
                            "job.", profilePath, error);
                        ready = false;
                    }

                    config.RunMode = SimDaemon::Mode::Heal;
                    config.AllyMaxHealthTank = profile.AllyMaxHealthTank;
                    config.AllyMaxHealthDps = profile.AllyMaxHealthDps;
                    config.PinMaxHealth = profile.PinMaxHealth;
                    config.AllyTankTalents = profile.AllyTankTalents;
                    config.AllySpreadYards = profile.AllySpreadYards;
                    config.DrainPulseMs = profile.DrainPulseMs;
                    config.DrainNoise = profile.DrainNoise;

                    // DpsSim.DrainPulseMs / DpsSim.DrainNoise override the profile's keys when set (run-sim.sh sets
                    // them per run); the same ranges as SimProfile::Load()
                    std::string const pulseText = sConfigMgr->GetOption<std::string>("DpsSim.DrainPulseMs", "");
                    if (!pulseText.empty() && !ParseDrainPulseMs(pulseText, config.DrainPulseMs))
                    {
                        LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.DrainPulseMs '{}' is not a whole number of "
                            "at least 100 - aborting DpsSim.RunPlayerbot job.", pulseText);
                        ready = false;
                    }

                    std::string const noiseText = sConfigMgr->GetOption<std::string>("DpsSim.DrainNoise", "");
                    if (!noiseText.empty() && !ParseDrainNoise(noiseText, config.DrainNoise))
                    {
                        LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.DrainNoise '{}' is not a number between 0 and "
                            "1 - aborting DpsSim.RunPlayerbot job.", noiseText);
                        ready = false;
                    }

                    // DpsSim.InfiniteMana (true/false) overrides the profile's InfiniteMana; empty = the profile's
                    config.InfiniteMana = profile.InfiniteMana;
                    std::string const manaText = sConfigMgr->GetOption<std::string>("DpsSim.InfiniteMana", "");
                    if (StringEqualI(manaText, "1") || StringEqualI(manaText, "true"))
                        config.InfiniteMana = true;
                    else if (StringEqualI(manaText, "0") || StringEqualI(manaText, "false"))
                        config.InfiniteMana = false;
                    else if (!manaText.empty())
                    {
                        LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.InfiniteMana '{}' is not true or false - "
                            "aborting DpsSim.RunPlayerbot job.", manaText);
                        ready = false;
                    }

                    LOG_INFO("server.dpssim", "mod-dpssim: heal mode - group '{}' ({} members), targets '{}', "
                        "infinite mana {}, drain pulse {} ms, drain noise {:.2f}.", groupText, config.HealGroupSize,
                        targetsText, config.InfiniteMana ? "on" : "off", config.DrainPulseMs, config.DrainNoise);
                }
                else if (!sConfigMgr->GetOption<std::string>("DpsSim.InfiniteMana", "").empty())
                {
                    // A DPS run has no mana to refill: refuse rather than silently ignore the override
                    LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.InfiniteMana is set but profile '{}' is not a "
                        "Heal profile (Mode = Heal) - aborting DpsSim.RunPlayerbot job.", profilePath);
                    ready = false;
                }
                else if (!sConfigMgr->GetOption<std::string>("DpsSim.DrainPulseMs", "").empty() ||
                    !sConfigMgr->GetOption<std::string>("DpsSim.DrainNoise", "").empty())
                {
                    LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.DrainPulseMs / DpsSim.DrainNoise is set but "
                        "profile '{}' is not a Heal profile (Mode = Heal) - aborting DpsSim.RunPlayerbot job.",
                        profilePath);
                    ready = false;
                }
                // Tank mode: the profile's Tank* keys, each overridden by the DpsSim.Tank* conf key of the same name
                // when it is set (run-sim.sh sets them per run, so one profile covers every scenario). A DPS or heal
                // profile refuses them, as it refuses DpsSim.InfiniteMana without Heal.
                static char const* const TANK_CONF_KEYS[] = {"DpsSim.TankScenario", "DpsSim.TankHitDamage",
                    "DpsSim.TankPackHitDamage", "DpsSim.TankSwingMs", "DpsSim.TankDummyCrit", "DpsSim.TankPullAuras"};
                if (profile.TankMode)
                {
                    config.RunMode = SimDaemon::Mode::Tank;
                    config.TankScenario = profile.TankScenario;
                    config.TankHit = profile.TankHitDamage;
                    config.TankPackHit = profile.TankPackHitDamage;
                    config.TankSwingMs = profile.TankSwingMs;
                    config.TankDummyCrit = profile.TankDummyCrit;

                    std::string error;
                    auto const text = [](char const* key) { return sConfigMgr->GetOption<std::string>(key, ""); };
                    // A whole number from a conf value already checked to be digits only: false (no throw) when it is
                    // too long for an unsigned long, as SimProfile.cpp does for the profile's keys
                    auto const toNumber = [](std::string const& digits, unsigned long& out)
                    {
                        try
                        {
                            out = std::stoul(digits);
                            return true;
                        }
                        catch (std::exception const&)
                        {
                            return false;
                        }
                    };
                    if (std::string v = text("DpsSim.TankScenario"); !v.empty() &&
                        !SimTank::ParseScenario(v, config.TankScenario, error))
                        error = "DpsSim.TankScenario: " + error;
                    else if (std::string v2 = text("DpsSim.TankHitDamage"); error.empty() && !v2.empty() &&
                        !SimTank::ParseHitRange(v2, config.TankHit, error))
                        error = "DpsSim.TankHitDamage: " + error;
                    else if (std::string v3 = text("DpsSim.TankPackHitDamage"); error.empty() && !v3.empty() &&
                        !SimTank::ParseHitRange(v3, config.TankPackHit, error))
                        error = "DpsSim.TankPackHitDamage: " + error;

                    if (error.empty())
                    {
                        std::string const swing = text("DpsSim.TankSwingMs");
                        if (!swing.empty())
                        {
                            unsigned long value = 0;
                            if (swing.find_first_not_of("0123456789") != std::string::npos ||
                                !toNumber(swing, value) || value < SimTank::MIN_SWING_MS ||
                                value > SimTank::MAX_SWING_MS)
                                error = Acore::StringFormat("DpsSim.TankSwingMs '{}' is not a whole number of {}-{} "
                                    "ms", swing, SimTank::MIN_SWING_MS, SimTank::MAX_SWING_MS);
                            else
                                config.TankSwingMs = uint32(value);
                        }
                    }

                    auto const applyFlag = [&](char const* key, bool& target)
                    {
                        std::string const flag = text(key);
                        if (!error.empty() || flag.empty())
                            return;
                        if (StringEqualI(flag, "1") || StringEqualI(flag, "true"))
                            target = true;
                        else if (StringEqualI(flag, "0") || StringEqualI(flag, "false"))
                            target = false;
                        else
                            error = Acore::StringFormat("{} '{}' is not true or false", key, flag);
                    };
                    // DpsSim.TankPullAuras = "6343, 1160": spells the actor casts on every dummy at the pull
                    {
                        std::istringstream ids(text("DpsSim.TankPullAuras"));
                        std::string token;
                        while (std::getline(ids, token, ','))
                        {
                            size_t const first = token.find_first_not_of(" \t");
                            if (first == std::string::npos)
                                continue;
                            token = token.substr(first, token.find_last_not_of(" \t") - first + 1);
                            unsigned long spellId = 0;
                            if (token.find_first_not_of("0123456789") != std::string::npos ||
                                !toNumber(token, spellId) || spellId == 0 ||
                                spellId > std::numeric_limits<uint32>::max())
                                error = Acore::StringFormat("DpsSim.TankPullAuras entry '{}' is not a spell id", token);
                            else
                                config.TankPullAuras.push_back(uint32(spellId));
                        }
                    }
                    applyFlag("DpsSim.TankDummyCrit", config.TankDummyCrit);

                    if (!error.empty())
                    {
                        LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.Profile '{}': {} - aborting DpsSim.RunPlayerbot "
                            "job.", profilePath, error);
                        ready = false;
                    }

                    LOG_INFO("server.dpssim", "mod-dpssim: tank mode - scenario {}, boss hit {}, pack hit {}, swing {} "
                        "ms, dummy crit {}.", SimTank::ScenarioName(config.TankScenario),
                        SimTank::HitRangeText(config.TankHit), SimTank::HitRangeText(config.TankPackHit),
                        config.TankSwingMs, config.TankDummyCrit ? "on" : "off");
                }
                else
                    for (char const* key : TANK_CONF_KEYS)
                        if (!sConfigMgr->GetOption<std::string>(key, "").empty())
                        {
                            LOG_ERROR("server.dpssim", "mod-dpssim: {} is set but profile '{}' is not a Tank profile "
                                "(Mode = Tank) - aborting DpsSim.RunPlayerbot job.", key, profilePath);
                            ready = false;
                        }

                // Mechanics mode (STAGE-M4-HANDOFF 3.4): `Mode = Mechanics`, or any profile with
                // DpsSim.MechanicsMode = 1 (the profile then takes its own role's slot in a group of reference bots;
                // SimMechanicsConfig.h)
                if (ready && (profile.MechanicsMode || sConfigMgr->GetOption<bool>("DpsSim.MechanicsMode", false)))
                {
                    std::string error;
                    if (!SimMechanicsConfig::Build(profilePath, profile, config, error))
                    {
                        LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.Profile '{}': mechanics mode: {} - aborting "
                            "DpsSim.RunPlayerbot job.", profilePath, error);
                        ready = false;
                    }
                }

                LOG_INFO("server.dpssim",
                    "mod-dpssim: loaded DpsSim.Profile '{}' (class {}, {} gear item(s), spellPower {}, attackPower {}, "
                    "{} synthetic rating(s), {} synthetic stat(s)).",
                    profilePath, profile.Class, profile.GearItemIds.size(), profile.SpellPower, profile.AttackPower,
                    profile.CombatRatings.size(), profile.Stats.size());
            }
        }
        else
        {
            config.PlayerbotTalents = sConfigMgr->GetOption<std::string>("DpsSim.PlayerbotTalents", "");
            // A Hero twin is a profile's twin: without a profile there is no profile class to give it
            if (!sConfigMgr->GetOption<std::string>("DpsSim.HeroProfile", "").empty())
            {
                LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.HeroProfile is set without a DpsSim.Profile - aborting "
                    "DpsSim.RunPlayerbot job.");
                ready = false;
            }
        }

        // DpsSim.PetCreatureEntry: the hunter's pet for this run, over the profile's PetCreatureEntry (run-sim.sh sets
        // it from DPSSIM_PET_ENTRY / DPSSIM_PET_FAMILY, so one profile sims every family). 0 = the profile's.
        if (uint32 const petEntry = sConfigMgr->GetOption<uint32>("DpsSim.PetCreatureEntry", 0))
        {
            if (config.ActorClass != CLASS_HUNTER)
            {
                LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.PetCreatureEntry {} is set but the actor is not a "
                    "hunter - aborting DpsSim.RunPlayerbot job.", petEntry);
                ready = false;
            }
            else
            {
                LOG_INFO("server.dpssim", "mod-dpssim: DpsSim.PetCreatureEntry {} replaces the profile's pet {}.",
                    petEntry, config.PetCreatureEntry);
                config.PetCreatureEntry = petEntry;
            }
        }

        // DpsSim.BuffSet (self_only | standard | full_raid, or self | all; empty = the profile's BuffSet, else
        // self_only) and the lists of the set, DPS mode only (SimBuffSet.h)
        {
            std::string error;
            SimBuffSet::Config& buffSet = config.BuffSet;
            // The sim adds every baseline aura with the actor as its caster, so the lists hold only spells the actor's
            // class does not own (it would see the aura as its own: its bot skips the cast, or the two replace each
            // other every second). See SimBuffSet.h.
            bool const hunter = config.ActorClass == CLASS_HUNTER;
            std::string setText = sConfigMgr->GetOption<std::string>("DpsSim.BuffSet", "");
            // The profile's key is for its DPS runs: a mechanics run of the same profile stays self_only
            if (setText.empty() && config.RunMode == SimDaemon::Mode::Dps)
                setText = profileBuffSet;
            if (setText.empty())
                setText = "self_only";
            if (!SimBuffSet::ParseSet(setText, buffSet.BuffSet, error))
                error = "DpsSim.BuffSet: " + error;
            else if (SimBuffSet::AddsAuras(buffSet.BuffSet))
            {
                bool const standard = buffSet.BuffSet == SimBuffSet::Set::Standard;
                char const* const setName = SimBuffSet::SetName(buffSet.BuffSet);
                // standard: one neutral list for every class, so a hunter's pet family buff or debuff is its own
                // like any class buff (user ruling 2026-11-25); full_raid keeps the hunter lists without the rule
                bool const hunterLists = hunter && !standard;
                buffSet.OwnBuffWins = !hunterLists;
                if (config.RunMode != SimDaemon::Mode::Dps)
                    error = Acore::StringFormat("DpsSim.BuffSet {} is for DPS runs only (not heal, tank or mechanics)",
                        setName);
                // The scrolls have one fixed amount, the level 60 one
                else if (!hunterLists && config.ActorLevel != RAID_SCROLL_LEVEL)
                    error = Acore::StringFormat("DpsSim.BuffSet {} is for level {} actors (the raid scrolls' "
                        "amounts are fixed), not level {}", setName, RAID_SCROLL_LEVEL, config.ActorLevel);

                struct ListKey
                {
                    char const* Key;
                    char const* Default;
                    std::vector<SimBuffSet::AuraSpec>* Out;
                };
                // standard has no flask key: its Flasks list stays empty
                std::vector<ListKey> lists;
                if (standard)
                    lists = {
                        {"DpsSim.StandardBuffs", SimBuffSet::DEFAULT_STANDARD_BUFFS, &buffSet.Buffs},
                        {"DpsSim.StandardDebuffs", SimBuffSet::DEFAULT_STANDARD_DEBUFFS, &buffSet.Debuffs},
                        {"DpsSim.StandardPullBuffs", SimBuffSet::DEFAULT_STANDARD_PULL_BUFFS, &buffSet.PullBuffs}};
                else
                    lists = {
                        {"DpsSim.RaidBuffs", hunter ? SimBuffSet::DEFAULT_RAID_BUFFS_HUNTER :
                            SimBuffSet::DEFAULT_RAID_BUFFS, &buffSet.Buffs},
                        {"DpsSim.RaidDebuffs", hunter ? SimBuffSet::DEFAULT_RAID_DEBUFFS_HUNTER :
                            SimBuffSet::DEFAULT_RAID_DEBUFFS, &buffSet.Debuffs},
                        {"DpsSim.RaidPullBuffs", SimBuffSet::DEFAULT_RAID_PULL_BUFFS, &buffSet.PullBuffs},
                        {"DpsSim.RaidFlasks", SimBuffSet::DEFAULT_RAID_FLASKS, &buffSet.Flasks}};
                for (ListKey const& list : lists)
                {
                    if (!error.empty())
                        break;

                    std::string listError;
                    std::string text = sConfigMgr->GetOption<std::string>(list.Key, "default");
                    if (StringEqualI(text, "default"))
                        text = list.Default;
                    if (!SimBuffSet::ParseAuraList(text, *list.Out, listError) ||
                        !SimBuffSet::Validate(*list.Out, listError))
                        error = Acore::StringFormat("{}: {}", list.Key, listError);
                }

                // full_raid for a hunter below level 60: the pet family spells have ranks, but the scrolls in the
                // list have only their level 60 amount, so they are left out (full_raid then has no scrolls)
                if (error.empty() && hunterLists && config.ActorLevel != RAID_SCROLL_LEVEL)
                {
                    uint32 const dropped = SimBuffSet::DropRaidScrolls(buffSet.Buffs) +
                        SimBuffSet::DropRaidScrolls(buffSet.Debuffs);
                    if (dropped)
                        LOG_INFO("server.dpssim", "mod-dpssim: {} for a level {} hunter: the {} raid scroll(s) are "
                            "left out (their amounts are the level {} ones).", setName, config.ActorLevel, dropped,
                            RAID_SCROLL_LEVEL);
                }
            }

            if (error.empty())
            {
                LOG_INFO("server.dpssim", "mod-dpssim: buff set {}.", SimBuffSet::SetName(buffSet.BuffSet));
                if (SimBuffSet::AddsAuras(buffSet.BuffSet))
                {
                    LOG_INFO("server.dpssim", "mod-dpssim:   raid buffs (actor and pet): {}",
                        SimBuffSet::Describe(buffSet.Buffs));
                    LOG_INFO("server.dpssim", "mod-dpssim:   raid debuffs (every dummy): {}",
                        SimBuffSet::Describe(buffSet.Debuffs));
                    LOG_INFO("server.dpssim", "mod-dpssim:   at the pull (actor and pet): {}",
                        SimBuffSet::Describe(buffSet.PullBuffs));
                    LOG_INFO("server.dpssim", "mod-dpssim:   flasks (the actor, by its highest of Strength, Agility, "
                        "Intellect): {}", SimBuffSet::Describe(buffSet.Flasks));
                }
            }
            else
            {
                LOG_ERROR("server.dpssim", "mod-dpssim: {} - aborting DpsSim.RunPlayerbot job.", error);
                ready = false;
            }
        }

        // DpsSim.DisableSpells = "24604, 201716": spells taken out of the actor's and its pet's spellbooks (SimBot)
        // DpsSim.DummyImmuneAuras = "201665": spell ids every dummy is immune to (SimDaemon.cpp ApplyDummyImmunity)
        {
            struct IdKey
            {
                char const* Key;
                std::vector<uint32>* Out;
                bool MustExist;
            };
            IdKey const idKeys[] = {{"DpsSim.DisableSpells", &config.DisableSpells, false},
                {"DpsSim.DummyImmuneAuras", &config.DummyImmuneAuras, true}};
            for (IdKey const& idKey : idKeys)
            {
                std::vector<SimBuffSet::AuraSpec> ids;
                std::string error;
                std::string const text = sConfigMgr->GetOption<std::string>(idKey.Key, "");
                // plain ids only: ParseAuraList's ':' and '@' suffixes mean nothing here
                if (text.find_first_of(":@") != std::string::npos || !SimBuffSet::ParseAuraList(text, ids, error))
                {
                    LOG_ERROR("server.dpssim", "mod-dpssim: {} '{}' is not a list of spell ids - aborting "
                        "DpsSim.RunPlayerbot job.", idKey.Key, text);
                    ready = false;
                    continue;
                }

                if (idKey.MustExist && !ids.empty() && config.RunMode != SimDaemon::Mode::Dps)
                {
                    LOG_ERROR("server.dpssim", "mod-dpssim: {} is for DPS runs only - aborting DpsSim.RunPlayerbot "
                        "job.", idKey.Key);
                    ready = false;
                }

                for (SimBuffSet::AuraSpec const& id : ids)
                {
                    if (idKey.MustExist && !sSpellMgr->GetSpellInfo(id.SpellId))
                    {
                        LOG_ERROR("server.dpssim", "mod-dpssim: {}: spell {} does not exist - aborting "
                            "DpsSim.RunPlayerbot job.", idKey.Key, id.SpellId);
                        ready = false;
                    }

                    idKey.Out->push_back(id.SpellId);
                }
            }
        }

        // DpsSim.Enchants = "2,3": classless enchants turned on for the actor (SimBot::Create)
        {
            std::string const text = sConfigMgr->GetOption<std::string>("DpsSim.Enchants", "");
            std::vector<SimBuffSet::AuraSpec> ids;
            std::string error;
            if (text.find_first_of(":@") != std::string::npos || !SimBuffSet::ParseAuraList(text, ids, error))
            {
                LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.Enchants '{}' is not a list of enchant ids - aborting "
                    "DpsSim.RunPlayerbot job.", text);
                ready = false;
            }

            if (!ids.empty() && config.RunMode == SimDaemon::Mode::Mechanics)
            {
                LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.Enchants is for DPS, heal and tank runs only - aborting "
                    "DpsSim.RunPlayerbot job.");
                ready = false;
            }

            for (SimBuffSet::AuraSpec const& id : ids)
            {
                if (!MysticEnchants::FindDefinition(id.SpellId))
                {
                    LOG_ERROR("server.dpssim", "mod-dpssim: DpsSim.Enchants: there is no enchant {} (world table "
                        "mystic_enchant) - aborting DpsSim.RunPlayerbot job.", id.SpellId);
                    ready = false;
                    continue;
                }

                config.Enchants.push_back(id.SpellId);
            }
        }

        // DpsSim.Iterations - added 2026-09-13 alongside SimDaemon::RunPlayerbotBatch(). 1 (the
        // default) keeps today's exact single-run behavior (SimDaemon::RunPlayerbot(), unchanged,
        // including its own detailed timeline log and single DpsSim.ReportPath write). >1 runs the
        // whole batch in this one process (see RunPlayerbotBatch()'s own doc comment for why that's
        // dramatically cheaper than modules/mod-dpssim/tools/run-sim.sh's old per-iteration
        // container approach) and writes one report per iteration via IterationReportPath() above,
        // logging only a one-line summary per iteration rather than RunPlayerbot()'s full per-hit
        // timeline - that much log detail times a real iteration count would be unreadable.
        uint32 const iterations = sConfigMgr->GetOption<uint32>("DpsSim.Iterations", 1);

        // A heal-mode job always runs as a batch (the group persists across iterations); it logs its own summary lines
        bool const heal = config.RunMode == SimDaemon::Mode::Heal;
        // A tank-mode job is a batch too (it logs its own summaries); its reports are the DPS report plus a tank
        // section
        bool const tank = config.RunMode == SimDaemon::Mode::Tank;
        // A mechanics-mode job is a batch too; one report per iteration ("kind": "mechanics"), named like a heal run's
        bool const mechanics = config.RunMode == SimDaemon::Mode::Mechanics;
        if (ready && iterations <= 1 && !heal && !tank && !mechanics)
            SimDaemon::RunPlayerbot(config);
        else if (ready)
        {
            LOG_INFO("server.dpssim", "mod-dpssim: SimDaemon::RunPlayerbotBatch() - running {} iterations in-process, "
                "actor level {} vs. target level {}, {} target(s) ({}, spread {:.1f} yd).", iterations,
                config.ActorLevel, config.TargetLevel, config.TargetCount, SimTarget::RankName(config.TargetRank),
                config.TargetSpreadYards);

            std::vector<SimDaemon::RunResult> results;
            if (!SimDaemon::RunPlayerbotBatch(config, iterations, results))
            {
                LOG_ERROR("server.dpssim", "mod-dpssim: SimDaemon::RunPlayerbotBatch() failed - aborting DpsSim.RunPlayerbot job.");
                return;
            }

            std::string const reportPath = sConfigMgr->GetOption<std::string>("DpsSim.ReportPath", "");

            // The heal summaries are logged by RunHealBatch(); the JSON report is one file per iteration, named the
            // way a DPS run's are (the bare path for a single iteration)
            if (heal)
            {
                LOG_INFO("server.dpssim", "mod-dpssim: heal batch complete - {} iteration(s).", results.size());
                if (!reportPath.empty())
                    for (size_t i = 0; i < results.size(); ++i)
                        SimReport::WriteHealJson(results.size() == 1 ? reportPath :
                            IterationReportPath(reportPath, uint32(i + 1)), config, results[i]);

                results.clear();
            }

            // The mechanics summaries are logged by RunMechanicsBatch(); one report per iteration, as a heal run
            if (mechanics)
            {
                LOG_INFO("server.dpssim", "mod-dpssim: mechanics batch complete - {} iteration(s).", results.size());
                if (!reportPath.empty())
                    for (size_t i = 0; i < results.size(); ++i)
                        SimReport::WriteMechanicsJson(results.size() == 1 ? reportPath :
                            IterationReportPath(reportPath, uint32(i + 1)), config, results[i]);

                results.clear();
            }

            for (size_t i = 0; i < results.size(); ++i)
            {
                SimDaemon::RunResult const& result = results[i];
                double const durationSeconds = double(result.ElapsedMs) / 1000.0;
                double const dps = durationSeconds > 0.0 ? double(result.TotalDamage) / durationSeconds : 0.0;
                double const critRate = result.CastCount > 0
                    ? 100.0 * double(result.CritCount) / double(result.CastCount)
                    : 0.0;
                LOG_INFO("server.dpssim", "mod-dpssim:   iteration {}/{} - {} target(s) ({}, spread {:.1f} yd), {} "
                    "landed hits ({} crit, {:.1f}% crit rate), {} total damage, {:.1f} DPS, {} target switches.", i + 1,
                    results.size(), config.TargetCount, SimTarget::RankName(config.TargetRank),
                    config.TargetSpreadYards, result.CastCount, result.CritCount, critRate, result.TotalDamage, dps,
                    result.TargetSwitches);

                // A tank run writes the DPS report plus its tank section ("kind": "tank")
                if (!reportPath.empty())
                {
                    std::string const path = tank && results.size() == 1 ? reportPath :
                        IterationReportPath(reportPath, uint32(i + 1));
                    if (tank)
                        SimReport::WriteTankJson(path, config, result);
                    else
                        SimReport::WriteJson(path, config, result);
                }
            }
        }
    }
    else if (sConfigMgr->GetOption<bool>("DpsSim.RunLevelCheck", false))
        SimDaemon::RunLevelScalingCheck();
    else
        SimDaemon::Run();

    LOG_INFO("server.dpssim", "mod-dpssim: OnDpsSimRun() complete, exiting.");
}

DpsSimPlayerScript::DpsSimPlayerScript() : PlayerScript(MODULE_STRING, {PLAYERHOOK_ON_SAVE}) { }

void DpsSimPlayerScript::OnPlayerSave(Player* player)
{
    if (SimActor::IsSimGuid(player->GetGUID()))
        SimActor::NoteSaveAttempt(player->GetGUID());
}

void AddSC_DpsSim()
{
    new DpsSimWorldScript();
    new DpsSimPlayerScript();
}
