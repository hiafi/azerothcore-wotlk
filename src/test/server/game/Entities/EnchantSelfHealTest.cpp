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

// Custom: classless enchants W7, the shared self-heal - pins the share (EnchantSelfHeal.h). No Player or world is
// needed.

#include "EnchantSelfHeal.h"
#include "gtest/gtest.h"
#include <limits>

namespace
{
using namespace MysticEnchants::SelfHeal;

TEST(EnchantSelfHealTest, AShareIsAPercentRoundedDown)
{
    EXPECT_EQ(ShareOf(12000, 1), 120u);     // Carnage Incarnate: 1% of maximum health
    EXPECT_EQ(ShareOf(1000, 20), 200u);     // a share of damage dealt
    EXPECT_EQ(ShareOf(199, 1), 1u);
    EXPECT_EQ(ShareOf(99, 1), 0u);
}

TEST(EnchantSelfHealTest, NothingFromNothingOrANegativePercent)
{
    EXPECT_EQ(ShareOf(0, 50), 0u);
    EXPECT_EQ(ShareOf(1000, 0), 0u);
    EXPECT_EQ(ShareOf(1000, -20), 0u);
}

TEST(EnchantSelfHealTest, ALargeBaseDoesNotOverflow)
{
    uint32 const most = std::numeric_limits<uint32>::max();
    EXPECT_EQ(ShareOf(most, 100), most);
}
}
