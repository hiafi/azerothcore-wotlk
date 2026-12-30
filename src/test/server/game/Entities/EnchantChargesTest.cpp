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

// Custom: classless enchants W10, spell charges with a recharge timer - pins the pure rules (EnchantCharges.h). No Unit
// is needed.

#include "EnchantCharges.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::Charges;

TEST(EnchantChargesTest, OneComesBackAtATime)
{
    EXPECT_EQ(AfterRecharge(0, 2), 1u);
    EXPECT_EQ(AfterRecharge(1, 2), 2u);
}

TEST(EnchantChargesTest, NeverMoreThanTheMaximum)
{
    EXPECT_EQ(AfterRecharge(2, 2), 2u);
    EXPECT_EQ(AfterRecharge(5, 2), 2u);
}

TEST(EnchantChargesTest, TheTimerRunsUntilAllAreBack)
{
    EXPECT_TRUE(Recharges(0, 2));
    EXPECT_TRUE(Recharges(1, 2));
    EXPECT_FALSE(Recharges(2, 2));
}
}
