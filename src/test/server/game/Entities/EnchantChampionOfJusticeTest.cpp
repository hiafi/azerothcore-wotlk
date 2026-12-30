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

// Custom: classless enchants W10, Champion of Justice - pins the pure rules (EnchantChampionOfJustice.h). No Player or
// world is needed.

#include "EnchantChampionOfJustice.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantChampionOfJusticeTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(ChampionOfJustice::SPELL_CHAMPION_OF_JUSTICE_AURA,
              228200u + 20u * (ENCHANT_CHAMPION_OF_JUSTICE - ENCHANT_FORBIDDEN_TECHNIQUE));
}

TEST(EnchantChampionOfJusticeTest, TheClausesKeepTheirNumbers)
{
    EXPECT_EQ(ChampionOfJustice::CLAUSE_CONVERSION, 1);
    EXPECT_EQ(ChampionOfJustice::CLAUSE_DIVINE_JUSTICE, 2);
    EXPECT_EQ(ChampionOfJustice::CLAUSE_CRUSADERS_JUSTICE, 3);
}

TEST(EnchantChampionOfJusticeTest, OnlyAPressedCrusaderStrikeGrantsJustice)
{
    using namespace ChampionOfJustice;
    EXPECT_TRUE(GrantsJustice(SPELL_CRUSADER_STRIKE, false));
    EXPECT_FALSE(GrantsJustice(SPELL_CRUSADER_STRIKE, true));
    // The button's strike counts as Crusader Strike, but never pays for the next one.
    EXPECT_FALSE(GrantsJustice(SPELL_CRUSADERS_JUSTICE_STRIKE, true));
    EXPECT_FALSE(GrantsJustice(SPELL_CRUSADERS_JUSTICE_STRIKE, false));
    EXPECT_FALSE(GrantsJustice(SPELL_CRUSADERS_JUSTICE, false));
}

TEST(EnchantChampionOfJusticeTest, AStrikeIsRefusedForItsFirstReason)
{
    using namespace ChampionOfJustice;
    EXPECT_EQ(CheckStrike(true, true, true, true), StrikeRefusal::None);
    EXPECT_EQ(CheckStrike(false, false, false, false), StrikeRefusal::BadTarget);
    EXPECT_EQ(CheckStrike(true, false, false, false), StrikeRefusal::OutOfRange);
    EXPECT_EQ(CheckStrike(true, true, false, false), StrikeRefusal::NotInFront);
    EXPECT_EQ(CheckStrike(true, true, true, false), StrikeRefusal::NoWeapon);
}

TEST(EnchantChampionOfJusticeTest, TheBondHealsForTwiceTheDamage)
{
    EXPECT_EQ(ChampionOfJustice::BondHeal(0), 0u);
    EXPECT_EQ(ChampionOfJustice::BondHeal(500), 1000u);
    EXPECT_EQ(ChampionOfJustice::BondHeal(0xFFFFFFFF), 0x7FFFFFFFu);
}

TEST(EnchantChampionOfJusticeTest, DivineJusticeHealsThreeTicks)
{
    EXPECT_EQ(ChampionOfJustice::DivineJusticeTotal(100), 300u);
    EXPECT_EQ(ChampionOfJustice::DivineJusticeTotal(0), 0u);
    EXPECT_EQ(ChampionOfJustice::DivineJusticeTotal(-5), 0u);
}
}
