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

// Custom: classless enchants W8, Grove Ranger - pins the pure rules (EnchantGroveRanger.h). No Player or world is
// needed.

#include "EnchantGroveRanger.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantGroveRangerTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(GroveRanger::SPELL_GROVE_RANGER_AURA,
              227780u + 20u * (ENCHANT_GROVE_RANGER - ENCHANT_CAUTERIZING_FLAMES));
}

TEST(EnchantGroveRangerTest, TheClauseNumbers)
{
    EXPECT_EQ(GroveRanger::CLAUSE_RANGED_POWER, 1);
    EXPECT_EQ(GroveRanger::CLAUSE_HEALING_POWER, 2);
    EXPECT_EQ(GroveRanger::CLAUSE_BLOOMING_SHOT, 3);
    EXPECT_EQ(GroveRanger::CLAUSE_MEDICINAL_STING, 4);
}

TEST(EnchantGroveRangerTest, BloomingShotIsStrongerFiveSecondsAfterTheLast)
{
    EXPECT_TRUE(GroveRanger::IsBloomingBonus(false, 0, 100));       // the first one
    EXPECT_FALSE(GroveRanger::IsBloomingBonus(true, 1000, 1000));
    EXPECT_FALSE(GroveRanger::IsBloomingBonus(true, 1000, 5999));
    EXPECT_TRUE(GroveRanger::IsBloomingBonus(true, 1000, 6000));
    EXPECT_FALSE(GroveRanger::IsBloomingBonus(true, 0xFFFFFF00, 0x100));   // the millisecond clock wrapped
    EXPECT_TRUE(GroveRanger::IsBloomingBonus(true, 0xFFFFFF00, 0x2000));
}

TEST(EnchantGroveRangerTest, GroveMedicineHealsForAShareOfTheTickEachSecond)
{
    EXPECT_EQ(GroveRanger::GroveMedicineTotal(1000, 10), 600u);
    EXPECT_EQ(GroveRanger::GroveMedicineTotal(1009, 10), 600u);     // 100 a second
    EXPECT_EQ(GroveRanger::GroveMedicineTotal(5, 10), 6u);          // never less than 1 a second
    EXPECT_EQ(GroveRanger::GroveMedicineTotal(0, 10), 0u);
    EXPECT_EQ(GroveRanger::GroveMedicineTotal(1000, 0), 0u);
    EXPECT_EQ(GroveRanger::GroveMedicineTotal(0xFFFFFFFF, 100), 0x7FFFFFFFu);
}
}
