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

#ifndef AZEROTHCORE_ENCHANT_HOT_HANDS_H
#define AZEROTHCORE_ENCHANT_HOT_HANDS_H

// Custom: classless enchants W1, Hot Hands (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section
// 4, Hot Hands). The spells are apps/dbc-tools/source/world/mystic_enchants_hot_hands.py, the scripts
// src/server/scripts/Custom/custom_enchant_hot_hands.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantHotHandsTest.cpp).

#include "Define.h"

class Unit;

namespace MysticEnchants::HotHands
{
    // apps/dbc-tools/lib/mystic_enchants_w1/hot_hands.py
    enum Spells : uint32
    {
        SPELL_HOT_HANDS_AURA            = 226420,   // EFFECT_0: the percent of the Mastery bonus taken away
        SPELL_HOT_HANDS_FREE_PYROBLAST  = 226421,   // hidden SPELLMOD_COST -100% on Pyroblast, lives with 48108
        SPELL_PYROBLAST                 = 11366,
        SPELL_HOT_STREAK_PROC           = 48108,    // the instant, always-critical Pyroblast buff
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_ENGINE = 1,  // Pyroblast counts toward Hot Streak, the Hot Streak Pyroblast is free, Mastery cut
    };

    constexpr int32 DEFAULT_MASTERY_CUT_PCT = 50;  // the aura's EFFECT_0 when it cannot be read

    // ---- pure rules ----

    // What Hot Streak's Mastery bonus to Pyroblast is multiplied by: 1 without the enchant, (100 - cut) / 100 with
    // it. The cut is clamped to 0-100, so the bonus never turns negative.
    constexpr float MasteryFactor(bool active, int32 cutPct)
    {
        if (!active)
            return 1.0f;
        int32 const cut = cutPct < 0 ? 0 : (cutPct > 100 ? 100 : cutPct);
        return float(100 - cut) / 100.0f;
    }

    // Whether a direct hit counts toward Hot Streak: the player's Pyroblast (or a spell that counts as it).
    constexpr bool CountsTowardHotStreak(uint32 originalId)
    {
        return originalId == SPELL_PYROBLAST;
    }

    // ---- the world side (EnchantHotHands.cpp) ----

    // The factor for `caster`'s Hot Streak Pyroblast (spell_mage_pyroblast's Mastery snapshot): 1 unless the enchant's
    // clause is active, then the aura's EFFECT_0 cut. 1 for a null unit and on the Classic realm.
    float MasteryFactor(Unit const* caster);
}

#endif
