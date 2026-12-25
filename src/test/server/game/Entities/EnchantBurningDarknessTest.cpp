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

// Custom: classless enchants W1, Burning Darkness - pins the pure rules (EnchantBurningDarkness.h). No Player or world
// is needed.

#include "EnchantBurningDarkness.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;
using namespace MysticEnchants::BurningDarkness;

TEST(EnchantBurningDarknessTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(BurningDarkness::SPELL_BURNING_DARKNESS_AURA,
              226400u + 20u * (ENCHANT_BURNING_DARKNESS - ENCHANT_MIDNIGHT_FLAMES));
    EXPECT_EQ(SPELL_BURNING_DARKNESS_SHADOWFLAME, SPELL_BURNING_DARKNESS_AURA + 1);
    EXPECT_EQ(SPELL_BURNING_DARKNESS_SHADOWBURN, SPELL_BURNING_DARKNESS_AURA + 2);
    EXPECT_EQ(SPELL_BURNING_DARKNESS_CONFLAGRATE, SPELL_BURNING_DARKNESS_AURA + 3);
}

TEST(EnchantBurningDarknessTest, AllThreePyroclasmRanksAreLengthened)
{
    EXPECT_TRUE(IsPyroclasmBuff(18093));
    EXPECT_TRUE(IsPyroclasmBuff(63243));
    EXPECT_TRUE(IsPyroclasmBuff(63244));
    EXPECT_FALSE(IsPyroclasmBuff(18096));       // the talent itself
    EXPECT_FALSE(IsPyroclasmBuff(63245));
}

TEST(EnchantBurningDarknessTest, OnlyCorruptionAndUnstableAfflictionCritsStack)
{
    EXPECT_TRUE(AddsStacks(SPELL_CORRUPTION));
    EXPECT_TRUE(AddsStacks(SPELL_UNSTABLE_AFFLICTION));
    EXPECT_FALSE(AddsStacks(348));              // Immolate
    EXPECT_FALSE(AddsStacks(47960));            // Shadowflame's DoT
    EXPECT_FALSE(AddsStacks(980));              // Curse of Agony
}

TEST(EnchantBurningDarknessTest, PyroclasmRaisesShadowBoltAndUnstableAfflictionByTenPercent)
{
    EXPECT_TRUE(GainsPyroclasmBonus(SPELL_SHADOW_BOLT));
    EXPECT_TRUE(GainsPyroclasmBonus(SPELL_UNSTABLE_AFFLICTION));
    EXPECT_FALSE(GainsPyroclasmBonus(SPELL_CORRUPTION));
    EXPECT_FALSE(GainsPyroclasmBonus(29722));   // Incinerate
    EXPECT_FLOAT_EQ(PyroclasmMultiplier(true), 1.1f);
    EXPECT_FLOAT_EQ(PyroclasmMultiplier(false), 1.0f);
}

TEST(EnchantBurningDarknessTest, EachStackIsFivePercentUpToFive)
{
    EXPECT_FLOAT_EQ(StackMultiplier(0), 1.0f);
    EXPECT_FLOAT_EQ(StackMultiplier(1), 1.05f);
    EXPECT_FLOAT_EQ(StackMultiplier(5), 1.25f);
    EXPECT_FLOAT_EQ(StackMultiplier(9), 1.25f);
}

TEST(EnchantBurningDarknessTest, UnslottingTakesPyroclasmsFiveSecondsBack)
{
    // 15 s maximum (10 + 5), 12 s left: 7 s left.
    EXPECT_EQ(TrimmedDuration(10000, 15000, 12000), 7000);
    // 3 s left of a lengthened buff: it ends now.
    EXPECT_EQ(TrimmedDuration(10000, 15000, 3000), 0);
    // A buff from before the enchant, or one the enchant never reached, is left alone.
    EXPECT_EQ(TrimmedDuration(10000, 10000, 8000), -1);
    EXPECT_EQ(TrimmedDuration(0, 15000, 8000), -1);
}
}
