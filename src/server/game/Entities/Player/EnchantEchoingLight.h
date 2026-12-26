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

#ifndef AZEROTHCORE_ENCHANT_ECHOING_LIGHT_H
#define AZEROTHCORE_ENCHANT_ECHOING_LIGHT_H

// Custom: classless enchants W3, Echoing Light (Smite Priest x Elemental; working name)
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 5, Smite Priest x Elemental). The spells
// are apps/dbc-tools/source/world/mystic_enchants_echoing_light.py, the scripts
// src/server/scripts/Custom/custom_enchant_echoing_light.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantEchoingLightTest.cpp).

#include "Define.h"

namespace MysticEnchants::EchoingLight
{
    // apps/dbc-tools/lib/mystic_enchants_w3/echoing_light.py
    enum Spells : uint32
    {
        SPELL_ECHOING_LIGHT_AURA = 226840,
    };
}

#endif
