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

#ifndef AZEROTHCORE_ENCHANT_FINGERS_OF_DEATH_H
#define AZEROTHCORE_ENCHANT_FINGERS_OF_DEATH_H

// Custom: classless enchants W1, Fingers of Death (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 4, Fingers of Death). The spells are apps/dbc-tools/source/world/mystic_enchants_fingers_of_death.py, the
// scripts src/server/scripts/Custom/custom_enchant_fingers_of_death.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantFingersOfDeathTest.cpp).

#include "Define.h"

namespace MysticEnchants::FingersOfDeath
{
    // apps/dbc-tools/lib/mystic_enchants_w1/fingers_of_death.py
    enum Spells : uint32
    {
        SPELL_FINGERS_OF_DEATH_AURA     = 226480,
        SPELL_FINGERS_OF_DEATH_CHARGES  = 226481,   // the visible charges (stacks): 2, 15 s
        SPELL_SHADOW_LANCE              = 226482,
        SPELL_HUNGERING_TOUCH           = 226483,   // the visible Vampiric Touch bonus (stacks): 25% each, up to 2

        SPELL_ICE_LANCE                 = 30455,
    };

    constexpr uint8 CLAUSE_LANCE = 1;
    constexpr uint8 CLAUSE_VAMPIRIC_TOUCH = 2;

    constexpr uint8 GRANTED_CHARGES = 2;

    // ---- pure rules ----

    // Gaining Fingers of Frost sets the charges to GRANTED_CHARGES, whatever was left. An Ice Lance with a charge
    // spends one and launches a Shadow Lance; at 0 the charges are gone.
    constexpr uint8 ChargesAfterSpend(uint8 charges)
    {
        return charges ? charges - 1 : 0;
    }
}

#endif
