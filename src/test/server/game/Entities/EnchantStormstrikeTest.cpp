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

// Custom: classless enchants W6, the shared "your Stormstrike landed" hook - pins the pure rules
// (EnchantStormstrike.h).

#include "EnchantStormstrike.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantStormstrikeTest, OnlyTheTwoStrikesAreHands)
{
    EXPECT_EQ(Stormstrike::HandOf(32175), Stormstrike::Hand::Main);
    EXPECT_EQ(Stormstrike::HandOf(32176), Stormstrike::Hand::Off);
    EXPECT_EQ(Stormstrike::HandOf(17364), Stormstrike::Hand::None);      // the cast itself deals no damage
    EXPECT_EQ(Stormstrike::HandOf(202413), Stormstrike::Hand::None);     // the Ascendance cleave
    EXPECT_EQ(Stormstrike::HandOf(0), Stormstrike::Hand::None);
}

TEST(EnchantStormstrikeTest, AFullyMissedStormstrikeFiresNoListener)
{
    // W6 review ruling E: both strikes missed, dodged or met immunity.
    Stormstrike::Landed landed;
    EXPECT_FALSE(landed.FiresListeners());
    landed.offHand.hit = true;          // one strike landed, fully absorbed (no stock landed sum)
    EXPECT_TRUE(landed.FiresListeners());
    landed.offHand.hit = false;
    landed.landed = 120;                // the stock sum alone (the strikes were not tracked)
    EXPECT_TRUE(landed.FiresListeners());
}

TEST(EnchantStormstrikeTest, ACritOnEitherHandCounts)
{
    Stormstrike::Landed landed;
    EXPECT_FALSE(landed.AnyCrit());
    EXPECT_EQ(landed.StrikesHit(), 0);

    landed.mainHand = { true, false, 300 };
    landed.offHand = { true, true, 150 };
    EXPECT_TRUE(landed.AnyCrit());
    EXPECT_EQ(landed.StrikesHit(), 2);

    landed.offHand = {};
    EXPECT_FALSE(landed.AnyCrit());
    EXPECT_EQ(landed.StrikesHit(), 1);    // a two-hander: the main-hand strike only
}
}
