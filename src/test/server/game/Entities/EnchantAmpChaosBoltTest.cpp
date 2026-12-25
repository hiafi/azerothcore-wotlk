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

// Custom: classless enchants W1, Lingering Chaos - pins the pure rules (EnchantAmpChaosBolt.h). No Player or world is
// needed.

#include "EnchantAmpChaosBolt.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAmpChaosBoltTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(AmpChaosBolt::SPELL_AMP_CHAOS_BOLT_AURA,
              226900u + 10u * (ENCHANT_AMP_CHAOS_BOLT - ENCHANT_AMP_SHADOW_BOLT));
}

TEST(EnchantAmpChaosBoltTest, TheBurnDealsHalfInsteadOfAQuarter)
{
    EXPECT_EQ(AmpChaosBolt::BoostedPerTick(100), 200);
    EXPECT_EQ(AmpChaosBolt::BoostedPerTick(0), 0);
}

TEST(EnchantAmpChaosBoltTest, TicksLeftCountTheFoldedFraction)
{
    // 6 s at 2 s: three whole ticks.
    EXPECT_FLOAT_EQ(AmpChaosBolt::TicksLeft(6000, 2000, 0), 3.0f);
    EXPECT_FLOAT_EQ(AmpChaosBolt::TicksLeft(6000, 2000, 2), 1.0f);
    EXPECT_FLOAT_EQ(AmpChaosBolt::TicksLeft(6000, 2000, 3), 0.0f);
    // Hasted to 1.6 s: three whole ticks, the third paying 1.75 (the leftover 0.75 is folded into it).
    EXPECT_FLOAT_EQ(AmpChaosBolt::TicksLeft(6000, 1600, 0), 3.75f);
    EXPECT_FLOAT_EQ(AmpChaosBolt::TicksLeft(6000, 1600, 2), 1.75f);
    EXPECT_FLOAT_EQ(AmpChaosBolt::TicksLeft(6000, 1600, 3), 0.0f);
    EXPECT_FLOAT_EQ(AmpChaosBolt::TicksLeft(6000, 0, 0), 0.0f);
}

TEST(EnchantAmpChaosBoltTest, TheOldBurnsRestRollsIntoTheNewTicks)
{
    // An old burn of 300 a tick with one of three ticks paid has 600 left; the new one of 200 over 3 ticks carries it.
    int32 const left = AmpChaosBolt::Leftover(300, AmpChaosBolt::TicksLeft(6000, 2000, 1));
    EXPECT_EQ(left, 600);
    EXPECT_EQ(AmpChaosBolt::RolledPerTick(200, left, 3.0f), 400);
    // Paid out in full: nothing left, the new burn is its own share.
    EXPECT_EQ(AmpChaosBolt::Leftover(300, AmpChaosBolt::TicksLeft(6000, 2000, 3)), 0);
    EXPECT_EQ(AmpChaosBolt::RolledPerTick(200, 0, 3.0f), 200);
}

TEST(EnchantAmpChaosBoltTest, NothingIsLostOrDoubledAcrossTheRoll)
{
    // Hasted ticks: the new burn's total is its own share plus exactly what the old one had left.
    float const ticks = AmpChaosBolt::TicksLeft(6000, 1500, 0);       // 4 ticks
    int32 const left = AmpChaosBolt::Leftover(250, AmpChaosBolt::TicksLeft(6000, 1500, 1));   // 3 x 250
    int32 const perTick = AmpChaosBolt::RolledPerTick(100, left, ticks);
    EXPECT_EQ(left, 750);
    EXPECT_EQ(perTick, 100 + 750 / 4);
    EXPECT_NEAR(float(perTick) * ticks, 100.0f * ticks + 750.0f, 4.0f);
}
}
