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

#ifndef AZEROTHCORE_ENCHANT_TWILIGHT_PARAGON_H
#define AZEROTHCORE_ENCHANT_TWILIGHT_PARAGON_H

// Custom: classless enchants W2, Twilight Paragon (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 4, Twilight Paragon). The spells are apps/dbc-tools/source/world/mystic_enchants_twilight_paragon.py, the
// scripts src/server/scripts/Custom/custom_enchant_twilight_paragon.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantTwilightParagonTest.cpp).

#include "Define.h"

namespace MysticEnchants::TwilightParagon
{
    // apps/dbc-tools/lib/mystic_enchants_w2/twilight_paragon.py
    enum Spells : uint32
    {
        SPELL_TWILIGHT_PARAGON_AURA = 226680,
    };
}

#endif
