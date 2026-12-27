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

// Custom: classless enchants W4, Blood for the Blood God - pins the pure rules (EnchantBloodForTheBloodGod.h). No
// Player or world is needed.

#include "EnchantBloodForTheBloodGod.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantBloodForTheBloodGodTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(BloodForTheBloodGod::SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA,
              227030u + 20u * (ENCHANT_BLOOD_FOR_THE_BLOOD_GOD - ENCHANT_MASTER_OF_SHADOWS));
    EXPECT_EQ(BloodForTheBloodGod::SPELL_BATHE_IN_BLOOD, 227151u);
    EXPECT_EQ(BloodForTheBloodGod::SPELL_FAVOUR_OF_THE_SOULFLAYER, 227152u);
}

TEST(EnchantBloodForTheBloodGodTest, OnlyTheThreeFinishersGiveStacks)
{
    using namespace BloodForTheBloodGod;
    EXPECT_TRUE(GivesBatheInBlood(2098));     // Eviscerate
    EXPECT_TRUE(GivesBatheInBlood(32645));    // Envenom
    EXPECT_TRUE(GivesBatheInBlood(26679));    // Deadly Throw
    EXPECT_FALSE(GivesBatheInBlood(1943));    // Rupture
    EXPECT_FALSE(GivesBatheInBlood(5171));    // Slice and Dice
    EXPECT_FALSE(GivesBatheInBlood(51662));   // Hunger for Blood
    EXPECT_FALSE(GivesBatheInBlood(0));
}

TEST(EnchantBloodForTheBloodGodTest, TheChanceIsTwentyPercentPerPoint)
{
    using namespace BloodForTheBloodGod;
    EXPECT_FLOAT_EQ(GainChancePct(0), 0.0f);
    EXPECT_FLOAT_EQ(GainChancePct(1), 20.0f);
    EXPECT_FLOAT_EQ(GainChancePct(3), 60.0f);
    EXPECT_FLOAT_EQ(GainChancePct(5), 100.0f);
    EXPECT_FLOAT_EQ(GainChancePct(7), 100.0f);
}

TEST(EnchantBloodForTheBloodGodTest, OneStackPerBleedUpToThirty)
{
    using namespace BloodForTheBloodGod;
    EXPECT_EQ(StacksAfterGain(0, 1), 1);
    EXPECT_EQ(StacksAfterGain(0, 3), 3);
    EXPECT_EQ(StacksAfterGain(10, 4), 14);
    EXPECT_EQ(StacksAfterGain(28, 3), 30);
    EXPECT_EQ(StacksAfterGain(29, 1), 30);
    EXPECT_EQ(StacksAfterGain(30, 5), 30);
    EXPECT_EQ(StacksAfterGain(5, 0), 5);
    EXPECT_EQ(StacksAfterGain(0, 100), MAX_STACKS);
}

TEST(EnchantBloodForTheBloodGodTest, AtThirtyItCanNoLongerBeRefreshed)
{
    using namespace BloodForTheBloodGod;
    EXPECT_TRUE(GainRefreshes(0, 1));
    EXPECT_TRUE(GainRefreshes(28, 3));      // the gain that reaches 30 still refreshes
    EXPECT_TRUE(GainRefreshes(29, 1));
    EXPECT_FALSE(GainRefreshes(30, 1));
    EXPECT_FALSE(GainRefreshes(30, 3));
    EXPECT_FALSE(GainRefreshes(12, 0));     // no bleed of yours: nothing
}

TEST(EnchantBloodForTheBloodGodTest, FavourIsOneStacksWorthTimesTheStacksSpent)
{
    using namespace BloodForTheBloodGod;
    EXPECT_EQ(FavourDamage(100, 1), 100);
    EXPECT_EQ(FavourDamage(100, 12), 1200);
    EXPECT_EQ(FavourDamage(100, 30), 3000);
    EXPECT_EQ(FavourDamage(100, 45), 3000);
    EXPECT_EQ(FavourDamage(100, 0), 100);
    EXPECT_EQ(FavourDamage(100, -3), 100);
}
}
