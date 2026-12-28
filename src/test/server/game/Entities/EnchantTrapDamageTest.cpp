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

// Custom: classless enchants W5, the shared trap damage hook - pins the pure rules (EnchantTrapDamage.h).

#include "EnchantTrapDamage.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::TrapDamage;

TEST(EnchantTrapDamageTest, TheThreePaths)
{
    EXPECT_EQ(Classify(13812), Path::ExplosiveBlast);
    EXPECT_EQ(Classify(202057), Path::ExplosiveFire);
    EXPECT_EQ(Classify(13797), Path::ImmolationTick);
    EXPECT_TRUE(IsPeriodic(Path::ImmolationTick));
    EXPECT_FALSE(IsPeriodic(Path::ExplosiveBlast));
    EXPECT_FALSE(IsPeriodic(Path::ExplosiveFire));
}

TEST(EnchantTrapDamageTest, OtherTrapSpellsAreNotTrapDamage)
{
    EXPECT_EQ(Classify(13813), Path::None);     // Explosive Trap, the place spell
    EXPECT_EQ(Classify(13795), Path::None);     // Immolation Trap, the place spell
    EXPECT_EQ(Classify(3355), Path::None);      // Freezing Trap Effect
    EXPECT_EQ(Classify(13810), Path::None);     // Frost Trap Aura
    EXPECT_EQ(Classify(22910), Path::None);     // an NPC Immolation Trap
    EXPECT_EQ(Classify(0), Path::None);
}
}
