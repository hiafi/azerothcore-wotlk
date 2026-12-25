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

#ifndef AZEROTHCORE_ENCHANT_AMP_SMITE_H
#define AZEROTHCORE_ENCHANT_AMP_SMITE_H

// Custom: classless enchants W1, Stoked Fire (the Smite amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3 (Smite)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_smite.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_smite.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantAmpSmiteTest.cpp).

#include "Define.h"

namespace MysticEnchants::AmpSmite
{
    // apps/dbc-tools/lib/mystic_enchants_w1/amp_smite.py
    enum Spells : uint32
    {
        SPELL_AMP_SMITE_AURA = 226970,  // EFFECT_0: the seconds each Smite takes off Holy Fire's cooldown
        SPELL_SMITE          = 585,     // single rank; a spell that counts as it (OriginalOf) cuts too
        SPELL_HOLY_FIRE      = 14914,   // single rank, alone in category 451; its cooldown is the one cut
    };

    constexpr uint8 CLAUSE = 1;

    // A finished cast cuts Holy Fire's cooldown when it is, or counts as, Smite (`original` is OriginalOf of its id).
    // Once per cast, hit or miss. The cut itself waits past the GCD like Molten Lash's
    // (AmpLavaLash::CutCooldownPastGcd).
    constexpr bool CutsHolyFire(uint32 original)
    {
        return original == SPELL_SMITE;
    }
}

#endif
