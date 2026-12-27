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

#ifndef AZEROTHCORE_ENCHANT_BLOOD_AND_GUTS_H
#define AZEROTHCORE_ENCHANT_BLOOD_AND_GUTS_H

// Custom: classless enchants W4, Blood and Guts (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 4, Blood and Guts). The spells are apps/dbc-tools/source/world/mystic_enchants_blood_and_guts.py, the
// scripts src/server/scripts/Custom/custom_enchant_blood_and_guts.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantBloodAndGutsTest.cpp).

#include "Define.h"

namespace MysticEnchants::BloodAndGuts
{
    // apps/dbc-tools/lib/mystic_enchants_w4/blood_and_guts.py
    enum Spells : uint32
    {
        SPELL_BLOOD_AND_GUTS_AURA       = 227050,   // the enchant
        SPELL_BLOOD_AND_GUTS_DISEMBOWEL = 227051,   // taught: the rogue bleed finisher; Rogue::IsRogueBleed names it
        SPELL_BLOOD_AND_GUTS_SPLASH     = 227052,   // the Physical splash an Execute on a Disemboweled target sends

        SPELL_EXECUTE_DAMAGE            = 20647,    // Execute's damage (spell_warr_execute_fury casts it)
    };

    // The one clause: teaches Disembowel and makes Execute spend it (needs Execute and a rogue builder).
    constexpr uint8 CLAUSE = 1;

    constexpr uint8 MAX_COMBO_POINTS = 5;
    constexpr int32 SPLASH_PCT = 50;            // [start] of the Execute hit
    constexpr uint32 SPLASH_TARGETS = 5;        // other enemies
    constexpr float SPLASH_RADIUS = 8.0f;       // yards around the Execute's target

    // ---- pure rules ----

    // Disembowel's tick: its potency is one combo point's worth, so the tick is that times the points spent, 1 to 5.
    // A cast always spends at least 1 (the core's finisher check); a calculation without points (an aura added by a
    // GM) counts as 1.
    constexpr int32 TickAmount(int32 onePoint, uint8 points)
    {
        uint8 const spent = points < 1 ? 1 : (points > MAX_COMBO_POINTS ? MAX_COMBO_POINTS : points);
        return onePoint * int32(spent);
    }

    // The splash value: SPLASH_PCT of the Execute hit (after the caster's done bonuses and the main target's taken
    // modifiers, before armor and the crit) with the main target's taken modifiers divided out (`taken`, their
    // multiplier, 1 = none); each splash target applies its own. 0 when there is nothing to send.
    constexpr int32 SplashValue(int32 executeHit, float taken)
    {
        if (executeHit <= 0 || taken <= 0.0f)
            return 0;

        float const share = float(executeHit) / taken * float(SPLASH_PCT) / 100.0f;
        return share >= 1.0f ? int32(share + 0.5f) : 0;
    }

    // How many of the enemies found near the target are hit: at most SPLASH_TARGETS.
    constexpr uint32 SplashCount(uint32 found)
    {
        return found < SPLASH_TARGETS ? found : SPLASH_TARGETS;
    }
}

#endif
