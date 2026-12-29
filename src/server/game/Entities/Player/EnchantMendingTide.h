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

#ifndef AZEROTHCORE_ENCHANT_MENDING_TIDE_H
#define AZEROTHCORE_ENCHANT_MENDING_TIDE_H

// Custom: classless enchants W9, Mending Tide (shaman epic)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 5). The spells are
// apps/dbc-tools/source/world/mystic_enchants_mending_tide.py, the scripts
// src/server/scripts/Custom/custom_enchant_mending_tide.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantMendingTideTest.cpp).

#include "Define.h"

class Unit;

namespace MysticEnchants::MendingTide
{
    // apps/dbc-tools/lib/mystic_enchants_w9/mending_tide.py
    enum Spells : uint32
    {
        SPELL_MENDING_TIDE_AURA     = 228040,   // the slotted enchant; its proc row sees the player's own Riptides
        SPELL_MENDING_TIDES         = 228041,   // on the Riptide target: the waves
        SPELL_MENDING_TIDES_HEAL    = 228042,   // one wave's heal on one ally
        SPELL_MENDING_CHAINS        = 228043,   // more healing from the caster's Chain Heal
        SPELL_RIPTIDE               = 61295,
        SPELL_KEEP_RIPTIDE          = 202671,   // the Improved Chain Heal capstone's buff, shared
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_TIDES        = 1,    // Riptide starts Mending Tides
        CLAUSE_CHAINS       = 2,    // a wave gives Mending Chains
        CLAUSE_KEEP_RIPTIDE = 3,    // Riptide makes the next Chain Heal keep Riptide
    };

    constexpr uint32 TIDES_ALLIES = 5;          // besides the holder
    constexpr float TIDES_RANGE = 8.0f;
    // The amount of a Keep Riptide buff this enchant granted. Nothing reads the amount of that dummy and it is saved
    // with the aura, so it tells ours from one the talent earned.
    constexpr int32 KEEP_RIPTIDE_MARK = SPELL_MENDING_TIDE_AURA;

    // ---- pure rules ----

    // Whether the enchant takes a Keep Riptide buff of this amount with it when it comes off.
    constexpr bool IsOwnKeepRiptide(int32 amount)
    {
        return amount == KEEP_RIPTIDE_MARK;
    }

    // ---- the world side (EnchantMendingTide.cpp) ----

    // `player`'s own Riptide landed on `target`: Mending Tides, and the next Chain Heal keeps Riptide.
    void OnRiptide(Unit* player, Unit* target);

    // One wave of `shaman`'s Mending Tides on `holder`: the holder, hurt or not, and the most injured allies near it.
    // False once the enchant is no longer usable or the shaman is dead: the waves end.
    bool Wave(Unit* shaman, Unit* holder);

    // The enchant came off: Mending Tides ends, and the Keep Riptide buff goes if the enchant granted it. Mending
    // Chains runs out by itself.
    void Clear(Unit* player);
}

#endif
