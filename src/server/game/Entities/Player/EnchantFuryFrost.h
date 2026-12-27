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

#ifndef AZEROTHCORE_ENCHANT_FURY_FROST_H
#define AZEROTHCORE_ENCHANT_FURY_FROST_H

// Custom: classless enchants W4, Glacial Fury (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 5, Fury x Frost Mage (epic)). The spells are apps/dbc-tools/source/world/mystic_enchants_fury_frost.py, the
// scripts src/server/scripts/Custom/custom_enchant_fury_frost.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantFuryFrostTest.cpp).

#include "Define.h"
#include <cmath>

namespace MysticEnchants::FuryFrost
{
    // apps/dbc-tools/lib/mystic_enchants_w4/fury_frost.py
    enum Spells : uint32
    {
        SPELL_FURY_FROST_AURA       = 227190,
        SPELL_BLOODTHIRST           = 23881,
        SPELL_WHIRLWIND             = 1680,
        SPELL_ICE_LANCE             = 30455,
        SPELL_FINGERS_OF_FROST      = 74396,    // the charges (2, 15 s), as Ice Lash grants them
        SPELL_FINGERS_OF_FROST_R1   = 44543,    // the mage talent, first rank
    };

    // Clauses (1-based, the order of ENCHANTS in fury_frost.py).
    constexpr uint8 CLAUSE_FINGERS = 1;     // Bloodthirst and Whirlwind hits: 20% to give Fingers of Frost
    constexpr uint8 CLAUSE_ENRAGE = 2;      // Fingers of Frost Ice Lance credits Enrage; Enraged Ice Lance

    constexpr float FINGERS_CHANCE_PCT = 20.0f;     // per cast, on its first landed target [start]
    constexpr int32 ENRAGE_CREDIT_RAGE = 15;        // [start]
    constexpr int32 POWER_PER_RAGE = 10;            // Warrior::AddRagePaid takes power units

    // The power units an Ice Lance credits to the Enrage meter: a real cast (not triggered) that began with Fingers of
    // Frost on the caster. Warrior::AddRagePaid itself does nothing without an Enrage rank.
    constexpr int32 EnrageCreditPower(bool hadFingers, bool triggered)
    {
        return hadFingers && !triggered ? ENRAGE_CREDIT_RAGE * POWER_PER_RAGE : 0;
    }

    // Ice Lance's hit while Enraged: raised by the Enrage bonus percent (Warrior::GetEnrageBonusPct). A bonus of 0 or
    // less leaves the hit as it is.
    inline int32 EnragedHit(int32 hit, float bonusPct)
    {
        if (hit <= 0 || bonusPct <= 0.0f)
            return hit;

        return int32(std::lround(float(hit) * (1.0f + bonusPct / 100.0f)));
    }
}

#endif
