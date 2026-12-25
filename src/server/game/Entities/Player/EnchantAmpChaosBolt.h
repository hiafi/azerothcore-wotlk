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

#ifndef AZEROTHCORE_ENCHANT_AMP_CHAOS_BOLT_H
#define AZEROTHCORE_ENCHANT_AMP_CHAOS_BOLT_H

// Custom: classless enchants W1, Lingering Chaos (the Chaos Bolt amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3 (Chaos Bolt)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_chaos_bolt.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_chaos_bolt.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantAmpChaosBoltTest.cpp).

#include "Define.h"

class Unit;

namespace MysticEnchants::AmpChaosBolt
{
    // apps/dbc-tools/lib/mystic_enchants_w1/amp_chaos_bolt.py
    enum Spells : uint32
    {
        SPELL_AMP_CHAOS_BOLT_AURA = 226930,
    };

    constexpr uint8 CLAUSE = 1;

    constexpr int32 STOCK_BURN_PCT = 25;    // ApplyChaoticBurn's 0.25
    constexpr int32 BURN_PCT = 50;

    // ---- pure rules ----

    // The burn's damage per tick with the enchant, from the stock one (already divided by the target's taken
    // multiplier, which each tick applies again).
    constexpr int32 BoostedPerTick(int32 stockPerTick)
    {
        return int32(int64(stockPerTick) * BURN_PCT / STOCK_BURN_PCT);
    }

    // The ticks a periodic effect still pays, counted as the engine pays them: MaxDuration / amplitude whole ticks,
    // the leftover fraction folded into the last one (AuraEffect::GetFinalTickBonusMultiplier). `ticksDone` is
    // AuraEffect::GetTickNumber(). Chaotic Burn has no extra initial tick.
    constexpr float TicksLeft(int32 maxDuration, int32 amplitude, uint32 ticksDone)
    {
        if (amplitude <= 0 || maxDuration <= 0)
            return 0.0f;

        uint32 const whole = uint32(maxDuration / amplitude);
        if (ticksDone >= whole)
            return 0.0f;

        return float(maxDuration) / float(amplitude) - float(ticksDone);
    }

    // What a burn of `amount` per tick still had to deal. Like `amount`, it is before the target's taken multiplier,
    // so it is added to the new burn as is and the ticks apply that multiplier once.
    constexpr int32 Leftover(int32 amount, float ticksLeft)
    {
        if (amount <= 0 || ticksLeft <= 0.0f)
            return 0;

        float const left = float(amount) * ticksLeft;
        return left >= 2147483647.0f ? 2147483647 : int32(left);
    }

    // The new burn's damage per tick: its own share plus the old burn's leftover spread over its `ticks` (the same
    // count TicksLeft gives for a fresh burn).
    constexpr int32 RolledPerTick(int32 perTick, int32 leftover, float ticks)
    {
        if (leftover <= 0 || ticks <= 0.0f)
            return perTick;

        int64 const rolled = int64(perTick) + int64(float(leftover) / ticks);
        return rolled >= 2147483647 ? 2147483647 : int32(rolled);
    }

    // ---- hooks (EnchantAmpChaosBolt.cpp), from ApplyChaoticBurn (spell_warlock_destruction.cpp) ----

    // Before the new burn is cast: what the caster's burn on the target still had to deal. 0 without the clause.
    int32 BurnLeft(Unit const* caster, Unit const* target);

    // After it is cast: with the clause, the new burn deals BURN_PCT instead of STOCK_BURN_PCT and carries
    // `leftover`. `stockPerTick` is the amount ApplyChaoticBurn cast it with.
    void OnBurnCast(Unit const* caster, Unit* target, int32 stockPerTick, int32 leftover);
}

#endif
