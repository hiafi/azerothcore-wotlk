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

// Custom: classless enchants W4, Blood and Guts - pins the pure rules (EnchantBloodAndGuts.h). No Player or world is
// needed.

#include "EnchantBloodAndGuts.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantBloodAndGutsTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(BloodAndGuts::SPELL_BLOOD_AND_GUTS_AURA,
              227030u + 20u * (ENCHANT_BLOOD_AND_GUTS - ENCHANT_MASTER_OF_SHADOWS));
}

TEST(EnchantBloodAndGutsTest, DisembowelIsTheSecondSpellOfTheBlock)
{
    EXPECT_EQ(BloodAndGuts::SPELL_BLOOD_AND_GUTS_DISEMBOWEL, BloodAndGuts::SPELL_BLOOD_AND_GUTS_AURA + 1u);
}

TEST(EnchantBloodAndGutsTest, TheSplashIsTheThirdSpellOfTheBlock)
{
    EXPECT_EQ(BloodAndGuts::SPELL_BLOOD_AND_GUTS_SPLASH, BloodAndGuts::SPELL_BLOOD_AND_GUTS_AURA + 2u);
    EXPECT_EQ(BloodAndGuts::SPELL_EXECUTE_DAMAGE, 20647u);
}

TEST(EnchantBloodAndGutsTest, TheTickIsOnePointTimesThePointsSpent)
{
    EXPECT_EQ(BloodAndGuts::TickAmount(100, 1), 100);
    EXPECT_EQ(BloodAndGuts::TickAmount(100, 3), 300);
    EXPECT_EQ(BloodAndGuts::TickAmount(100, 5), 500);
    // No points (a GM aura) counts as 1; more than 5 (never by a cast) is capped at 5.
    EXPECT_EQ(BloodAndGuts::TickAmount(100, 0), 100);
    EXPECT_EQ(BloodAndGuts::TickAmount(100, 7), 500);
}

TEST(EnchantBloodAndGutsTest, TheSplashIsHalfTheHitWithoutTheMainTargetsTakenModifiers)
{
    EXPECT_EQ(BloodAndGuts::SplashValue(1000, 1.0f), 500);
    // The main target takes 25% more (a debuff): divided out before the half.
    EXPECT_EQ(BloodAndGuts::SplashValue(1250, 1.25f), 500);
    // The main target takes 50% less: the splash is not cut by it.
    EXPECT_EQ(BloodAndGuts::SplashValue(500, 0.5f), 500);
    EXPECT_EQ(BloodAndGuts::SplashValue(0, 1.0f), 0);
    EXPECT_EQ(BloodAndGuts::SplashValue(1000, 0.0f), 0);
    EXPECT_EQ(BloodAndGuts::SplashValue(1, 1.0f), 0);
}

TEST(EnchantBloodAndGutsTest, AtMostFiveOtherEnemies)
{
    EXPECT_EQ(BloodAndGuts::SplashCount(0), 0u);
    EXPECT_EQ(BloodAndGuts::SplashCount(3), 3u);
    EXPECT_EQ(BloodAndGuts::SplashCount(5), 5u);
    EXPECT_EQ(BloodAndGuts::SplashCount(12), 5u);
    EXPECT_FLOAT_EQ(BloodAndGuts::SPLASH_RADIUS, 8.0f);
}
}
