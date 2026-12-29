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

#ifndef AZEROTHCORE_ENCHANT_OVERFLOW_H
#define AZEROTHCORE_ENCHANT_OVERFLOW_H

// Custom: classless enchants W9, Overflow (Restoration Druid x Restoration Shaman)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_overflow.py, the scripts
// src/server/scripts/Custom/custom_enchant_overflow.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantOverflowTest.cpp).

#include "Define.h"

class Player;

namespace MysticEnchants::Overflow
{
    // The clause (1-based, the order of the definitions).
    enum Clauses : uint8
    {
        CLAUSE_ENGINE = 1,  // Healing Touch casts give Flowing, the third gives Overflow for the next Chain Heal
    };

    // apps/dbc-tools/lib/mystic_enchants_w9/overflow.py
    enum Spells : uint32
    {
        SPELL_OVERFLOW_AURA = 227980,
        SPELL_FLOWING       = 227981,   // the count of Healing Touch casts, 15 s
        SPELL_OVERFLOW_BUFF = 227982,   // the next Chain Heal heals 50% more: one charge, spent by its spell_proc row
    };

    constexpr uint8 CASTS_PER_OVERFLOW = 3;

    // Whether a Healing Touch cast with `flowing` stacks up turns them into Overflow. Overflow itself does not matter:
    // casts while it is up count toward the next, which only renews it (one charge, never two).
    constexpr bool Overflows(uint8 flowing)
    {
        return flowing + 1 >= CASTS_PER_OVERFLOW;
    }

    // ---- the world side (EnchantOverflow.cpp) ----

    // `player` cast Healing Touch: one more Flowing, or Overflow in its place.
    void CountHealingTouch(Player* player);
}

#endif
