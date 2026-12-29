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

// Custom: classless enchants W9, Seed of Life - pins the pure rules (EnchantSeedOfLife.h). No Player or world is
// needed.

#include "EnchantSeedOfLife.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantSeedOfLifeTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(SeedOfLife::SPELL_SEED_OF_LIFE_AURA,
              227920u + 20u * (ENCHANT_SEED_OF_LIFE - ENCHANT_ORACLE_OF_THE_ECLIPSE));
}

// Clauses count from 1, in the order of lib/mystic_enchants_w9/seed_of_life.py.
TEST(EnchantSeedOfLifeTest, TheClauseNumbers)
{
    EXPECT_EQ(SeedOfLife::CLAUSE_PLANT, 1);
    EXPECT_EQ(SeedOfLife::CLAUSE_BLOOM, 2);
}
}
