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

#ifndef AZEROTHCORE_ENCHANT_AMP_HAUNT_H
#define AZEROTHCORE_ENCHANT_AMP_HAUNT_H

// Custom: classless enchants W1, Gathering Dread (the Haunt amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3 (Haunt)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_haunt.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_haunt.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantAmpHauntTest.cpp).

#include "Define.h"

namespace MysticEnchants::AmpHaunt
{
    // apps/dbc-tools/lib/mystic_enchants_w1/amp_haunt.py
    enum Spells : uint32
    {
        SPELL_AMP_HAUNT_AURA    = 226940,
        SPELL_AMP_HAUNT_STORE   = 226941,   // hidden, on the caster: the periodic damage dealt to the haunted target
        SPELL_AMP_HAUNT_RELEASE = 226942,   // the Shadow damage released when Haunt ends
        SPELL_HAUNT             = 48181,    // a single-target aura: one per caster
    };

    constexpr uint8 CLAUSE = 1;

    constexpr int32 STORE_PCT = 15;

    // ---- pure rules ----

    // A periodic tick of the caster's is stored when it hit (`damage` is after every modifier, absorbed damage taken
    // out) a target that is still alive (the killing tick stores nothing) and holds the caster's Haunt.
    constexpr bool Stores(bool targetAlive, bool haunted, uint32 damage)
    {
        return targetAlive && haunted && damage > 0;
    }

    // The store after a tick of `damage`: the full damage is kept, the share is taken at the release.
    constexpr int32 AddToStore(int32 stored, uint32 damage)
    {
        int64 const sum = int64(stored > 0 ? stored : 0) + int64(damage);
        return sum >= 2147483647 ? 2147483647 : int32(sum);
    }

    // What the store releases.
    constexpr int32 ReleaseDamage(int32 stored)
    {
        return stored > 0 ? int32(int64(stored) * STORE_PCT / 100) : 0;
    }

    // Haunt ending: a recast (`reapplied`) releases, and so does every removal (expiry, dispel, Haunt moving to
    // another target) except the target's death.
    constexpr bool Releases(bool reapplied, bool targetDied)
    {
        return reapplied || !targetDied;
    }
}

#endif
