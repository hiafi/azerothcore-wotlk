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

#ifndef AZEROTHCORE_ENCHANT_BLOOD_AND_GUTS_H
#define AZEROTHCORE_ENCHANT_BLOOD_AND_GUTS_H

// Custom: classless enchants W4, Blood and Guts (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 4, Blood and Guts). The spells are apps/dbc-tools/source/world/mystic_enchants_blood_and_guts.py, the
// scripts src/server/scripts/Custom/custom_enchant_blood_and_guts.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantBloodAndGutsTest.cpp).

#include "Define.h"

namespace MysticEnchants::BloodAndGuts
{
    // apps/dbc-tools/lib/mystic_enchants_w4/blood_and_guts.py
    enum Spells : uint32
    {
        SPELL_BLOOD_AND_GUTS_AURA = 227050,
        SPELL_BLOOD_AND_GUTS_DISEMBOWEL = 227051,  // reserved (W4 WP1): the rogue bleed finisher WP3 builds;
                                                   // Rogue::IsRogueBleed names it
    };
}

#endif
