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

#ifndef AZEROTHCORE_ENCHANT_BURNING_DARKNESS_H
#define AZEROTHCORE_ENCHANT_BURNING_DARKNESS_H

// Custom: classless enchants W1, Burning Darkness (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 5). The spells are apps/dbc-tools/source/world/mystic_enchants_burning_darkness.py, the scripts
// src/server/scripts/Custom/custom_enchant_burning_darkness.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantBurningDarknessTest.cpp).

#include "Define.h"
#include <algorithm>

class Unit;

namespace MysticEnchants::BurningDarkness
{
    // apps/dbc-tools/lib/mystic_enchants_w1/burning_darkness.py
    enum Spells : uint32
    {
        SPELL_BURNING_DARKNESS_AURA         = 226560,   // the slotted enchant; procs on periodic crits
        SPELL_BURNING_DARKNESS_SHADOWFLAME  = 226561,   // clause 1: Shadowflame's DoT +6 s (data only)
        SPELL_BURNING_DARKNESS_SHADOWBURN   = 226562,   // the stacks for the next Shadowburn
        SPELL_BURNING_DARKNESS_CONFLAGRATE  = 226563,   // the stacks for the next Conflagrate
        SPELL_PYROCLASM_R1                  = 18093,    // Pyroclasm's buffs, class set 0, no class bit
        SPELL_PYROCLASM_R2                  = 63243,
        SPELL_PYROCLASM_R3                  = 63244,
        SPELL_SHADOW_BOLT                   = 686,
        SPELL_UNSTABLE_AFFLICTION           = 30108,
        SPELL_CORRUPTION                    = 172,
        SPELL_SHADOWBURN_CAST               = 17877,    // Warlock::SPELL_SHADOWBURN is the debuff 29341
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_SHADOWFLAME      = 1,    // Shadowflame's DoT lasts longer (data)
        CLAUSE_PYROCLASM        = 2,    // Pyroclasm lasts longer
        CLAUSE_PYROCLASM_BONUS  = 3,    // Shadow Bolt and Unstable Affliction deal more during Pyroclasm
        CLAUSE_SHADOWBURN       = 4,    // the crits stack for the next Shadowburn
        CLAUSE_CONFLAGRATE      = 5,    // the crits stack for the next Conflagrate
    };

    constexpr int32 PYROCLASM_EXTRA_MS = 5000;
    constexpr int32 PYROCLASM_BONUS_PCT = 10;
    constexpr int32 STACK_PCT = 5;
    constexpr uint8 MAX_STACKS = 5;

    // ---- pure rules ----

    constexpr bool IsPyroclasmBuff(uint32 spellId)
    {
        return spellId == SPELL_PYROCLASM_R1 || spellId == SPELL_PYROCLASM_R2 || spellId == SPELL_PYROCLASM_R3;
    }

    // Whether a periodic crit of `originalId` (MysticEnchants::OriginalOf) adds the stacks.
    constexpr bool AddsStacks(uint32 originalId)
    {
        return originalId == SPELL_CORRUPTION || originalId == SPELL_UNSTABLE_AFFLICTION;
    }

    // Whether a hit of `originalId` gains the bonus while Pyroclasm is on the caster: Shadow Bolt's hit and Unstable
    // Affliction's ticks.
    constexpr bool GainsPyroclasmBonus(uint32 originalId)
    {
        return originalId == SPELL_SHADOW_BOLT || originalId == SPELL_UNSTABLE_AFFLICTION;
    }

    constexpr float PyroclasmMultiplier(bool pyroclasmOn)
    {
        return pyroclasmOn ? 1.0f + float(PYROCLASM_BONUS_PCT) / 100.0f : 1.0f;
    }

    // The spender's multiplier for the stacks held.
    constexpr float StackMultiplier(uint8 stacks)
    {
        return 1.0f + float(STACK_PCT * std::min<int32>(stacks, MAX_STACKS)) / 100.0f;
    }

    // Pyroclasm's new maximum when the enchant goes: a buff it lengthened (`maxDuration` at least the base plus the
    // bonus) loses the bonus, from the time left too; 0 means it ends now. -1: leave it.
    constexpr int32 TrimmedDuration(int32 baseDuration, int32 maxDuration, int32 duration)
    {
        if (baseDuration <= 0 || maxDuration < baseDuration + PYROCLASM_EXTRA_MS)
            return -1;
        return std::max<int32>(duration - PYROCLASM_EXTRA_MS, 0);
    }

    // ---- the world side (EnchantBurningDarkness.cpp) ----

    // The multiplier `caster`'s Conflagrate gains from the stacks for it, which it spends. 1 without the enchant, the
    // clause or a stack. Called from spell_warl_conflagrate's BeforeHit, after its hit and DoT checks, so a missed
    // Conflagrate keeps them; the multiplier goes into both the hit and the copied DoT.
    float SpendConflagrateStacks(Unit* caster);
}

#endif
