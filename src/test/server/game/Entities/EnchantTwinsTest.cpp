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

// Custom: classless enchants W3, the twins in Lightning Overload - pins the copy's scale rule (EnchantTwins.h). No
// Player or world is needed.

#include "EnchantTwins.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::Twins;

TEST(EnchantTwinsTest, AnOriginalsCopyIsLeftAlone)
{
    EXPECT_FLOAT_EQ(CopyScale(0.5f, 0.5f), 1.0f);
}

TEST(EnchantTwinsTest, ATwinsCopyFollowsTheTwinsHit)
{
    // A twin at 60 potency beside an original at 80: its copy deals 3/4 of the original's copy, so 65% of its own hit.
    EXPECT_FLOAT_EQ(CopyScale(0.6f, 0.8f), 0.75f);
    EXPECT_FLOAT_EQ(CopyScale(1.2f, 0.8f), 1.5f);
}

TEST(EnchantTwinsTest, AnUnknownCoefficientKeepsTheCopy)
{
    EXPECT_FLOAT_EQ(CopyScale(0.0f, 0.8f), 1.0f);
    EXPECT_FLOAT_EQ(CopyScale(0.6f, 0.0f), 1.0f);
    EXPECT_FLOAT_EQ(CopyScale(-1.0f, 0.8f), 1.0f);
}

static_assert(CopyScale(0.6f, 0.6f) == 1.0f, "CopyScale is a constant expression");
}
