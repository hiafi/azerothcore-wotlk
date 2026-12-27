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

#ifndef AZEROTHCORE_ENCHANT_WIND_RAGER_H
#define AZEROTHCORE_ENCHANT_WIND_RAGER_H

// Custom: classless enchants W4, Wind Rager (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md section
// 4 batch 4, Wind Rager). The spells are apps/dbc-tools/source/world/mystic_enchants_wind_rager.py, the scripts
// src/server/scripts/Custom/custom_enchant_wind_rager.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantWindRagerTest.cpp).

#include "Define.h"

class Player;
class Unit;

namespace MysticEnchants::WindRager
{
    // apps/dbc-tools/lib/mystic_enchants_w4/wind_rager.py
    enum Spells : uint32
    {
        SPELL_WIND_RAGER_AURA           = 227130,   // the slotted enchant; its proc row grants Calm Before the Storm
        SPELL_WIND_STRIKE               = 227131,   // taught: the main-hand strike
        SPELL_WIND_STRIKE_OFF_HAND      = 227132,
        SPELL_HURRICANE_STRIKE          = 227133,   // taught: the main-hand strike; needs a Calm charge
        SPELL_HURRICANE_STRIKE_OFF_HAND = 227134,
        SPELL_CALM_BEFORE_THE_STORM     = 227135,   // the charges, up to 2
        SPELL_RISING_WINDS              = 227136,   // the stacks, up to 10
        SPELL_RAMPANT_TORNADO           = 227137,   // 6 sec on the warrior, a tick every second
        SPELL_RAMPANT_TORNADO_DAMAGE    = 227138,
        SPELL_WHIRLWIND                 = 1680,     // its off hand 44949 is a separate triggered spell
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_WIND_STRIKE      = 1,    // teaches Wind Strike
        CLAUSE_HURRICANE_STRIKE = 2,    // teaches Hurricane Strike; Calm Before the Storm charges
        CLAUSE_RISING_WINDS     = 3,    // Rising Winds and Rampant Tornado (needs Whirlwind)
    };

    constexpr uint8 CALM_MAX = 2;                       // in the data too: 227135 CumulativeAura
    constexpr uint8 RISING_WINDS_PER_WHIRLWIND = 2;
    constexpr uint8 RISING_WINDS_PER_STRIKE_HIT = 1;
    constexpr uint8 RISING_WINDS_AT = 10;               // in the data too: 227136 CumulativeAura

    // ---- pure rules ----

    // The clause that lets the taught `spellId` be cast, or 0 for any other spell.
    constexpr uint8 ClauseOfTaught(uint32 spellId)
    {
        switch (spellId)
        {
            case SPELL_WIND_STRIKE:
                return CLAUSE_WIND_STRIKE;
            case SPELL_HURRICANE_STRIKE:
                return CLAUSE_HURRICANE_STRIKE;
            default:
                return 0;
        }
    }

    // The off-hand strike the button `spellId` casts, or 0.
    constexpr uint32 OffHandOf(uint32 spellId)
    {
        switch (spellId)
        {
            case SPELL_WIND_STRIKE:
                return SPELL_WIND_STRIKE_OFF_HAND;
            case SPELL_HURRICANE_STRIKE:
                return SPELL_HURRICANE_STRIKE_OFF_HAND;
            default:
                return 0;
        }
    }

    // Whether a landed hit of `spellId` is a Wind Strike or Hurricane Strike hand (1 Rising Winds each).
    constexpr bool IsStrikeHand(uint32 spellId)
    {
        return ClauseOfTaught(spellId) != 0 || spellId == SPELL_WIND_STRIKE_OFF_HAND ||
            spellId == SPELL_HURRICANE_STRIKE_OFF_HAND;
    }

    // Whether a direct Physical hit may grant a Calm Before the Storm charge with `held` charges up.
    constexpr bool CanGainCalm(uint8 held)
    {
        return held < CALM_MAX;
    }

    // Rising Winds after `gain` more on `current`: at RISING_WINDS_AT they unleash a tornado and the rest carries
    // over.
    struct RisingWindsGain
    {
        uint8 stacks;
        bool tornado;
    };

    constexpr RisingWindsGain AfterGain(uint8 current, uint8 gain)
    {
        uint32 const total = uint32(current) + gain;
        if (total < RISING_WINDS_AT)
            return { uint8(total), false };

        uint32 const rest = total - RISING_WINDS_AT;
        return { uint8(rest < RISING_WINDS_AT ? rest : RISING_WINDS_AT - 1), true };
    }

    // ---- the world side (EnchantWindRager.cpp) ----

    // `warrior` gains `gain` Rising Winds while clause 3 is active; at 10 a Rampant Tornado.
    void AddRisingWinds(Player* warrior, uint8 gain);

    // The Calm Before the Storm charges `unit` holds.
    uint8 CalmCharges(Unit const* unit);

    // One more charge (the proc of the enchant aura), refreshing them.
    void GrantCalm(Player* warrior);

    // A Hurricane Strike spends one charge.
    void SpendCalm(Player* warrior);

    // The enchant came off: Calm Before the Storm, Rising Winds and Rampant Tornado go.
    void Clear(Unit* unit);
}

#endif
