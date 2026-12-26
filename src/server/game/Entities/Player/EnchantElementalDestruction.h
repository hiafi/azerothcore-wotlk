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

#ifndef AZEROTHCORE_ENCHANT_ELEMENTAL_DESTRUCTION_H
#define AZEROTHCORE_ENCHANT_ELEMENTAL_DESTRUCTION_H

// Custom: classless enchants W3, Elemental Destruction
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 4, Elemental Destruction). The spells
// are apps/dbc-tools/source/world/mystic_enchants_elemental_destruction.py, the scripts
// src/server/scripts/Custom/custom_enchant_elemental_destruction.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantElementalDestructionTest.cpp).

#include "Define.h"

namespace MysticEnchants::ElementalDestruction
{
    // apps/dbc-tools/lib/mystic_enchants_w3/elemental_destruction.py
    enum Spells : uint32
    {
        SPELL_ELEMENTAL_DESTRUCTION_AURA    = 226780,   // the enchant
        SPELL_ENERGY_BOLT                   = 226781,   // taught: counts as Lightning Bolt, 1 combo point
        SPELL_ELEMENTAL_IMMOLATION          = 226782,   // taught: counts as Immolate, a finisher

        SPELL_LIGHTNING_BOLT                = 403,
        SPELL_IMMOLATE                      = 348,
    };

    constexpr uint8 CLAUSE_ENERGY_BOLT = 1;     // Energy Bolt (needs Lightning Bolt)
    constexpr uint8 CLAUSE_IMMOLATION = 2;      // Elemental Immolation (needs Immolate)

    constexpr uint8 MAX_COMBO_POINTS = 5;

    // ---- pure rules ----

    // The clause a taught spell needs to be cast (0: not one of this enchant's taught spells).
    constexpr uint8 ClauseOfTaught(uint32 spellId)
    {
        switch (spellId)
        {
            case SPELL_ENERGY_BOLT:
                return CLAUSE_ENERGY_BOLT;
            case SPELL_ELEMENTAL_IMMOLATION:
                return CLAUSE_IMMOLATION;
            default:
                return 0;
        }
    }

    // Elemental Immolation's hit and DoT tick: its potency is one combo point's worth, so each is that times the
    // points spent, 1 to 5. A cast always spends at least 1 (the core's finisher check); a calculation without points
    // (an aura added by a GM) counts as 1.
    constexpr int32 FinisherAmount(int32 onePoint, uint8 points)
    {
        uint8 const spent = points < 1 ? 1 : (points > MAX_COMBO_POINTS ? MAX_COMBO_POINTS : points);
        return onePoint * int32(spent);
    }
}

#endif
