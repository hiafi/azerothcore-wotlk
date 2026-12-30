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

// Custom: classless enchants W11, Hoplite - pins the pure rules (EnchantHoplite.h). No Player or world is needed.

#include "EnchantHoplite.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantHopliteTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(Hoplite::SPELL_HOPLITE_AURA,
              228200u + 20u * (ENCHANT_HOPLITE - ENCHANT_FORBIDDEN_TECHNIQUE));
}

TEST(EnchantHopliteTest, TheClausesKeepTheirNumbers)
{
    EXPECT_EQ(Hoplite::CLAUSE_PHALANX, 1);
}

constexpr bool Pairs(uint32 mainSubClass, uint32 offClass, uint32 offSubClass, bool knowsThrust = true)
{
    return Hoplite::KeepsShield(knowsThrust, ITEM_CLASS_WEAPON, mainSubClass, offClass, offSubClass);
}

// The rule takes no inventory type: the one-handed polearm 41750 pairs like a two-handed one.
TEST(EnchantHopliteTest, APolearmKeepsAShieldOnlyWithTheTaughtSpell)
{
    EXPECT_TRUE(Pairs(ITEM_SUBCLASS_WEAPON_POLEARM, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_SHIELD));
    EXPECT_FALSE(Pairs(ITEM_SUBCLASS_WEAPON_POLEARM, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_SHIELD, false));
}

TEST(EnchantHopliteTest, NoOtherMainHandPairs)
{
    // The other two the core refuses beside any off hand item, then two-handers and one-handers, which keep the
    // stock rules (Titan's Grip and a plain sword and board included).
    for (uint32 subClass : { ITEM_SUBCLASS_WEAPON_STAFF, ITEM_SUBCLASS_WEAPON_FISHING_POLE, ITEM_SUBCLASS_WEAPON_SWORD2,
        ITEM_SUBCLASS_WEAPON_AXE2, ITEM_SUBCLASS_WEAPON_MACE2, ITEM_SUBCLASS_WEAPON_SWORD, ITEM_SUBCLASS_WEAPON_SPEAR })
        EXPECT_FALSE(Pairs(subClass, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_SHIELD)) << subClass;

    // Subclass 6 of another item class is no polearm.
    EXPECT_FALSE(Hoplite::KeepsShield(true, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_WEAPON_POLEARM, ITEM_CLASS_ARMOR,
        ITEM_SUBCLASS_ARMOR_SHIELD));
}

TEST(EnchantHopliteTest, NoOtherOffHandPairs)
{
    // Dual wield and Titan's Grip: a weapon never goes beside the polearm; subclass 6 is a polearm there.
    EXPECT_FALSE(Pairs(ITEM_SUBCLASS_WEAPON_POLEARM, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_SWORD));
    EXPECT_FALSE(Pairs(ITEM_SUBCLASS_WEAPON_POLEARM, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_POLEARM));
    // A held book or orb.
    EXPECT_FALSE(Pairs(ITEM_SUBCLASS_WEAPON_POLEARM, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_MISC));
}
}
