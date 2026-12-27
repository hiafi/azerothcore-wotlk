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

// Custom: classless enchants W4, Dragon Warrior - pins the pure rules (EnchantDragonWarrior.h). No Player or world is
// needed.

#include "EnchantDragonWarrior.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantDragonWarriorTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(DragonWarrior::SPELL_DRAGON_WARRIOR_AURA,
              227030u + 20u * (ENCHANT_DRAGON_WARRIOR - ENCHANT_MASTER_OF_SHADOWS));
}

TEST(EnchantDragonWarriorTest, TheSpellsAreInTheBlock)
{
    for (uint32 id : { uint32(DragonWarrior::SPELL_DRAGON_WARRIOR_BUFF), uint32(DragonWarrior::SPELL_DRAGON_FURY) })
    {
        EXPECT_GT(id, uint32(DragonWarrior::SPELL_DRAGON_WARRIOR_AURA));
        EXPECT_LT(id, uint32(DragonWarrior::SPELL_DRAGON_WARRIOR_AURA) + 20u);
    }
}

TEST(EnchantDragonWarriorTest, BloodthirstAndExecutesDamageGrant)
{
    EXPECT_TRUE(DragonWarrior::Grants(23881));      // Bloodthirst
    EXPECT_TRUE(DragonWarrior::Grants(20647));      // Execute's damage spell
    EXPECT_FALSE(DragonWarrior::Grants(5308));      // Execute's button deals no damage itself
    EXPECT_FALSE(DragonWarrior::Grants(1464));      // Slam
    EXPECT_FALSE(DragonWarrior::Grants(845));       // Cleave
    EXPECT_FALSE(DragonWarrior::Grants(1680));      // Whirlwind
    EXPECT_FALSE(DragonWarrior::Grants(DragonWarrior::SPELL_DRAGON_FURY));
}

TEST(EnchantDragonWarriorTest, OnlySlamIsEmpowered)
{
    EXPECT_TRUE(DragonWarrior::IsSlam(1464));
    EXPECT_FALSE(DragonWarrior::IsSlam(845));       // Cleave shares Bloodsurge's mask, not this buff
    EXPECT_FALSE(DragonWarrior::IsSlam(50783));     // the inert old Slam damage row
}

TEST(EnchantDragonWarriorTest, TheEmpoweredSlamDealsHalfAgain)
{
    EXPECT_EQ(DragonWarrior::SLAM_BONUS_PCT, 50);
    EXPECT_EQ(DragonWarrior::Empowered(1000), 1500);
    EXPECT_EQ(DragonWarrior::Empowered(3), 4);
    EXPECT_EQ(DragonWarrior::Empowered(0), 0);
    EXPECT_EQ(DragonWarrior::Empowered(-5), 0);
    EXPECT_EQ(DragonWarrior::Empowered(1000000000), 1500000000);    // computed in 64 bits
}
}
