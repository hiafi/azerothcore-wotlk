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

#ifndef AZEROTHCORE_ENCHANT_VERDANT_CONVERGENCE_H
#define AZEROTHCORE_ENCHANT_VERDANT_CONVERGENCE_H

// Custom: classless enchants W2, Verdant Convergence
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 4, Verdant Convergence). The spells are
// apps/dbc-tools/source/world/mystic_enchants_verdant_convergence.py, the scripts
// src/server/scripts/Custom/custom_enchant_verdant_convergence.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantVerdantConvergenceTest.cpp).

#include "Define.h"

namespace MysticEnchants::VerdantConvergence
{
    // apps/dbc-tools/lib/mystic_enchants_w2/verdant_convergence.py
    enum Spells : uint32
    {
        SPELL_VERDANT_CONVERGENCE_AURA = 226620,
    };
}

#endif
