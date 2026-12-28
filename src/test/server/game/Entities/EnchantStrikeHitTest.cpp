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

// Custom: classless enchants W6, the shared magic hit off a melee strike - pins the pure rules (EnchantStrikeHit.h).

#include "EnchantStrikeHit.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantStrikeHitTest, TheMultiplierIsAPercent)
{
    EXPECT_EQ(StrikeHit::Scale(1000, 100), 1000);
    EXPECT_EQ(StrikeHit::Scale(1000, 150), 1500);
    EXPECT_EQ(StrikeHit::Scale(1000, 50), 500);
}

TEST(EnchantStrikeHitTest, NoMultiplierPassedIsNone)
{
    EXPECT_EQ(StrikeHit::Scale(1000, 0), 1000);
    EXPECT_EQ(StrikeHit::Scale(1000, -20), 1000);
}

TEST(EnchantStrikeHitTest, NoHitStaysNone)
{
    EXPECT_EQ(StrikeHit::Scale(0, 150), 0);
    EXPECT_EQ(StrikeHit::Scale(-5, 150), 0);
}
}
