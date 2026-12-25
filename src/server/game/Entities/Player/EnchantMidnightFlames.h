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

#ifndef AZEROTHCORE_ENCHANT_MIDNIGHT_FLAMES_H
#define AZEROTHCORE_ENCHANT_MIDNIGHT_FLAMES_H

// Custom: classless enchants W1, Midnight Flames (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 4, Midnight Flames). The spells are apps/dbc-tools/source/world/mystic_enchants_midnight_flames.py, the
// scripts src/server/scripts/Custom/custom_enchant_midnight_flames.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantMidnightFlamesTest.cpp).

#include "Define.h"
#include <algorithm>

class Unit;
class SpellInfo;

namespace MysticEnchants::MidnightFlames
{
    // apps/dbc-tools/lib/mystic_enchants_w1/midnight_flames.py
    enum Spells : uint32
    {
        SPELL_MIDNIGHT_FLAMES_AURA  = 226400,   // the slotted enchant; procs on the four DoTs' ticks
        SPELL_SHADOW_KINDLING       = 226401,   // the stacks on the target, per caster
        SPELL_PYROBLAST             = 11366,
        SPELL_CORRUPTION            = 172,
        SPELL_IMMOLATE              = 348,
        SPELL_CONFLAGRATE           = 17962,    // its DoT is the same spell's EFFECT_1
        SPELL_SHADOWFLAME_DOT       = 47960,    // the DoT of Shadowflame 47897, the one that ticks
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_KINDLING = 1,    // the ticks add Shadow Kindling, Pyroblast spends it
    };

    constexpr uint8 MAX_STACKS = 5;
    constexpr uint32 DIRECT_PCT_PER_STACK = 10;

    // ---- pure rules ----

    // Whether a tick of `spellId` (already mapped through OriginalOf) adds a stack.
    constexpr bool AddsKindling(uint32 spellId)
    {
        return spellId == SPELL_CORRUPTION || spellId == SPELL_IMMOLATE || spellId == SPELL_CONFLAGRATE ||
               spellId == SPELL_SHADOWFLAME_DOT;
    }

    // The percent more direct damage a Pyroblast deals that spends `stacks` (capped at MAX_STACKS).
    constexpr uint32 BonusPct(uint8 stacks)
    {
        return DIRECT_PCT_PER_STACK * std::min<uint32>(stacks, MAX_STACKS);
    }

    // ---- the world side (EnchantMidnightFlames.cpp) ----

    // A tick of `spellInfo` from `caster` hit `target`: adds a stack when the spell counts and the clause is active.
    // Returns whether a stack was added.
    bool OnTick(Unit* caster, Unit* target, SpellInfo const* spellInfo);

    // `caster`'s Pyroblast is about to hit `target`: the stacks to spend, 0 when there are none or the clause is off.
    // Removes them.
    uint8 SpendKindling(Unit* caster, Unit* target);
}

#endif
