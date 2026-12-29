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

#ifndef AZEROTHCORE_ENCHANT_BLOOMING_GROWTH_H
#define AZEROTHCORE_ENCHANT_BLOOMING_GROWTH_H

// Custom: classless enchants W9, Blooming Growth (druid epic)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 5). The spells are
// apps/dbc-tools/source/world/mystic_enchants_blooming_growth.py, the scripts
// src/server/scripts/Custom/custom_enchant_blooming_growth.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantBloomingGrowthTest.cpp).

#include "Define.h"

class Player;
class Unit;

namespace MysticEnchants::BloomingGrowth
{
    // apps/dbc-tools/lib/mystic_enchants_w9/blooming_growth.py
    enum Spells : uint32
    {
        SPELL_BLOOMING_GROWTH_AURA = 228020,
        SPELL_BLOOMING_GROWTH_CRIT = 228021,    // the next Regrowth's direct heal is a critical strike, one charge
    };

    constexpr uint8 CLAUSE_SWIFTMEND = 1;   // Swiftmend: the critical Regrowth, and Nature's Grace's haste
    constexpr uint8 CLAUSE_SPREAD    = 2;   // a critical Regrowth puts its heal over time on allies nearby

    constexpr uint32 SPREAD_ALLIES = 3;
    constexpr float SPREAD_RANGE = 10.0f;   // yards around the ally healed

    // ---- pure rules ----

    // Which clause a landed heal answers to, 0 for none. `isSwiftmend`, `isRegrowth`: by OriginalOf.
    constexpr uint8 ClauseFor(bool isSwiftmend, bool isRegrowth, bool critical)
    {
        if (isSwiftmend)
            return CLAUSE_SWIFTMEND;

        return isRegrowth && critical ? CLAUSE_SPREAD : 0;
    }

    // ---- the world side (EnchantBloomingGrowth.cpp); the caller checks the clause ----

    void OnSwiftmend(Player* player);

    // Puts Regrowth's heal over time on up to SPREAD_ALLIES injured allies near `healed`, not on `healed` itself: those
    // without the player's Regrowth first, then the lowest health. One with more time left than a new one is passed
    // over.
    void SpreadRegrowth(Player* player, Unit* healed);
}

#endif
