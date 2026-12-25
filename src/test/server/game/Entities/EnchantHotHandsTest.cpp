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

// Custom: classless enchants W1, Hot Hands - pins the pure rules (EnchantHotHands.h). No Player or world is needed.

#include "EnchantHotHands.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantHotHandsTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(HotHands::SPELL_HOT_HANDS_AURA,
              226400u + 20u * (ENCHANT_HOT_HANDS - ENCHANT_MIDNIGHT_FLAMES));
}

TEST(EnchantHotHandsTest, TheMasteryBonusIsHalvedOnlyWhileTheEnchantIsOn)
{
    EXPECT_FLOAT_EQ(HotHands::MasteryFactor(false, 50), 1.0f);
    EXPECT_FLOAT_EQ(HotHands::MasteryFactor(true, 50), 0.5f);
    EXPECT_FLOAT_EQ(HotHands::MasteryFactor(true, HotHands::DEFAULT_MASTERY_CUT_PCT), 0.5f);
}

TEST(EnchantHotHandsTest, TheCutIsClampedSoTheBonusNeverTurnsNegative)
{
    EXPECT_FLOAT_EQ(HotHands::MasteryFactor(true, 0), 1.0f);
    EXPECT_FLOAT_EQ(HotHands::MasteryFactor(true, -20), 1.0f);
    EXPECT_FLOAT_EQ(HotHands::MasteryFactor(true, 100), 0.0f);
    EXPECT_FLOAT_EQ(HotHands::MasteryFactor(true, 250), 0.0f);
}

TEST(EnchantHotHandsTest, OnlyPyroblastCountsTowardHotStreak)
{
    EXPECT_TRUE(HotHands::CountsTowardHotStreak(11366));
    EXPECT_FALSE(HotHands::CountsTowardHotStreak(12505));   // an old rank the player never has
    EXPECT_FALSE(HotHands::CountsTowardHotStreak(133));     // Fireball counts through the talent's own row
    EXPECT_FALSE(HotHands::CountsTowardHotStreak(0));
}

TEST(EnchantHotHandsTest, TheIdsFollowTheBlock)
{
    EXPECT_EQ(HotHands::SPELL_HOT_HANDS_FREE_PYROBLAST, HotHands::SPELL_HOT_HANDS_AURA + 1);
    EXPECT_EQ(HotHands::SPELL_HOT_STREAK_PROC, 48108u);
    EXPECT_EQ(HotHands::CLAUSE_ENGINE, 1);
}
}
