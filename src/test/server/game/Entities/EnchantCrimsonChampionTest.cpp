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

// Custom: classless enchants W7, Crimson Champion - pins the pure rules (EnchantCrimsonChampion.h). No Player or
// world is needed.

#include "EnchantCrimsonChampion.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantCrimsonChampionTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(CrimsonChampion::SPELL_CRIMSON_CHAMPION_AURA,
              227700u + 20u * (ENCHANT_CRIMSON_CHAMPION - ENCHANT_STORMHAMMER));
}

TEST(EnchantCrimsonChampionTest, TheClausesAreOneBased)
{
    EXPECT_EQ(CrimsonChampion::CLAUSE_BLOCK, 1);
    EXPECT_EQ(CrimsonChampion::CLAUSE_CRIMSON_BURST, 2);
}

TEST(EnchantCrimsonChampionTest, OnlyTheTwoShieldStrikesSpend)
{
    EXPECT_TRUE(CrimsonChampion::IsBurstSpender(23922));    // Shield Slam
    EXPECT_TRUE(CrimsonChampion::IsBurstSpender(53600));    // Shield of Righteousness
    EXPECT_FALSE(CrimsonChampion::IsBurstSpender(0));
    EXPECT_FALSE(CrimsonChampion::IsBurstSpender(31935));   // Avenger's Shield, a later amplifier
    EXPECT_FALSE(CrimsonChampion::IsBurstSpender(17));      // Power Word: Shield, a later amplifier
    EXPECT_FALSE(CrimsonChampion::IsBurstSpender(CrimsonChampion::SPELL_CRIMSON_BURST));
}

TEST(EnchantCrimsonChampionTest, ASpenderNeedsAllThreeCharges)
{
    EXPECT_FALSE(CrimsonChampion::CanSpend(0));
    EXPECT_FALSE(CrimsonChampion::CanSpend(1));
    EXPECT_FALSE(CrimsonChampion::CanSpend(2));
    EXPECT_TRUE(CrimsonChampion::CanSpend(3));
}
}
