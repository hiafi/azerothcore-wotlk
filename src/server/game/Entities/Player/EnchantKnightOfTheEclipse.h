/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef AZEROTHCORE_ENCHANT_KNIGHT_OF_THE_ECLIPSE_H
#define AZEROTHCORE_ENCHANT_KNIGHT_OF_THE_ECLIPSE_H

// Custom: classless enchants W6, Knight of the Eclipse
// (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md section 4 batch 6, Knight of the Eclipse). The
// spells are apps/dbc-tools/source/world/mystic_enchants_knight_of_the_eclipse.py, the scripts
// src/server/scripts/Custom/custom_enchant_knight_of_the_eclipse.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantKnightOfTheEclipseTest.cpp).
//
// Eclipse Strike (counts as Sinister Strike) is bound to Sinister Strike's talent scripts, and the exact-id sites in
// RogueMechanics.cpp read MysticEnchants::OriginalOf. Its hits enter Eclipse through
// MysticEnchants::Eclipse::TryTrigger (the talent's rules) and, during an Eclipse, give the matching Knight stacks; the next Wrath or Starfire cast spends
// them.

#include "Define.h"
#include "EnchantEclipse.h"
#include <optional>

class Player;
class Unit;

namespace MysticEnchants::KnightOfTheEclipse
{
    // apps/dbc-tools/lib/mystic_enchants_w6/knight_of_the_eclipse.py
    enum Spells : uint32
    {
        SPELL_KNIGHT_OF_THE_ECLIPSE_AURA = 227390,
        SPELL_ECLIPSE_STRIKE             = 227391,  // taught: counts as Sinister Strike
        SPELL_SOLAR_KNIGHT               = 227392,  // the next Wrath deals more, per stack
        SPELL_LUNAR_KNIGHT               = 227393,  // the next Starfire deals more, per stack
        SPELL_SINISTER_STRIKE            = 1752,
        SPELL_WRATH                      = 5176,
        SPELL_STARFIRE                   = 2912,
    };

    // Clauses (1-based, the order of ENCHANTS in knight_of_the_eclipse.py).
    constexpr uint8 CLAUSE_STRIKE = 1;      // Eclipse Strike (needs Sinister Strike)
    constexpr uint8 CLAUSE_ECLIPSE = 2;     // its hits trigger Eclipse (needs the Eclipse talent)
    constexpr uint8 CLAUSE_KNIGHT = 3;      // Solar and Lunar Knight (needs Wrath or Starfire)

    constexpr int32 KNIGHT_PCT_PER_STACK = 50;  // [start]; the buffs' EFFECT_0 value, read from the spell at the spend
    constexpr uint8 KNIGHT_MAX_STACKS = 2;

    // ---- pure rules ----

    // The side an Eclipse Strike hit tries at `now` (orchestrator default 7): the only ready side; when both are ready,
    // the side opposite the one entered last (the later limit); when neither was ever entered, Solar. None when no side
    // is ready (TryTrigger would refuse anyway). A side that is up is not checked here (TryTrigger refuses it).
    constexpr std::optional<Eclipse::Side> ChooseSide(Eclipse::Limits const& limits, uint32 now)
    {
        bool const solarReady = limits.solarReadyAt <= now;
        bool const lunarReady = limits.lunarReadyAt <= now;
        if (solarReady && lunarReady)
            return limits.solarReadyAt > limits.lunarReadyAt ? Eclipse::Side::Lunar : Eclipse::Side::Solar;
        if (solarReady)
            return Eclipse::Side::Solar;
        if (lunarReady)
            return Eclipse::Side::Lunar;
        return std::nullopt;
    }

    // The Knight an Eclipse Strike hit gives while an Eclipse is up (orchestrator default 8: every hit while that side
    // is up): Solar Eclipse gives Solar Knight, Lunar Eclipse Lunar Knight; 0 with neither.
    constexpr uint32 KnightDuring(bool solarUp, bool lunarUp)
    {
        if (solarUp)
            return SPELL_SOLAR_KNIGHT;
        if (lunarUp)
            return SPELL_LUNAR_KNIGHT;
        return 0;
    }

    // The Knight a cast of `originalId` (OriginalOf of the cast) spends: Wrath Solar Knight, Starfire Lunar Knight;
    // 0 for any other spell.
    constexpr uint32 KnightSpentBy(uint32 originalId)
    {
        switch (originalId)
        {
            case SPELL_WRATH:
                return SPELL_SOLAR_KNIGHT;
            case SPELL_STARFIRE:
                return SPELL_LUNAR_KNIGHT;
            default:
                return 0;
        }
    }

    // The damage factor of a cast that spent `stacks` Knight stacks of `pctPerStack` each: 1 + stacks x pct / 100.
    // The next cast spends every stack (2 stacks: +100%).
    constexpr float KnightMultiplier(uint8 stacks, int32 pctPerStack)
    {
        if (!stacks || pctPerStack <= 0)
            return 1.0f;
        return 1.0f + float(stacks) * float(pctPerStack) / 100.0f;
    }

    // ---- the world side (EnchantKnightOfTheEclipse.cpp) ----

    // Eclipse Strike's cast check: clause 1.
    bool CanCastStrike(Unit const* caster);

    // A landed Eclipse Strike on an enemy (not triggered): clause 2 tries the chosen Eclipse side, then clause 3 adds a
    // stack of the Knight of the Eclipse that is up.
    void OnStrikeHit(Player* player);

    // A Wrath or Starfire cast (or a twin), not triggered: removes the matching Knight and returns the damage factor
    // it was worth (1 with none, or without clause 3).
    float SpendKnight(Player* player, uint32 spellId);

    // The enchant aura's removal: the Knight stacks go.
    void Clear(Unit* unit);
}

#endif
