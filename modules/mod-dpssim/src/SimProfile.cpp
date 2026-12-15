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

#include "SimProfile.h"
#include "HeroProfileRules.h"
#include "Log.h"
#include "SimBuffSet.h"
#include "SimMechanics.h"
#include "StringFormat.h"
#include "Unit.h"
#include "Util.h"
#include <algorithm>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace
{
    std::string Trim(std::string const& s)
    {
        size_t const start = s.find_first_not_of(" \t\r\n");
        if (start == std::string::npos)
            return "";
        size_t const end = s.find_last_not_of(" \t\r\n");
        return s.substr(start, end - start + 1);
    }

    // Accepts "true"/"false" (any case) or "1"/"0" - mirrors ConfigMgr::GetOption<bool>'s own
    // accepted spellings closely enough that a "TestX = true" line reads the same way any other
    // boolean conf key in this repo does. Returns false (via `ok`) rather than throwing on
    // anything else, so the caller can log a proper line/key-specific error the same way every
    // other malformed-value case here does.
    bool ParseBool(std::string const& value, bool& ok)
    {
        ok = true;
        if (value == "true" || value == "True" || value == "1")
            return true;
        if (value == "false" || value == "False" || value == "0")
            return false;
        ok = false;
        return false;
    }

    // Conf key name -> CombatRating(s) (Unit.h) it fans out to. Hit/Crit/Haste each cover all
    // three (melee/ranged/spell) variants at once, mirroring how a real item's single rating stat
    // applies (Player::_ApplyItemBonuses()'s ITEM_MOD_HASTE_RATING/CRIT_RATING/HIT_RATING cases
    // each call Player::ApplyRatingMod() three times, once per variant, for the same reason) -
    // every other rating here has only one variant. Includes this deployment's custom repurposed
    // slots (Mastery/Versatility/CooldownHaste/ProcChance - see Unit.h's own "Custom: was ..."
    // comments on those four).
    std::map<std::string, std::vector<uint8>> const RATING_KEYS = {
        {"HitRating", {CR_HIT_MELEE, CR_HIT_RANGED, CR_HIT_SPELL}},
        {"CritRating", {CR_CRIT_MELEE, CR_CRIT_RANGED, CR_CRIT_SPELL}},
        {"HasteRating", {CR_HASTE_MELEE, CR_HASTE_RANGED, CR_HASTE_SPELL}},
        {"ExpertiseRating", {CR_EXPERTISE}},
        {"ArmorPenetrationRating", {CR_ARMOR_PENETRATION}},
        {"MasteryRating", {CR_MASTERY}},
        {"VersatilityRating", {CR_VERSATILITY}},
        {"CooldownHasteRating", {CR_COOLDOWN_HASTE}},
        {"ProcChanceRating", {CR_PROC_CHANCE}},
    };

    // Conf key name -> Stats (SharedDefines.h, included transitively via Unit.h) it sets. Unlike
    // RATING_KEYS above, each of these is exactly one Stats value - no fan-out.
    std::map<std::string, uint8> const STAT_KEYS = {
        {"Strength", STAT_STRENGTH},
        {"Agility", STAT_AGILITY},
        {"Stamina", STAT_STAMINA},
        {"Intellect", STAT_INTELLECT},
        {"Spirit", STAT_SPIRIT},
    };

    // "Test<key>" flag names modules/mod-dpssim/tools/stat_weights.py reads - exactly the 13
    // stats that tool's stat-weight pass considers (2026-09-13 request), each name matching a
    // STAT_KEYS/RATING_KEYS entry above or one of the two flat fields (SpellPower/AttackPower)
    // that aren't in either map. Deliberately not "every RATING_KEYS entry" - e.g. no
    // TestHitRating/TestExpertiseRating/TestArmorPenetrationRating, since those weren't asked for
    // and hit/expertise are meaningless on this deployment's always-hit-vs-PvE custom rule anyway.
    // See Profile::StatWeightTests' own doc comment (SimProfile.h) for why this C++ module parses
    // and stores these at all despite never reading them itself.
    std::vector<std::string> const TEST_FLAG_KEYS = {
        "TestStrength", "TestAgility", "TestStamina", "TestIntellect", "TestSpirit",
        "TestSpellPower", "TestAttackPower",
        "TestCritRating", "TestHasteRating", "TestMasteryRating", "TestVersatilityRating",
        "TestCooldownHasteRating", "TestProcChanceRating",
    };
}

bool SimProfile::Load(std::string const& path, Profile& out)
{
    std::ifstream file(path);
    if (!file.is_open())
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimProfile::Load() - could not open '{}'.", path);
        return false;
    }

    Profile parsed;
    bool haveClass = false;
    std::string line;
    uint32 lineNo = 0;
    while (std::getline(file, line))
    {
        ++lineNo;
        std::string const trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == '#')
            continue;

        size_t const eq = trimmed.find('=');
        if (eq == std::string::npos)
        {
            LOG_ERROR("server.dpssim",
                "mod-dpssim: SimProfile::Load() - '{}' line {}: expected 'Key = Value', got '{}' - skipping.",
                path, lineNo, trimmed);
            continue;
        }

        std::string const key = Trim(trimmed.substr(0, eq));
        std::string const value = Trim(trimmed.substr(eq + 1));

        if (key == "Class")
        {
            try
            {
                parsed.Class = uint8(std::stoul(value));
                haveClass = true;
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'Class' value '{}' is not a number.",
                    path, lineNo, value);
                return false;
            }
        }
        else if (key == "PlayerbotTalents")
            parsed.PlayerbotTalents = value;
        else if (key == "Gear")
        {
            std::istringstream ids(value);
            std::string token;
            while (std::getline(ids, token, ','))
            {
                std::string const itemId = Trim(token);
                if (itemId.empty())
                    continue;
                try
                {
                    parsed.GearItemIds.push_back(uint32(std::stoul(itemId)));
                }
                catch (std::exception const&)
                {
                    LOG_ERROR("server.dpssim",
                        "mod-dpssim: SimProfile::Load() - '{}' line {}: 'Gear' entry '{}' is not a number.",
                        path, lineNo, itemId);
                    return false;
                }
            }
        }
        else if (key == "SpellPower")
        {
            try
            {
                parsed.SpellPower = int32(std::stol(value));
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'SpellPower' value '{}' is not a number.",
                    path, lineNo, value);
                return false;
            }
        }
        else if (key == "AttackPower")
        {
            try
            {
                parsed.AttackPower = int32(std::stol(value));
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'AttackPower' value '{}' is not a number.",
                    path, lineNo, value);
                return false;
            }
        }
        else if (key == "DummyHealthDrain")
        {
            bool ok = false;
            bool const flagValue = ParseBool(value, ok);
            if (!ok)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'DummyHealthDrain' value '{}' is not true/false.",
                    path, lineNo, value);
                return false;
            }

            parsed.DummyHealthDrain = flagValue;
        }
        else if (key == "DummyMaxHealth")
        {
            try
            {
                parsed.DummyMaxHealth = uint32(std::stoul(value));
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'DummyMaxHealth' value '{}' is not a number.",
                    path, lineNo, value);
                return false;
            }
        }
        else if (key == "DummyStartHealthPct")
        {
            try
            {
                size_t consumed = 0;
                float const pct = std::stof(value, &consumed);
                // 0 is "off"; NaN fails the comparisons too
                if (consumed != value.size() || !(pct >= 0.0f && pct <= 100.0f))
                    throw std::invalid_argument("range");
                parsed.DummyStartHealthPct = pct;
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'DummyStartHealthPct' value '{}' is not a number "
                    "from 0 to 100.", path, lineNo, value);
                return false;
            }
        }
        else if (key == "TargetArmor")
        {
            try
            {
                if (value.find('-') != std::string::npos)
                    throw std::invalid_argument("negative");
                parsed.TargetArmor = uint32(std::stoul(value));
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'TargetArmor' value '{}' is not a number.",
                    path, lineNo, value);
                return false;
            }
        }
        else if (key == "PrePullBuffMs")
        {
            try
            {
                if (value.find('-') != std::string::npos)
                    throw std::invalid_argument("negative");
                parsed.PrePullBuffMs = uint32(std::stoul(value));
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'PrePullBuffMs' value '{}' is not a number.",
                    path, lineNo, value);
                return false;
            }
        }
        else if (key == "AuraSampleIds")
        {
            std::istringstream ids(value);
            std::string token;
            while (std::getline(ids, token, ','))
            {
                std::string const spellId = Trim(token);
                if (spellId.empty())
                    continue;
                try
                {
                    if (spellId.find('-') != std::string::npos)
                        throw std::invalid_argument("negative");
                    // The whole token must be a number that fits (stoul alone keeps a numeric prefix and wraps a
                    // value of 2^32 or more)
                    size_t consumed = 0;
                    unsigned long const parsedId = std::stoul(spellId, &consumed);
                    if (consumed != spellId.size() || parsedId > std::numeric_limits<uint32>::max())
                        throw std::invalid_argument("malformed");
                    uint32 const id = uint32(parsedId);
                    if (std::find(parsed.AuraSampleIds.begin(), parsed.AuraSampleIds.end(), id) ==
                        parsed.AuraSampleIds.end())
                        parsed.AuraSampleIds.push_back(id);
                }
                catch (std::exception const&)
                {
                    LOG_ERROR("server.dpssim",
                        "mod-dpssim: SimProfile::Load() - '{}' line {}: 'AuraSampleIds' entry '{}' is not a number.",
                        path, lineNo, spellId);
                    return false;
                }
            }
        }
        else if (key == "PetCreatureEntry")
        {
            try
            {
                if (value.find('-') != std::string::npos)
                    throw std::invalid_argument("negative");
                parsed.PetCreatureEntry = uint32(std::stoul(value));
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'PetCreatureEntry' value '{}' is not a number.",
                    path, lineNo, value);
                return false;
            }
        }
        else if (key == "BuffSet")
        {
            SimBuffSet::Set set = SimBuffSet::Set::SelfOnly;
            std::string error;
            if (!SimBuffSet::ParseSet(value, set, error))
            {
                LOG_ERROR("server.dpssim", "mod-dpssim: SimProfile::Load() - '{}' line {}: 'BuffSet' value {}.", path,
                    lineNo, error);
                return false;
            }

            parsed.BuffSet = value;
        }
        else if (key == "PlayerbotGlyphs")
        {
            bool ok = false;
            parsed.PlayerbotGlyphs = ParseBool(value, ok);
            if (!ok)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'PlayerbotGlyphs' value '{}' is not true/false.",
                    path, lineNo, value);
                return false;
            }
        }
        else if (key == "HeroProfile")
        {
            bool ok = false;
            parsed.HeroProfile = ParseBool(value, ok);
            if (!ok)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'HeroProfile' value '{}' is not true/false.",
                    path, lineNo, value);
                return false;
            }
        }
        else if (key == "StatWeightsEnabled")
        {
            bool ok = false;
            bool const flagValue = ParseBool(value, ok);
            if (!ok)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'StatWeightsEnabled' value '{}' is not true/false.",
                    path, lineNo, value);
                return false;
            }

            parsed.StatWeightsEnabled = flagValue;
        }
        else if (key == "Mode")
        {
            parsed.HealMode = false;
            parsed.TankMode = false;
            parsed.MechanicsMode = false;
            if (StringEqualI(value, "Heal"))
                parsed.HealMode = true;
            else if (StringEqualI(value, "Tank"))
                parsed.TankMode = true;
            else if (StringEqualI(value, "Mechanics"))
                parsed.MechanicsMode = true;
            else if (!StringEqualI(value, "Dps"))
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'Mode' value '{}' is not Heal, Tank, Mechanics or "
                    "Dps.", path, lineNo, value);
                return false;
            }
        }
        else if (key == "MechanicsRole")
        {
            SimMechanics::Role role = SimMechanics::Role::Dps;
            if (!SimMechanics::ParseRole(value, role))
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'MechanicsRole' value '{}' is not tank, healer or "
                    "dps.", path, lineNo, value);
                return false;
            }

            parsed.MechanicsRole = value;
        }
        else if (key == "TankScenario" || key == "TankHitDamage" || key == "TankPackHitDamage" ||
            key == "TankSwingMs" || key == "TankDummyCrit")
        {
            parsed.TankKeySet = true;
            std::string error;
            bool ok = true;
            if (key == "TankScenario")
                ok = SimTank::ParseScenario(value, parsed.TankScenario, error);
            else if (key == "TankHitDamage")
                ok = SimTank::ParseHitRange(value, parsed.TankHitDamage, error);
            else if (key == "TankPackHitDamage")
                ok = SimTank::ParseHitRange(value, parsed.TankPackHitDamage, error);
            else if (key == "TankSwingMs")
            {
                try
                {
                    if (value.find_first_not_of("0123456789") != std::string::npos)
                        throw std::invalid_argument("not a whole number");
                    uint32 const swing = uint32(std::stoul(value));
                    if (swing < SimTank::MIN_SWING_MS || swing > SimTank::MAX_SWING_MS)
                        throw std::out_of_range("range");
                    parsed.TankSwingMs = swing;
                }
                catch (std::exception const&)
                {
                    error = Acore::StringFormat("'{}' is not a whole number of {}-{} ms", value, SimTank::MIN_SWING_MS,
                        SimTank::MAX_SWING_MS);
                    ok = false;
                }
            }
            else
            {
                bool flagOk = false;
                bool const flag = ParseBool(value, flagOk);
                if (!flagOk)
                {
                    error = Acore::StringFormat("'{}' is not true/false", value);
                    ok = false;
                }
                else
                    parsed.TankDummyCrit = flag;
            }

            if (!ok)
            {
                LOG_ERROR("server.dpssim", "mod-dpssim: SimProfile::Load() - '{}' line {}: '{}': {}.", path, lineNo,
                    key, error);
                return false;
            }
        }
        else if (key == "HealGroup")
            parsed.HealGroup = value;
        else if (key == "HealTargets")
            parsed.HealTargets = value;
        else if (key == "AllyTankTalents")
            parsed.AllyTankTalents = value;
        else if (key == "InfiniteMana")
        {
            bool ok = false;
            bool const flagValue = ParseBool(value, ok);
            if (!ok)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'InfiniteMana' value '{}' is not true/false.",
                    path, lineNo, value);
                return false;
            }

            parsed.InfiniteMana = flagValue;
            parsed.InfiniteManaSet = true;
        }
        else if (key == "AllyMaxHealth.Tank" || key == "AllyMaxHealth.Dps" || key == "PinMaxHealth" ||
            key == "DrainPulseMs")
        {
            uint32 number = 0;
            try
            {
                if (value.find('-') != std::string::npos)
                    throw std::invalid_argument("negative");
                number = uint32(std::stoul(value));
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: '{}' value '{}' is not a number.",
                    path, lineNo, key, value);
                return false;
            }

            if (key == "DrainPulseMs")
                parsed.DrainPulseMs = number;
            else if (key == "PinMaxHealth")
                parsed.PinMaxHealth = number;
            else if (key == "AllyMaxHealth.Tank")
                parsed.AllyMaxHealthTank = number;
            else
                parsed.AllyMaxHealthDps = number;
        }
        else if (key == "AllySpreadYards")
        {
            try
            {
                parsed.AllySpreadYards = std::stof(value);
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'AllySpreadYards' value '{}' is not a number.",
                    path, lineNo, value);
                return false;
            }
        }
        else if (key == "DrainNoise")
        {
            try
            {
                parsed.DrainNoise = std::stof(value);
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: 'DrainNoise' value '{}' is not a number.",
                    path, lineNo, value);
                return false;
            }
        }
        else if (auto const it = RATING_KEYS.find(key); it != RATING_KEYS.end())
        {
            int32 ratingValue = 0;
            try
            {
                ratingValue = int32(std::stol(value));
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: '{}' value '{}' is not a number.",
                    path, lineNo, key, value);
                return false;
            }

            for (uint8 cr : it->second)
                parsed.CombatRatings[cr] = ratingValue;
        }
        else if (auto const it = STAT_KEYS.find(key); it != STAT_KEYS.end())
        {
            float statValue = 0.0f;
            try
            {
                statValue = std::stof(value);
            }
            catch (std::exception const&)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: '{}' value '{}' is not a number.",
                    path, lineNo, key, value);
                return false;
            }

            parsed.Stats[it->second] = statValue;
        }
        else if (std::find(TEST_FLAG_KEYS.begin(), TEST_FLAG_KEYS.end(), key) != TEST_FLAG_KEYS.end())
        {
            bool ok = false;
            bool const flagValue = ParseBool(value, ok);
            if (!ok)
            {
                LOG_ERROR("server.dpssim",
                    "mod-dpssim: SimProfile::Load() - '{}' line {}: '{}' value '{}' is not true/false.",
                    path, lineNo, key, value);
                return false;
            }

            parsed.StatWeightTests[key] = flagValue;
        }
        else
            LOG_ERROR("server.dpssim",
                "mod-dpssim: SimProfile::Load() - '{}' line {}: unknown key '{}' - ignoring.", path, lineNo, key);
    }

    if (!haveClass)
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimProfile::Load() - '{}': missing required 'Class' key.", path);
        return false;
    }

    if (parsed.HeroProfile && !ai::hero_profile::IsValidProfileClass(parsed.Class))
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimProfile::Load() - '{}': 'HeroProfile' needs a stock playable "
            "'Class' (1-9 or 11) as the Hero's profile class, this one is class {}.", path, parsed.Class);
        return false;
    }

    if (parsed.PetCreatureEntry != 0 && parsed.Class != CLASS_HUNTER)
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimProfile::Load() - '{}': 'PetCreatureEntry' is for hunter profiles "
            "(Class {}), this one is class {}.", path, uint32(CLASS_HUNTER), parsed.Class);
        return false;
    }

    if (!parsed.HealMode && parsed.InfiniteManaSet)
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimProfile::Load() - '{}': 'InfiniteMana' is for Heal profiles "
            "(add 'Mode = Heal'); a DPS run has no mana to refill.", path);
        return false;
    }

    if (!parsed.TankMode && parsed.TankKeySet)
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimProfile::Load() - '{}': the Tank* keys are for Tank profiles (add "
            "'Mode = Tank').", path);
        return false;
    }

    if (!parsed.MechanicsMode && !parsed.MechanicsRole.empty())
    {
        LOG_ERROR("server.dpssim", "mod-dpssim: SimProfile::Load() - '{}': 'MechanicsRole' is for Mechanics profiles "
            "(add 'Mode = Mechanics'); any other profile takes its slot from its own Mode.", path);
        return false;
    }

    if (parsed.HealMode)
    {
        std::string error;
        uint32 groupSize = 0;
        std::vector<SimHeal::TargetSpec> targets;
        bool haveGroup = !parsed.HealGroup.empty();
        bool haveTargets = !parsed.HealTargets.empty();
        bool ok = true;
        if (haveGroup && !SimHeal::ParseGroup(parsed.HealGroup, groupSize, error))
            ok = false;
        else if (haveTargets && !SimHeal::ParseTargets(parsed.HealTargets, targets, error))
            ok = false;
        else if (haveGroup && haveTargets && !SimHeal::Validate(groupSize, targets, error))
            ok = false;
        else if (parsed.AllyMaxHealthTank < SimHeal::MIN_TARGET_MAX_HEALTH ||
            parsed.AllyMaxHealthDps < SimHeal::MIN_TARGET_MAX_HEALTH ||
            parsed.PinMaxHealth < SimHeal::MIN_TARGET_MAX_HEALTH)
        {
            error = Acore::StringFormat("AllyMaxHealth.Tank, AllyMaxHealth.Dps and PinMaxHealth must be at least {}",
                SimHeal::MIN_TARGET_MAX_HEALTH);
            ok = false;
        }
        else if (!(parsed.AllySpreadYards >= 0.0f && parsed.AllySpreadYards <= 25.0f))
        {
            error = "AllySpreadYards must be between 0 and 25";
            ok = false;
        }
        else if (parsed.DrainPulseMs < 100)
        {
            error = "DrainPulseMs must be at least 100";
            ok = false;
        }
        else if (!(parsed.DrainNoise >= 0.0f && parsed.DrainNoise <= 1.0f))
        {
            error = "DrainNoise must be between 0 and 1";
            ok = false;
        }

        if (!ok)
        {
            LOG_ERROR("server.dpssim", "mod-dpssim: SimProfile::Load() - '{}': {}.", path, error);
            return false;
        }
    }

    out = parsed;
    return true;
}
