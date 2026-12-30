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

// Custom: classless enchants W11, what the enchants' clauses need from the worn items - pins the pure rules
// (EnchantWornItems.h). No Player or world is needed.

#include "EnchantWornItems.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::WornItems;

TEST(EnchantWornItemsTest, OnlyAPolearmIsAPolearm)
{
    for (uint32 subClass = 0; subClass < MAX_ITEM_SUBCLASS_WEAPON; ++subClass)
        EXPECT_EQ(IsPolearm(ITEM_CLASS_WEAPON, subClass), subClass == ITEM_SUBCLASS_WEAPON_POLEARM);

    EXPECT_FALSE(IsPolearm(ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_SHIELD));  // the same subclass number
}

TEST(EnchantWornItemsTest, OnlyClothIsCloth)
{
    for (uint32 subClass = 0; subClass < MAX_ITEM_SUBCLASS_ARMOR; ++subClass)
        EXPECT_EQ(IsCloth(ITEM_CLASS_ARMOR, subClass), subClass == ITEM_SUBCLASS_ARMOR_CLOTH);

    EXPECT_FALSE(IsCloth(ITEM_CLASS_WEAPON, ITEM_SUBCLASS_ARMOR_CLOTH));
}

TEST(EnchantWornItemsTest, OnlyAShieldIsAShield)
{
    for (uint32 subClass = 0; subClass < MAX_ITEM_SUBCLASS_ARMOR; ++subClass)
        EXPECT_EQ(IsShield(ITEM_CLASS_ARMOR, subClass), subClass == ITEM_SUBCLASS_ARMOR_SHIELD);

    EXPECT_FALSE(IsShield(ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_POLEARM));
}
}
