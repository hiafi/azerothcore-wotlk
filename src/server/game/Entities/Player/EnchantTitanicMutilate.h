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

#ifndef AZEROTHCORE_ENCHANT_TITANIC_MUTILATE_H
#define AZEROTHCORE_ENCHANT_TITANIC_MUTILATE_H

// Custom: classless enchants W4, Titanic Mutilate (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 5, Titanic Mutilate (epic)). The spells are apps/dbc-tools/source/world/mystic_enchants_titanic_mutilate.py,
// the scripts src/server/scripts/Custom/custom_enchant_titanic_mutilate.cpp. The pure rules take plain values, so they
// are unit tested without the world (src/test/server/game/Entities/EnchantTitanicMutilateTest.cpp).

#include "Define.h"
#include <cmath>

namespace MysticEnchants::TitanicMutilate
{
    // apps/dbc-tools/lib/mystic_enchants_w4/titanic_mutilate.py
    enum Spells : uint32
    {
        SPELL_TITANIC_MUTILATE_AURA     = 227170,
        SPELL_TITANIC_MUTILATE          = 227171,   // taught: counts as Mutilate 1329
        SPELL_TITANIC_MUTILATE_STRIKE   = 227172,   // its one strike: counts as Mutilate's main-hand hand 203827
    };

    constexpr uint8 CLAUSE_TITANIC_MUTILATE = 1;

    constexpr int32 BLEED_BONUS_PCT = 20;   // more against a target with any bleed you applied [start]

    // The strike's hit after the stock hand rescale: raised by 20% when the target carries a bleed the caster applied
    // (MysticEnchants::Bleeds::HasOwn).
    inline int32 StrikeDamage(int32 hit, bool ownBleedOnTarget)
    {
        if (hit <= 0 || !ownBleedOnTarget)
            return hit;

        return int32(std::lround(float(hit) * (1.0f + float(BLEED_BONUS_PCT) / 100.0f)));
    }
}

#endif
