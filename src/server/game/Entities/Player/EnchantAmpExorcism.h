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

#ifndef AZEROTHCORE_ENCHANT_AMP_EXORCISM_H
#define AZEROTHCORE_ENCHANT_AMP_EXORCISM_H

// Custom: classless enchants W3, Purging Fire (the Exorcism amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3c (Exorcism)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_exorcism.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_exorcism.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantAmpExorcismTest.cpp).

#include "Define.h"

namespace MysticEnchants::AmpExorcism
{
    // apps/dbc-tools/lib/mystic_enchants_w3/amp_exorcism.py
    enum Spells : uint32
    {
        SPELL_AMP_EXORCISM_AURA = 227020,
        SPELL_AMP_EXORCISM_BUFF = 227021,   // the next Exorcism is instant; removed by the next Exorcism cast
        SPELL_HOLY_FIRE         = 14914,    // single rank; a spell that counts as it (OriginalOf) grants too
        SPELL_EXORCISM          = 879,      // first rank; a spell that counts as it (OriginalOf) spends
    };

    constexpr uint8 CLAUSE = 1;

    // What one non-triggered harmful cast does to the buff.
    enum class CastEffect : uint8
    {
        None,
        Grant,      // Holy Fire: (re)apply the buff
        Spend,      // Exorcism: remove the buff
    };

    // ---- pure rules ----

    // `original` is OriginalOf of the cast's id. The proc row never sees a triggered cast.
    constexpr CastEffect OnCast(uint32 original)
    {
        if (original == SPELL_HOLY_FIRE)
            return CastEffect::Grant;
        if (original == SPELL_EXORCISM)
            return CastEffect::Spend;
        return CastEffect::None;
    }
}

#endif
