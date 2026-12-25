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

// Custom: classless enchants W1, Molten Lash - pins the pure rules (EnchantAmpLavaLash.h). No Player or world is
// needed.

#include "EnchantAmpLavaLash.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAmpLavaLashTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(AmpLavaLash::SPELL_AMP_LAVA_LASH_AURA,
              226900u + 10u * (ENCHANT_AMP_LAVA_LASH - ENCHANT_AMP_SHADOW_BOLT));
}

// Only a Lava Lash crit cuts; the script passes OriginalOf, so Ice Lash 226361 arrives as 60103.
TEST(EnchantAmpLavaLashTest, OnlyALavaLashCritCuts)
{
    EXPECT_TRUE(AmpLavaLash::CutsCooldown(60103, true));
    EXPECT_FALSE(AmpLavaLash::CutsCooldown(60103, false));
    EXPECT_FALSE(AmpLavaLash::CutsCooldown(17364, true)); // Stormstrike
}

// No GCD running: the cut is now. A running GCD: the cut waits past it, by the CDH-GCD-FIX margin.
TEST(EnchantAmpLavaLashTest, TheCutWaitsPastARunningGcd)
{
    EXPECT_EQ(AmpLavaLash::CutDelayMs(0), 0u);
    EXPECT_EQ(AmpLavaLash::CutDelayMs(1), 101u);
    EXPECT_EQ(AmpLavaLash::CutDelayMs(1500), 1600u);
}

// A waiting cut reaches the cooldown it was earned on, also once it was shortened, never a new, later one.
TEST(EnchantAmpLavaLashTest, AWaitingCutKeepsToItsCooldown)
{
    using namespace std::chrono;
    system_clock::time_point const seen{ milliseconds(10000) };
    EXPECT_TRUE(AmpLavaLash::IsSameCooldown(seen, seen));
    EXPECT_TRUE(AmpLavaLash::IsSameCooldown(seen, seen - milliseconds(300)));    // Cooldown Haste's correction
    EXPECT_FALSE(AmpLavaLash::IsSameCooldown(seen, seen + milliseconds(4000)));  // cast again after a reset
}
}
