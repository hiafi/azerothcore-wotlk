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

#ifndef AZEROTHCORE_ENCHANT_PURE_SHADOW_H
#define AZEROTHCORE_ENCHANT_PURE_SHADOW_H

// Custom: classless enchants P1, Pure Shadow and its three amplifiers
// (.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md). The spells are
// apps/dbc-tools/source/world/mystic_enchants_pure_shadow.py, the scripts
// src/server/scripts/Custom/custom_enchant_pure_shadow.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantPureShadowTest.cpp).

#include "Define.h"

namespace MysticEnchants::PureShadow
{
    // apps/dbc-tools/lib/mystic_enchants_p1/pure_shadow.py
    enum Spells : uint32
    {
        SPELL_PURE_SHADOW_AURA      = 226220,
        SPELL_DEEPENING_SHADOW_AURA = 226240,
        SPELL_PIERCING_SHADOW_AURA  = 226260,
        SPELL_QUICKENED_FURY_AURA   = 226280,
    };
}

#endif
