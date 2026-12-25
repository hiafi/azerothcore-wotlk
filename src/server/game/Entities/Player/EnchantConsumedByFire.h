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

#ifndef AZEROTHCORE_ENCHANT_CONSUMED_BY_FIRE_H
#define AZEROTHCORE_ENCHANT_CONSUMED_BY_FIRE_H

// Custom: classless enchants W1, Consumed by Fire (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 5). The spells are apps/dbc-tools/source/world/mystic_enchants_consumed_by_fire.py, the scripts
// src/server/scripts/Custom/custom_enchant_consumed_by_fire.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantConsumedByFireTest.cpp).

#include "Define.h"

class ProcEventInfo;
class Unit;

namespace MysticEnchants::ConsumedByFire
{
    // apps/dbc-tools/lib/mystic_enchants_w1/consumed_by_fire.py
    enum Spells : uint32
    {
        SPELL_CONSUMED_BY_FIRE_AURA             = 226500,
        SPELL_CONSUMED_BY_FIRE_HOT_STREAK_AURA  = 226501,   // clause 2: Soul Fire hits count toward Hot Streak
        SPELL_CONSUMED_BY_FIRE_KEEP_AURA        = 226502,   // clause 4: Soul Fire rolls the keep buff
        SPELL_CONSUMED_BY_FIRE_KEEP             = 226503,   // the visible buff: Backdraft loses no charges, 8 s
        SPELL_SOUL_FIRE                         = 6353,
        SPELL_IMMOLATE                          = 348,
        SPELL_PYROBLAST                         = 11366,
        SPELL_CORRUPTION                        = 172,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_IMMOLATE_BACKDRAFT   = 1,    // Immolate casts trigger Backdraft
        CLAUSE_HOT_STREAK           = 2,    // Soul Fire hits count toward Hot Streak
        CLAUSE_CORRUPTION           = 3,    // Pyroblast hits refresh Corruption
        CLAUSE_KEEP_BACKDRAFT       = 4,    // Soul Fire may keep Backdraft's charges for 8 s
    };

    // ---- pure rules ----

    // Each takes the original of the spell (MysticEnchants::OriginalOf), so a spell that counts as it does too.
    constexpr bool TriggersBackdraft(uint32 originalId) { return originalId == SPELL_IMMOLATE; }
    constexpr bool CountsTowardHotStreak(uint32 originalId) { return originalId == SPELL_SOUL_FIRE; }
    constexpr bool RollsKeep(uint32 originalId) { return originalId == SPELL_SOUL_FIRE; }
    constexpr bool RefreshesCorruption(uint32 originalId) { return originalId == SPELL_PYROBLAST; }
    constexpr bool IsCorruption(uint32 originalId) { return originalId == SPELL_CORRUPTION; }

    // A Backdraft charge is spent unless the keep buff is up and the clause is active.
    constexpr bool SpendsBackdraftCharge(bool keepBuff, bool clauseActive) { return !(keepBuff && clauseActive); }

    // ---- the world side (EnchantConsumedByFire.cpp) ----

    // Clause 1, called first in spell_warl_backdraft's CheckProc (after its triggered check): whether this cast is
    // the owner's Immolate and the clause is active. False for everyone else, so Backdraft is unchanged for them.
    bool ImmolateTriggersBackdraft(Unit const* owner, ProcEventInfo& eventInfo);
}

#endif
