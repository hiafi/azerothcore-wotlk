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

// Custom: classless enchants W5, Beast and Blade - pins the pure rules (EnchantBeastAndBlade.h). No Player or world is
// needed.

#include "EnchantBeastAndBlade.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantBeastAndBladeTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(BeastAndBlade::SPELL_BEAST_AND_BLADE_AURA,
              227210u + 20u * (ENCHANT_BEAST_AND_BLADE - ENCHANT_ARCANE_GUNSLINGER));
    EXPECT_EQ(BeastAndBlade::SPELL_BLADE_BEAST, BeastAndBlade::SPELL_BEAST_AND_BLADE_AURA + 1);
    EXPECT_EQ(BeastAndBlade::SPELL_PLAN_OF_ATTACK, BeastAndBlade::SPELL_BEAST_AND_BLADE_AURA + 2);
    EXPECT_EQ(BeastAndBlade::SPELL_DOUBLE_TEAM, BeastAndBlade::SPELL_BEAST_AND_BLADE_AURA + 3);
}

TEST(EnchantBeastAndBladeTest, ABuilderCastCountsAlsoAtFivePoints)
{
    EXPECT_TRUE(BeastAndBlade::IsBuilderCast(false, true, false));    // a rogue or cat builder, Energy Bolt
    EXPECT_TRUE(BeastAndBlade::IsBuilderCast(false, false, true));    // a W4 warrior builder
    EXPECT_FALSE(BeastAndBlade::IsBuilderCast(true, true, false));    // triggered (Ruthlessness, a strike's hand)
    EXPECT_FALSE(BeastAndBlade::IsBuilderCast(false, false, false));  // anything else
}

TEST(EnchantBeastAndBladeTest, PremeditationGrantsPointsButIsNoBuilder)
{
    EXPECT_EQ(BeastAndBlade::SPELL_PREMEDITATION, 14183u);
    EXPECT_TRUE(BeastAndBlade::IsPointGrantOnly(14183));
    // Gouge, Riposte and Cheap Shot stay builders, as do Sinister Strike and Mangle (Cat).
    for (uint32 builder : { 1776u, 14251u, 1833u, 1752u, 33876u, 0u })
        EXPECT_FALSE(BeastAndBlade::IsPointGrantOnly(builder)) << builder;
}

TEST(EnchantBeastAndBladeTest, AFinisherNeedsPoints)
{
    EXPECT_TRUE(BeastAndBlade::IsFinisherCast(false, true, 1));
    EXPECT_TRUE(BeastAndBlade::IsFinisherCast(false, true, 5));
    EXPECT_FALSE(BeastAndBlade::IsFinisherCast(false, true, 0));
    EXPECT_FALSE(BeastAndBlade::IsFinisherCast(true, true, 5));
    EXPECT_FALSE(BeastAndBlade::IsFinisherCast(false, false, 5));
}

TEST(EnchantBeastAndBladeTest, PlanOfAttackIsTwentyPercentPerPoint)
{
    EXPECT_FLOAT_EQ(BeastAndBlade::PlanOfAttackChancePct(1), 20.0f);
    EXPECT_FLOAT_EQ(BeastAndBlade::PlanOfAttackChancePct(3), 60.0f);
    EXPECT_FLOAT_EQ(BeastAndBlade::PlanOfAttackChancePct(5), 100.0f);
    EXPECT_FLOAT_EQ(BeastAndBlade::PlanOfAttackChancePct(7), 100.0f);
}

TEST(EnchantBeastAndBladeTest, DoubleTeamIsFifteenPercentPerStackSpent)
{
    EXPECT_EQ(BeastAndBlade::DoubleTeamPct(0), 0);
    EXPECT_EQ(BeastAndBlade::DoubleTeamPct(1), 15);
    EXPECT_EQ(BeastAndBlade::DoubleTeamPct(3), 45);
    EXPECT_EQ(BeastAndBlade::DoubleTeamPct(4), 45);
    EXPECT_EQ(BeastAndBlade::DoubleTeamDamage(1000, 2), 1300);
    EXPECT_EQ(BeastAndBlade::DoubleTeamDamage(1000, 0), 1000);
    EXPECT_EQ(BeastAndBlade::DoubleTeamDamage(0, 3), 0);
}

TEST(EnchantBeastAndBladeTest, EnergyOnlyWithBladeBeastAndAnEnergyBar)
{
    EXPECT_EQ(BeastAndBlade::EnergyForSpecial(true, 100), 5u);
    EXPECT_EQ(BeastAndBlade::EnergyForSpecial(true, 0), 0u);     // a hunter has no energy
    EXPECT_EQ(BeastAndBlade::EnergyForSpecial(false, 100), 0u);
}

TEST(EnchantBeastAndBladeTest, TheSpecNumbers)
{
    EXPECT_EQ(BeastAndBlade::BLADE_BEAST_MAX_STACKS, 5);
    EXPECT_EQ(BeastAndBlade::BLADE_BEAST_DAMAGE_PCT, 4);
    EXPECT_EQ(BeastAndBlade::BLADE_BEAST_TAKEN_PCT, 2);
    EXPECT_EQ(BeastAndBlade::PLAN_OF_ATTACK_MAX_STACKS, 3);
    EXPECT_EQ(BeastAndBlade::SPELL_AMBUSH, 8676u);
}
}
