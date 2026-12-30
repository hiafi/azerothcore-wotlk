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

#ifndef AZEROTHCORE_ENCHANT_THERMAL_VOID_H
#define AZEROTHCORE_ENCHANT_THERMAL_VOID_H

// Custom: classless enchants W11, Thermal Void (Frost mage tank)
// (.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_thermal_void.py, the scripts
// src/server/scripts/Custom/custom_enchant_thermal_void.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantThermalVoidTest.cpp).

#include "Define.h"

namespace MysticEnchants::ThermalVoid
{
    // apps/dbc-tools/lib/mystic_enchants_w11/thermal_void.py
    enum Spells : uint32
    {
        SPELL_THERMAL_VOID_AURA = 228320,
    };

    // The clauses, 1-based (IsClauseActive).
    enum Clauses : uint8
    {
        CLAUSE_CLOTH       = 1,    // the cloth armor, under Ice Armor
        CLAUSE_STORM       = 2,    // Snowstorm, Clad in Frost and Ice Barrier's recast
        CLAUSE_FROST_BLAST = 3,    // Frost Blast
    };
}

#endif
