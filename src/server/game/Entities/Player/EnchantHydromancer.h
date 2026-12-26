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

#ifndef AZEROTHCORE_ENCHANT_HYDROMANCER_H
#define AZEROTHCORE_ENCHANT_HYDROMANCER_H

// Custom: classless enchants W3, Hydromancer (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 4, Hydromancer). The spells are apps/dbc-tools/source/world/mystic_enchants_hydromancer.py, the scripts
// src/server/scripts/Custom/custom_enchant_hydromancer.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantHydromancerTest.cpp).

#include "Define.h"

namespace MysticEnchants::Hydromancer
{
    // apps/dbc-tools/lib/mystic_enchants_w3/hydromancer.py
    enum Spells : uint32
    {
        SPELL_HYDROMANCER_AURA  = 226760,   // the enchant; its proc row is a direct Nature hit (clause 3)
        SPELL_WATER_BOLT        = 226761,   // taught: counts as Frostbolt
        SPELL_WATER_NOVA        = 226762,   // taught: the blast, the pool and its 1 s pulse
        SPELL_DOUSE             = 226763,   // the debuff, one per caster
        SPELL_ELECTROCUTE       = 226764,   // the hit of a lightning spell that spends a Douse

        SPELL_LIGHTNING_BOLT    = 403,
        SPELL_CHAIN_LIGHTNING   = 421,
    };

    constexpr uint8 CLAUSE_WATER_BOLT = 1;  // Water Bolt (needs Frostbolt)
    constexpr uint8 CLAUSE_WATER_NOVA = 2;  // Water Nova (no requirement)
    constexpr uint8 CLAUSE_DOUSE = 3;       // Douse and Electrocute (needs Lightning Bolt or Chain Lightning)

    // ---- pure rules ----

    // The clause a taught spell needs to be cast (0: not one of this enchant's taught spells).
    constexpr uint8 ClauseOfTaught(uint32 spellId)
    {
        switch (spellId)
        {
            case SPELL_WATER_BOLT:
                return CLAUSE_WATER_BOLT;
            case SPELL_WATER_NOVA:
                return CLAUSE_WATER_NOVA;
            default:
                return 0;
        }
    }

    // A hit of this spell spends a Douse: Lightning Bolt or Chain Lightning (`originalId` is MysticEnchants::OriginalOf
    // of the first rank, so a taught twin counts), cast by the player. A triggered cast never does: Lightning
    // Overload's copies and the Forked Bolt copy carry their own ids, and they are triggered.
    constexpr bool SpendsDouse(uint32 originalId, bool triggered)
    {
        return !triggered && (originalId == SPELL_LIGHTNING_BOLT || originalId == SPELL_CHAIN_LIGHTNING);
    }
}

#endif
