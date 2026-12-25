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

#ifndef AZEROTHCORE_ENCHANT_AMP_FROSTBOLT_H
#define AZEROTHCORE_ENCHANT_AMP_FROSTBOLT_H

// Custom: classless enchants W1, Quickening Frost (the Frostbolt amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3 (Frostbolt)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_frostbolt.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_frostbolt.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantAmpFrostboltTest.cpp).

#include "Define.h"

namespace MysticEnchants::AmpFrostbolt
{
    // apps/dbc-tools/lib/mystic_enchants_w1/amp_frostbolt.py
    enum Spells : uint32
    {
        SPELL_AMP_FROSTBOLT_AURA = 226920,
        SPELL_AMP_FROSTBOLT_BUFF = 226921,  // one charge: the next Frostbolt casts 25% faster
        SPELL_FROSTBOLT          = 116,     // single rank; a spell that counts as it (OriginalOf) grants too
    };

    constexpr uint8 CLAUSE = 1;

    // A cast grants the buff when it crit and is, or counts as, Frostbolt (`original` is OriginalOf of its id).
    constexpr bool GrantsBuff(uint32 original, bool crit)
    {
        return crit && original == SPELL_FROSTBOLT;
    }
}

#endif
