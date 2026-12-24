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

#ifndef AZEROTHCORE_ENCHANT_PURE_SHADOW_H
#define AZEROTHCORE_ENCHANT_PURE_SHADOW_H

// Custom: classless enchants P1, Pure Shadow and its three amplifiers
// (.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md). The spells are
// apps/dbc-tools/source/world/mystic_enchants_pure_shadow.py, the scripts
// src/server/scripts/Custom/custom_enchant_pure_shadow.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantPureShadowTest.cpp).

#include "Define.h"
#include <algorithm>
#include <cstddef>

class Player;

namespace MysticEnchants::PureShadow
{
    // apps/dbc-tools/lib/mystic_enchants_p1/pure_shadow.py
    enum Spells : uint32
    {
        SPELL_PURE_SHADOW_AURA          = 226220,
        SPELL_PURE_SHADOW_STACKS        = 226221,   // the visible stack: 10, 15 s
        SPELL_SHADOW_CRASH              = 226222,   // the burst Shadowfury spends 10 stacks on
        SPELL_DEEPENING_SHADOW_AURA     = 226240,
        SPELL_DEEPENING_SHADOW_STACKS   = 226241,   // +2% Shadow damage per stack
        SPELL_PIERCING_SHADOW_AURA      = 226260,
        SPELL_PIERCING_SHADOW_STACKS    = 226261,   // +1% Shadow critical strike chance per stack
        SPELL_QUICKENED_FURY_AURA       = 226280,
        SPELL_SHADOWFURY                = 30283,
    };

    // Each of the four enchants has one clause.
    constexpr uint8 CLAUSE = 1;

    constexpr uint8 MAX_STACKS = 10;                    // CumulativeAura of 226221
    constexpr int32 SHADOWFURY_REDUCTION_MS = 5000;     // Quickened Fury

    // The engine already scales a player's area damage by 10 / targets above this many targets
    // (Spell::DoAllEffectOnLaunchTarget).
    constexpr std::size_t AREA_DAMAGE_CAP_TARGETS = 10;

    // ---- pure rules ----

    constexpr bool CanSpend(uint8 stacks)
    {
        return stacks >= MAX_STACKS;
    }

    // One target's share of Shadow Crash, so that the `hit` targets it hits together take one full hit. `damage` is the
    // target's finished damage; the engine scaled it by `all` targets of the area, missed ones included.
    constexpr int32 SplitDamage(int32 damage, std::size_t all, std::size_t hit)
    {
        int64 const full = int64(damage) * int64(std::max(all, AREA_DAMAGE_CAP_TARGETS));
        return int32(full / int64(AREA_DAMAGE_CAP_TARGETS * std::max<std::size_t>(hit, 1)));
    }

    // ---- the player side (EnchantPureShadow.cpp) ----

    // One stack for a builder's cast, when the enchant is on and usable.
    void AddStack(Player* player);

    // Gives the buff of each amplifier that is on the stacks and the time left of Pure Shadow, and removes the others.
    void SyncAmplifiers(Player* player);
    void RemoveAmplifierStacks(Player* player);

    // Shadowfury was cast on (x, y, z): at 10 stacks Shadow Crash lands there and the stacks are gone.
    void OnShadowfury(Player* player, float x, float y, float z);

    // Shadowburn damaged an enemy (Quickened Fury).
    void OnShadowburnDamage(Player* player);
}

#endif
