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

// Custom: classless enchants W1, Controlled Burn - pins the pure rules (EnchantControlledBurn.h). No Player or world is
// needed.

#include "EnchantControlledBurn.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantControlledBurnTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(ControlledBurn::SPELL_CONTROLLED_BURN_AURA,
              226400u + 20u * (ENCHANT_CONTROLLED_BURN - ENCHANT_MIDNIGHT_FLAMES));
    EXPECT_EQ(ControlledBurn::SPELL_CONTROLLED_BURN_HOT_STREAK_AURA, 226525u);
}

TEST(EnchantControlledBurnTest, TheFourBuildersAddAStack)
{
    EXPECT_TRUE(ControlledBurn::BuildsStack(50796));    // Chaos Bolt
    EXPECT_TRUE(ControlledBurn::BuildsStack(29722));    // Incinerate
    EXPECT_TRUE(ControlledBurn::BuildsStack(5676));     // Searing Pain
    EXPECT_TRUE(ControlledBurn::BuildsStack(2948));     // Scorch
}

TEST(EnchantControlledBurnTest, OtherFireSpellsAddNone)
{
    EXPECT_FALSE(ControlledBurn::BuildsStack(200980));  // the Havoc and Soulburn Chaos Bolt copy
    EXPECT_FALSE(ControlledBurn::BuildsStack(348));     // Immolate
    EXPECT_FALSE(ControlledBurn::BuildsStack(17962));   // Conflagrate
    EXPECT_FALSE(ControlledBurn::BuildsStack(133));     // Fireball
    EXPECT_FALSE(ControlledBurn::BuildsStack(6353));    // Soul Fire
}

TEST(EnchantControlledBurnTest, OnlyFireDamageIsRaised)
{
    EXPECT_TRUE(ControlledBurn::IsFire(0x4));           // Fire
    EXPECT_TRUE(ControlledBurn::IsFire(0x24));          // Fire and Shadow (Chaos Bolt, Shadowburn, Chaotic Burn)
    EXPECT_FALSE(ControlledBurn::IsFire(0x20));         // Shadow
    EXPECT_FALSE(ControlledBurn::IsFire(0x10));         // Frost
    EXPECT_FALSE(ControlledBurn::IsFire(0x1));          // Physical
}

TEST(EnchantControlledBurnTest, EachStackIsTwoPercentUpToFive)
{
    EXPECT_EQ(ControlledBurn::FireTakenPct(0), 0u);
    EXPECT_EQ(ControlledBurn::FireTakenPct(1), 2u);
    EXPECT_EQ(ControlledBurn::FireTakenPct(5), 10u);
    EXPECT_EQ(ControlledBurn::FireTakenPct(8), 10u);
}

TEST(EnchantControlledBurnTest, TheSaveCoversOnlyTheImmolateItSaved)
{
    // The saved Immolate went up before the marker (or in the same second).
    EXPECT_TRUE(ControlledBurn::SaveCovers(1000, 1010));
    EXPECT_TRUE(ControlledBurn::SaveCovers(1010, 1010));
    // The saved one was dispelled or ran out and a new Immolate went up after the save.
    EXPECT_FALSE(ControlledBurn::SaveCovers(1011, 1010));
}
}
