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

// Custom: classless enchants W4, combo points for warriors - pins the pure rules (EnchantWarriorPoints.h): the builder
// list, one point per hit with both enchants, and the follow-you rule. No Player or world is needed.

#include "EnchantWarriorPoints.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantWarriorPointsTest, TheEnchantsAndClausesAreFuryAndEdge)
{
    EXPECT_EQ(WarriorPoints::FURY_OF_THE_TITANS, uint32(ENCHANT_FURY_OF_THE_TITANS));
    EXPECT_EQ(WarriorPoints::WARRIORS_EDGE, uint32(ENCHANT_WARRIORS_EDGE));
    EXPECT_EQ(WarriorPoints::FURY_BUILDER_CLAUSE, 2);
    EXPECT_EQ(WarriorPoints::EDGE_BUILDER_CLAUSE, 1);
    EXPECT_EQ(WarriorPoints::FURY_AURA, 227070u);
    EXPECT_EQ(WarriorPoints::EDGE_AURA, 227090u);
}

TEST(EnchantWarriorPointsTest, OnlyHeroicStrikeMortalStrikeAndSlamBuild)
{
    EXPECT_TRUE(WarriorPoints::IsBuilder(78));
    EXPECT_TRUE(WarriorPoints::IsBuilder(12294));
    EXPECT_TRUE(WarriorPoints::IsBuilder(1464));
    EXPECT_FALSE(WarriorPoints::IsBuilder(845));      // Cleave
    EXPECT_FALSE(WarriorPoints::IsBuilder(23881));    // Bloodthirst
    EXPECT_FALSE(WarriorPoints::IsBuilder(5308));     // Execute
    EXPECT_FALSE(WarriorPoints::IsBuilder(7384));     // Overpower: its stock dodge point stays off
    EXPECT_FALSE(WarriorPoints::IsBuilder(25286));    // an old Heroic Strike rank: OriginalOf is the id itself
    EXPECT_FALSE(WarriorPoints::IsBuilder(0));
}

TEST(EnchantWarriorPointsTest, OnePointPerHitWithEitherOrBothEnchants)
{
    for (uint32 builder : { 78u, 12294u, 1464u })
    {
        EXPECT_EQ(WarriorPoints::PointsForHit(builder, true, false), 1);
        EXPECT_EQ(WarriorPoints::PointsForHit(builder, false, true), 1);
        EXPECT_EQ(WarriorPoints::PointsForHit(builder, true, true), 1);   // both slotted: still 1, not 2
        EXPECT_EQ(WarriorPoints::PointsForHit(builder, false, false), 0);
    }

    EXPECT_EQ(WarriorPoints::PointsForHit(23881, true, true), 0);
}

TEST(EnchantWarriorPointsTest, AHitWhoseCastSpentAMomentumStackGivesNoSecondPoint)
{
    // ruling A: the stack's point (awarded at the cast) replaces the builder point, with either or both enchants
    for (uint32 builder : { 78u, 12294u, 1464u })
    {
        EXPECT_EQ(WarriorPoints::PointsForHit(builder, true, false, true), 0);
        EXPECT_EQ(WarriorPoints::PointsForHit(builder, true, true, true), 0);
        EXPECT_EQ(WarriorPoints::PointsForHit(builder, true, false, false), 1);
    }
}

TEST(EnchantWarriorPointsTest, RoguesAndDruidsKeepTheirPointsAsBefore)
{
    // KeepsPoints(isPlayer, rogueKit, druidKit, builderActive)
    EXPECT_TRUE(WarriorPoints::KeepsPoints(true, true, false, false));
    EXPECT_TRUE(WarriorPoints::KeepsPoints(true, false, true, false));
    EXPECT_TRUE(WarriorPoints::KeepsPoints(true, true, false, true));
    EXPECT_TRUE(WarriorPoints::KeepsPoints(true, false, true, true));
}

TEST(EnchantWarriorPointsTest, AWarriorKeepsThemOnlyWithEitherBuilderClause)
{
    // A warrior: no rogue kit, no druid form.
    EXPECT_FALSE(WarriorPoints::KeepsPoints(true, false, false, WarriorPoints::EitherActive(false, false)));
    EXPECT_TRUE(WarriorPoints::KeepsPoints(true, false, false, WarriorPoints::EitherActive(true, false)));
    EXPECT_TRUE(WarriorPoints::KeepsPoints(true, false, false, WarriorPoints::EitherActive(false, true)));
    EXPECT_TRUE(WarriorPoints::KeepsPoints(true, false, false, WarriorPoints::EitherActive(true, true)));
}

TEST(EnchantWarriorPointsTest, ACreatureNeverKeepsThem)
{
    EXPECT_FALSE(WarriorPoints::KeepsPoints(false, true, true, true));
    EXPECT_FALSE(WarriorPoints::KeepsPoints(false, false, false, false));
}
}
