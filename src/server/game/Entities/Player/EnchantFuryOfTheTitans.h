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

#ifndef AZEROTHCORE_ENCHANT_FURY_OF_THE_TITANS_H
#define AZEROTHCORE_ENCHANT_FURY_OF_THE_TITANS_H

// Custom: classless enchants W4, Fury of the Titans (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 4, Fury of the Titans). The spells are
// apps/dbc-tools/source/world/mystic_enchants_fury_of_the_titans.py, the scripts
// src/server/scripts/Custom/custom_enchant_fury_of_the_titans.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantFuryOfTheTitansTest.cpp).

#include "Define.h"

namespace MysticEnchants::FuryOfTheTitans
{
    // apps/dbc-tools/lib/mystic_enchants_w4/fury_of_the_titans.py
    enum Spells : uint32
    {
        SPELL_FURY_OF_THE_TITANS_AURA = 227070,
    };

    // Clause 1 Titanic Strike (WP4), clause 2 the builder: Heroic Strike, Mortal Strike and Slam hits award 1 combo
    // point and the points follow the player (EnchantWarriorPoints.h). Neither has a requirement.
    constexpr uint8 CLAUSE_TITANIC_STRIKE = 1;
    constexpr uint8 CLAUSE_BUILDER = 2;
}

#endif
