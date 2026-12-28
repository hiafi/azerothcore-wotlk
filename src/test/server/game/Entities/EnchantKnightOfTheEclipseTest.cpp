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

// Custom: classless enchants W6, Knight of the Eclipse - pins the pure rules (EnchantKnightOfTheEclipse.h). No Player
// or world is needed.

#include "EnchantKnightOfTheEclipse.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;
using KnightOfTheEclipse::ChooseSide;
using Eclipse::Limits;
using Eclipse::Side;

TEST(EnchantKnightOfTheEclipseTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(KnightOfTheEclipse::SPELL_KNIGHT_OF_THE_ECLIPSE_AURA,
              227350u + 20u * (ENCHANT_KNIGHT_OF_THE_ECLIPSE - ENCHANT_TEMPLAR_OF_FLAME));
    EXPECT_EQ(KnightOfTheEclipse::SPELL_ECLIPSE_STRIKE, KnightOfTheEclipse::SPELL_KNIGHT_OF_THE_ECLIPSE_AURA + 1);
}

TEST(EnchantKnightOfTheEclipseTest, NeverEnteredGoesSolar)
{
    EXPECT_EQ(ChooseSide(Limits{}, 0), Side::Solar);
    EXPECT_EQ(ChooseSide(Limits{}, 100000), Side::Solar);
}

TEST(EnchantKnightOfTheEclipseTest, BothReadyGoesOppositeTheLastEntered)
{
    // Solar entered at 10 s (ready at 40 s), Lunar at 30 s (ready at 60 s): the last was Lunar.
    EXPECT_EQ(ChooseSide(Limits{ 40000, 60000 }, 70000), Side::Solar);
    // The last was Solar.
    EXPECT_EQ(ChooseSide(Limits{ 60000, 40000 }, 70000), Side::Lunar);
    // Only Solar was ever entered.
    EXPECT_EQ(ChooseSide(Limits{ 40000, 0 }, 50000), Side::Lunar);
}

TEST(EnchantKnightOfTheEclipseTest, OnlyTheReadySideIsTried)
{
    EXPECT_EQ(ChooseSide(Limits{ 40000, 0 }, 20000), Side::Lunar);
    EXPECT_EQ(ChooseSide(Limits{ 0, 40000 }, 20000), Side::Solar);
    EXPECT_FALSE(ChooseSide(Limits{ 40000, 50000 }, 20000).has_value());
    // A limit ends exactly at its time.
    EXPECT_EQ(ChooseSide(Limits{ 40000, 50000 }, 40000), Side::Solar);
}

TEST(EnchantKnightOfTheEclipseTest, TheKnightFollowsTheEclipseThatIsUp)
{
    EXPECT_EQ(KnightOfTheEclipse::KnightDuring(true, false), KnightOfTheEclipse::SPELL_SOLAR_KNIGHT);
    EXPECT_EQ(KnightOfTheEclipse::KnightDuring(false, true), KnightOfTheEclipse::SPELL_LUNAR_KNIGHT);
    EXPECT_EQ(KnightOfTheEclipse::KnightDuring(false, false), 0u);
}

TEST(EnchantKnightOfTheEclipseTest, WrathSpendsSolarAndStarfireLunar)
{
    EXPECT_EQ(KnightOfTheEclipse::KnightSpentBy(5176), KnightOfTheEclipse::SPELL_SOLAR_KNIGHT);
    EXPECT_EQ(KnightOfTheEclipse::KnightSpentBy(2912), KnightOfTheEclipse::SPELL_LUNAR_KNIGHT);
    EXPECT_EQ(KnightOfTheEclipse::KnightSpentBy(200337), 0u);   // Starfire's cleave
    EXPECT_EQ(KnightOfTheEclipse::KnightSpentBy(1752), 0u);
}

TEST(EnchantKnightOfTheEclipseTest, EachStackIsFiftyPercentAndAllAreSpent)
{
    EXPECT_FLOAT_EQ(KnightOfTheEclipse::KnightMultiplier(0, 50), 1.0f);
    EXPECT_FLOAT_EQ(KnightOfTheEclipse::KnightMultiplier(1, 50), 1.5f);
    EXPECT_FLOAT_EQ(KnightOfTheEclipse::KnightMultiplier(2, 50), 2.0f);
    EXPECT_FLOAT_EQ(KnightOfTheEclipse::KnightMultiplier(2, 0), 1.0f);
    EXPECT_EQ(KnightOfTheEclipse::KNIGHT_PCT_PER_STACK, 50);
    EXPECT_EQ(KnightOfTheEclipse::KNIGHT_MAX_STACKS, 2);
}
}
