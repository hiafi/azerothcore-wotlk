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

// Custom: classless enchants W9, Blooming Growth - pins the pure rules (EnchantBloomingGrowth.h). No Player or world is
// needed.

#include "EnchantBloomingGrowth.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantBloomingGrowthTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(BloomingGrowth::SPELL_BLOOMING_GROWTH_AURA,
        227920u + 20u * (ENCHANT_BLOOMING_GROWTH - ENCHANT_ORACLE_OF_THE_ECLIPSE));
}

// Clauses count from 1, in the order of lib/mystic_enchants_w9/blooming_growth.py.
TEST(EnchantBloomingGrowthTest, TheClauseNumbers)
{
    EXPECT_EQ(BloomingGrowth::CLAUSE_SWIFTMEND, 1);
    EXPECT_EQ(BloomingGrowth::CLAUSE_SPREAD, 2);
}

TEST(EnchantBloomingGrowthTest, SwiftmendAlwaysAnswersAndRegrowthOnlyWhenCritical)
{
    EXPECT_EQ(BloomingGrowth::ClauseFor(true, false, false), BloomingGrowth::CLAUSE_SWIFTMEND);
    EXPECT_EQ(BloomingGrowth::ClauseFor(true, false, true), BloomingGrowth::CLAUSE_SWIFTMEND);
    EXPECT_EQ(BloomingGrowth::ClauseFor(false, true, true), BloomingGrowth::CLAUSE_SPREAD);
    EXPECT_EQ(BloomingGrowth::ClauseFor(false, true, false), 0);
    EXPECT_EQ(BloomingGrowth::ClauseFor(false, false, true), 0);
}
}
