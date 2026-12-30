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

#ifndef AZEROTHCORE_ENCHANT_ENERGY_DRAIN_H
#define AZEROTHCORE_ENCHANT_ENERGY_DRAIN_H

// Custom: classless enchants W10, "costs mana as usual and also drains energy" (census-w10/WP1-REPORT.md): a spell has
// one power type, so its script takes the energy. It takes what is left when that is less than the cost, so it never
// refuses the cast. It announces nothing: "energy reached 0" has one notice point of its own, whatever emptied it.

#include "Define.h"
#include <algorithm>

class Unit;

namespace MysticEnchants::EnergyDrain
{
    // ---- pure rules ----

    // What a drain of `cost` takes from `energy`: the cost, or what is left.
    constexpr int32 Taken(int32 energy, int32 cost)
    {
        return std::clamp(cost, 0, std::max(energy, 0));
    }

    // ---- the world side (EnchantEnergyDrain.cpp) ----

    // Takes up to `cost` energy from `unit` and returns how much it took. No cost modifier applies. The energy shown is
    // whole: a cost is given in points.
    int32 Drain(Unit* unit, int32 cost);
}

#endif
