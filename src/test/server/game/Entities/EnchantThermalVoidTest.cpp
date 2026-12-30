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

// Custom: classless enchants W11, Thermal Void - pins the pure rules (EnchantThermalVoid.h). No Player or world is
// needed.

#include "EnchantThermalVoid.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"
#include <initializer_list>

namespace
{
using namespace MysticEnchants;

TEST(EnchantThermalVoidTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(ThermalVoid::SPELL_THERMAL_VOID_AURA,
              228200u + 20u * (ENCHANT_THERMAL_VOID - ENCHANT_FORBIDDEN_TECHNIQUE));
}

TEST(EnchantThermalVoidTest, TheClausesKeepTheirNumbers)
{
    EXPECT_EQ(ThermalVoid::CLAUSE_CLOTH, 1);
    EXPECT_EQ(ThermalVoid::CLAUSE_STORM, 2);
    EXPECT_EQ(ThermalVoid::CLAUSE_FROST_BLAST, 3);
}

TEST(EnchantThermalVoidTest, BonusArmorIsNotItemArmor)
{
    EXPECT_EQ(ThermalVoid::ItemBaseArmor(162, 0.0f), 162u);
    EXPECT_EQ(ThermalVoid::ItemBaseArmor(162, 70.0f), 92u);
    EXPECT_EQ(ThermalVoid::ItemBaseArmor(156, 320.0f), 0u);     // never wraps
}

struct WornItem
{
    uint32 itemClass;
    uint32 subClass;
    bool broken;
    uint32 armor;
};

int32 BonusOf(std::initializer_list<WornItem> items)
{
    uint32 cloth = 0;
    for (WornItem const& item : items)
        cloth += ThermalVoid::ClothArmorOf(item.itemClass, item.subClass, item.broken, item.armor);

    return ThermalVoid::ClothArmorBonus(cloth);
}

TEST(EnchantThermalVoidTest, OnlyWornClothCounts)
{
    WornItem const robe{ ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_CLOTH, false, 150 };
    WornItem const cloak{ ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_CLOTH, false, 50 };
    WornItem const brokenHood{ ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_CLOTH, true, 90 };
    WornItem const leather{ ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_LEATHER, false, 200 };
    WornItem const mail{ ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_MAIL, false, 400 };
    WornItem const plate{ ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_PLATE, false, 900 };
    WornItem const shield{ ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_SHIELD, false, 2500 };
    WornItem const dagger{ ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_AXE2, false, 70 };   // the subclass number of cloth

    EXPECT_EQ(BonusOf({}), 0);
    EXPECT_EQ(BonusOf({ robe }), 450);
    EXPECT_EQ(BonusOf({ robe, cloak }), 600);
    EXPECT_EQ(BonusOf({ robe, cloak, brokenHood, leather, mail, plate, shield, dagger }), 600);
    EXPECT_EQ(BonusOf({ leather, mail, plate, shield }), 0);
}

TEST(EnchantThermalVoidTest, FourTimesTheClothIsWhatTheUserWasTold)
{
    EXPECT_EQ(726 + ThermalVoid::ClothArmorBonus(726u), 4 * 726);
}

TEST(EnchantThermalVoidTest, OnlyTheFrostSpellsThePlayerCastsCutTheBarrier)
{
    uint32 const frost = SPELL_SCHOOL_MASK_FROST;
    EXPECT_TRUE(ThermalVoid::CutsBarrier(ThermalVoid::SPELL_FROST_BLAST, frost, false, false));
    EXPECT_TRUE(ThermalVoid::CutsBarrier(30455, frost, false, false));                              // Ice Lance
    EXPECT_TRUE(ThermalVoid::CutsBarrier(44614, frost | SPELL_SCHOOL_MASK_FIRE, false, false));     // Frostfire Bolt
    EXPECT_FALSE(ThermalVoid::CutsBarrier(ThermalVoid::SPELL_ICE_BARRIER, frost, false, false));    // starts it
    EXPECT_FALSE(ThermalVoid::CutsBarrier(ThermalVoid::SPELL_SNOWSTORM_HIT, frost, true, false));
    EXPECT_FALSE(ThermalVoid::CutsBarrier(30455, frost, true, false)); // launched by a proc
    EXPECT_FALSE(ThermalVoid::CutsBarrier(30455, frost, false, true));                              // an item's
    EXPECT_FALSE(ThermalVoid::CutsBarrier(133, SPELL_SCHOOL_MASK_FIRE, false, false));
    EXPECT_FALSE(ThermalVoid::CutsBarrier(8042, SPELL_SCHOOL_MASK_NATURE, false, false));
}

TEST(EnchantThermalVoidTest, ARecastKeepsTheLargerBarrier)
{
    EXPECT_EQ(ThermalVoid::BarrierAfterRecast(3000, 2000), 3000);
    EXPECT_EQ(ThermalVoid::BarrierAfterRecast(500, 2000), 2000);
    EXPECT_EQ(ThermalVoid::BarrierAfterRecast(2000, 2000), 2000);   // never the sum
}

TEST(EnchantThermalVoidTest, TheNumbers)
{
    EXPECT_EQ(ThermalVoid::CLOTH_ARMOR_PCT, 300);
    EXPECT_EQ(ThermalVoid::CLAD_CUT_MS, 1000);
    EXPECT_EQ(ThermalVoid::BLAST_CUT_MS, 5000);
    EXPECT_EQ(ThermalVoid::BLAST_STONESKIN, 10);
}
}
