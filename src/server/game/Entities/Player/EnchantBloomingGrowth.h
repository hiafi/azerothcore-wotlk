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

namespace MysticEnchants::BloomingGrowth
{
    // apps/dbc-tools/lib/mystic_enchants_w9/blooming_growth.py
    enum Spells : uint32
    {
        SPELL_BLOOMING_GROWTH_AURA = 228020,
    };
}

#endif
