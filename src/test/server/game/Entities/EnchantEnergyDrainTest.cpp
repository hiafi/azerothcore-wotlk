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

// Custom: classless enchants W10, the energy drain - pins the pure rule (EnchantEnergyDrain.h). No Unit is needed.

#include "EnchantEnergyDrain.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::EnergyDrain;

TEST(EnchantEnergyDrainTest, TakesTheCostOrWhatIsLeft)
{
    EXPECT_EQ(Taken(100, 70), 70);
    EXPECT_EQ(Taken(70, 70), 70);
    EXPECT_EQ(Taken(25, 70), 25);
    EXPECT_EQ(Taken(0, 70), 0);
}

TEST(EnchantEnergyDrainTest, NeverGivesEnergy)
{
    EXPECT_EQ(Taken(50, 0), 0);
    EXPECT_EQ(Taken(50, -10), 0);
    EXPECT_EQ(Taken(-5, 10), 0);
}
}
