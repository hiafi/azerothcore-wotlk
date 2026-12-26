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

#ifndef AZEROTHCORE_ENCHANT_WINTER_SOLSTICE_H
#define AZEROTHCORE_ENCHANT_WINTER_SOLSTICE_H

// Custom: classless enchants W2, Winter Solstice (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 4, Winter Solstice). The spells are apps/dbc-tools/source/world/mystic_enchants_winter_solstice.py, the
// scripts src/server/scripts/Custom/custom_enchant_winter_solstice.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantWinterSolsticeTest.cpp).

#include "Define.h"
#include <algorithm>

namespace MysticEnchants::WinterSolstice
{
    // apps/dbc-tools/lib/mystic_enchants_w2/winter_solstice.py
    enum Spells : uint32
    {
        SPELL_WINTER_SOLSTICE_AURA  = 226640,
        SPELL_WINTER_SKY            = 226641,   // the visible stacks: up to 5, 15 s
        SPELL_COMET                 = 226642,   // EFFECT_0 / EFFECT_1: one stack's damage; EFFECT_2: the stacks

        SPELL_FROSTBOLT             = 116,
        SPELL_ICE_LANCE             = 30455,
        SPELL_STARSURGE             = 200333,
        SPELL_FINGERS_OF_FROST_CHARGES = 74396,
    };

    constexpr uint8 CLAUSE_COMET = 1;
    constexpr uint8 CLAUSE_FINGERS = 2;

    constexpr uint8 MAX_STACKS = 5;
    constexpr uint8 STACKS_PER_CHARGE = 2;
    constexpr uint8 MAX_FINGERS_CHARGES = 2;    // Fingers of Frost's own cap (SpellInfoCorrections: ProcCharges 2)

    // ---- pure rules ----

    // What a direct hit does, by the spell it counts as (MysticEnchants::OriginalOf): Frostbolt and Ice Lance add a
    // stack, Starsurge (and Astral Plasma, which counts as it) spends them.
    enum class HitRole : uint8 { None, Builder, Spender };

    constexpr HitRole RoleOf(uint32 originalId)
    {
        switch (originalId)
        {
            case SPELL_FROSTBOLT:
            case SPELL_ICE_LANCE:
                return HitRole::Builder;
            case SPELL_STARSURGE:
                return HitRole::Spender;
            default:
                return HitRole::None;
        }
    }

    // The stacks a spend uses: every stack held, at most MAX_STACKS. 0: no Comet.
    constexpr uint8 StacksSpent(uint8 held)
    {
        return std::min(held, MAX_STACKS);
    }

    // The Comet's damage to one target from one stack's: `stacks` were spent.
    constexpr int32 CometDamage(int32 perStack, int32 stacks)
    {
        return perStack * std::clamp<int32>(stacks, 1, MAX_STACKS);
    }

    // The Fingers of Frost charges a spend earns: one per two stacks (5 stacks: 2).
    constexpr uint8 ChargesEarned(uint8 stacks)
    {
        return StacksSpent(stacks) / STACKS_PER_CHARGE;
    }

    // The charges after the gain: what was held (`before`, 0 without the aura) plus what was earned, at most the cap.
    // The gain itself (a cast of 74396) sets the charges to the cap, so a smaller result is set afterwards.
    constexpr uint8 ChargesAfterGain(uint8 before, uint8 earned)
    {
        return uint8(std::min<uint32>(uint32(before) + earned, MAX_FINGERS_CHARGES));
    }
}

#endif
