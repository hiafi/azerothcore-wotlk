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

// Custom: classless enchants W1, the shared Hot Streak rule - pins the pure rule (EnchantHotStreak.h). No Player or
// world is needed.

#include "EnchantHotStreak.h"
#include "EnchantWarden.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::HotStreak;

TEST(EnchantHotStreakTest, TwoCritsInARowGiveHotStreak)
{
    EXPECT_EQ(NextStep(true, false, false), Step::HeatUp);
    EXPECT_EQ(NextStep(true, true, false), Step::Ignite);
}

TEST(EnchantHotStreakTest, AHitThatDoesNotCritResets)
{
    EXPECT_EQ(NextStep(false, false, false), Step::Reset);
    EXPECT_EQ(NextStep(false, true, false), Step::Reset);
    // Blocked or not: clearing Heating Up never helps the player.
    EXPECT_EQ(NextStep(false, true, true), Step::Reset);
}

TEST(EnchantHotStreakTest, WardenOfDemonreachBlocksGainingEither)
{
    EXPECT_EQ(NextStep(true, false, true), Step::None);
    EXPECT_EQ(NextStep(true, true, true), Step::None);
    EXPECT_EQ(MysticEnchants::Warden::CLAUSE_NO_HOT_STREAK, 1);
}

TEST(EnchantHotStreakTest, TheIdsAreTheTalentsAndItsAuras)
{
    // spell_mage.cpp SPELL_MAGE_HOT_STREAK_R1/R3, SPELL_MAGE_HEATING_UP, SPELL_MAGE_HOT_STREAK_PROC
    EXPECT_EQ(SPELL_HOT_STREAK_R1, 44445u);
    EXPECT_EQ(SPELL_HOT_STREAK_R2, 44446u);
    EXPECT_EQ(SPELL_HOT_STREAK_R3, 44448u);
    EXPECT_EQ(SPELL_HEATING_UP, 200044u);
    EXPECT_EQ(SPELL_HOT_STREAK_PROC, 48108u);
}
}
