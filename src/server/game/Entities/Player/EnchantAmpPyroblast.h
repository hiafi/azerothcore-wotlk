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
#ifndef AZEROTHCORE_ENCHANT_AMP_PYROBLAST_H
#define AZEROTHCORE_ENCHANT_AMP_PYROBLAST_H

// Custom: classless enchants W2, Spreading Flame (the Pyroblast amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3b (Pyroblast)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_pyroblast.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_pyroblast.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantAmpPyroblastTest.cpp).

#include "Define.h"
#include <algorithm>
#include <cstddef>

namespace MysticEnchants::AmpPyroblast
{
    // apps/dbc-tools/lib/mystic_enchants_w2/amp_pyroblast.py
    enum Spells : uint32
    {
        SPELL_AMP_PYROBLAST_AURA = 226990,
        SPELL_PYROBLAST          = 11366,   // single rank; a spell that counts as it (OriginalOf) spreads too
    };

    constexpr uint8 CLAUSE = 1;
    constexpr std::size_t MAX_SPREAD_TARGETS = 2;
    constexpr float SPREAD_RADIUS = 8.0f;

    // ---- pure rules ----

    // A landed hit spreads its burn when it is, or counts as, Pyroblast (`original` is OriginalOf of its id). The
    // proc row never sees a triggered cast, and a spread (AddAura) is no cast at all, so a spread never spreads.
    constexpr bool Spreads(uint32 original)
    {
        return original == SPELL_PYROBLAST;
    }

    // How many of `candidates` enemies (other than the target, already filtered) get the burn: the nearest, up to 2.
    constexpr std::size_t SpreadCount(std::size_t candidates)
    {
        return std::min(candidates, MAX_SPREAD_TARGETS);
    }
}

#endif
