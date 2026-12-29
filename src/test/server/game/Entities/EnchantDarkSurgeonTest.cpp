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

// Custom: classless enchants W8, Dark Surgeon - pins the pure rules (EnchantDarkSurgeon.h). No Player or world is
// needed.

#include "EnchantDarkSurgeon.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantDarkSurgeonTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(DarkSurgeon::SPELL_DARK_SURGEON_AURA,
              227780u + 20u * (ENCHANT_DARK_SURGEON - ENCHANT_CAUTERIZING_FLAMES));
}

TEST(EnchantDarkSurgeonTest, TheClausesCountFromOne)
{
    EXPECT_EQ(DarkSurgeon::CLAUSE_CONVERSION, 1);
    EXPECT_EQ(DarkSurgeon::CLAUSE_DARK_TRANSFUSION, 2);
}

TEST(EnchantDarkSurgeonTest, OnlyMutilatesHandsCount)
{
    EXPECT_TRUE(DarkSurgeon::IsMutilateHand(203827));
    EXPECT_TRUE(DarkSurgeon::IsMutilateHand(203828));
    EXPECT_FALSE(DarkSurgeon::IsMutilateHand(1329));    // the button: it can land while both hands are dodged
    EXPECT_FALSE(DarkSurgeon::IsMutilateHand(0));
}

TEST(EnchantDarkSurgeonTest, AStackAtMostOncePerTimerAndUpToThree)
{
    // One press: the first hand adds a stack and starts the timer, so the second adds none
    EXPECT_TRUE(DarkSurgeon::GainsStack(0, false));
    EXPECT_FALSE(DarkSurgeon::GainsStack(1, true));
    EXPECT_FALSE(DarkSurgeon::GainsStack(0, true));     // spent at once: still 8 sec
    EXPECT_TRUE(DarkSurgeon::GainsStack(2, false));
    EXPECT_FALSE(DarkSurgeon::GainsStack(DarkSurgeon::TRANSFUSION_MAX, false));
}
}
