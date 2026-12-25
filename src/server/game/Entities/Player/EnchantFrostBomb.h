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

#ifndef AZEROTHCORE_ENCHANT_FROST_BOMB_H
#define AZEROTHCORE_ENCHANT_FROST_BOMB_H

// Custom: classless enchants W1, Frost Bomb (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 5). The spells are apps/dbc-tools/source/world/mystic_enchants_frost_bomb.py, the scripts
// src/server/scripts/Custom/custom_enchant_frost_bomb.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantFrostBombTest.cpp).

#include "Define.h"
#include "SpellAuraDefines.h"
#include <algorithm>

namespace MysticEnchants::FrostBomb
{
    // apps/dbc-tools/lib/mystic_enchants_w1/frost_bomb.py
    enum Spells : uint32
    {
        SPELL_FROST_BOMB_AURA           = 226540,   // the slotted enchant
        SPELL_FROST_BOMB                = 226541,   // taught: the bomb. EFFECT_0 counts the Water Elemental cuts made
        SPELL_FROST_BOMB_WAVE           = 226542,   // cast on the bomb's target
        SPELL_FROST_BOMB_BLAST          = 226543,   // cast at the bomb's place. EFFECT_1: the cuts it has left
        SPELL_FROST_BOMB_HASTE          = 226544,   // the haste stacks
        SPELL_FROSTBOLT                 = 116,
        SPELL_CONE_OF_COLD              = 120,
        SPELL_DEEP_FREEZE               = 44572,
        SPELL_SUMMON_WATER_ELEMENTAL    = 31687,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_BOMB             = 1,    // teaches Frost Bomb; the explosion
        CLAUSE_WAVE             = 2,    // Frostbolt, Cone of Cold and Deep Freeze send the waves
        CLAUSE_HASTE            = 3,    // haste per enemy hit
        CLAUSE_WATER_ELEMENTAL  = 4,    // Summon Water Elemental's cooldown cut per enemy hit
    };

    constexpr int32 WATER_ELEMENTAL_CUT_MS = 1000;   // per enemy hit
    constexpr int32 WATER_ELEMENTAL_MAX_CUTS = 10;   // per bomb: 10 sec

    // ---- pure rules ----

    // Whether a hit of `originalId` (MysticEnchants::OriginalOf of the spell) on the bomb's target sends a wave.
    constexpr bool SendsWave(uint32 originalId)
    {
        return originalId == SPELL_FROSTBOLT || originalId == SPELL_CONE_OF_COLD || originalId == SPELL_DEEP_FREEZE;
    }

    // Whether a cast that did not hit still sends a wave: Deep Freeze is only a stun, and a boss is immune to it
    // (CENSUS-W1-B item 3). Every other miss, and every miss of the other two, sends none.
    constexpr bool WaveDespiteMiss(uint32 originalId, bool immune)
    {
        return immune && originalId == SPELL_DEEP_FREEZE;
    }

    // Whether the bomb explodes when it is taken off this way: it expires, is dispelled (or stolen), or its target
    // dies. A recast explodes the old bomb itself, then removes it with AURA_REMOVE_BY_DEFAULT; so do an evade, a
    // despawn and the target leaving the map, which never explode.
    constexpr bool Explodes(AuraRemoveMode mode)
    {
        return mode == AURA_REMOVE_BY_EXPIRE || mode == AURA_REMOVE_BY_ENEMY_SPELL || mode == AURA_REMOVE_BY_DEATH;
    }

    // The Water Elemental cuts a bomb has left after `made`.
    constexpr int32 CutsLeft(int32 made)
    {
        return std::clamp<int32>(WATER_ELEMENTAL_MAX_CUTS - made, 0, WATER_ELEMENTAL_MAX_CUTS);
    }
}

#endif
