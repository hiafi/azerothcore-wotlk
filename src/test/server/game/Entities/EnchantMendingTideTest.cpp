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

// Custom: classless enchants W9, Mending Tide - pins the pure rules (EnchantMendingTide.h). No Player or world is
// needed.

#include "EnchantMendingTide.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantMendingTideTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(MendingTide::SPELL_MENDING_TIDE_AURA,
              227920u + 20u * (ENCHANT_MENDING_TIDE - ENCHANT_ORACLE_OF_THE_ECLIPSE));
}

TEST(EnchantMendingTideTest, TheClausesCountFromOne)
{
    EXPECT_EQ(MendingTide::CLAUSE_TIDES, 1);
    EXPECT_EQ(MendingTide::CLAUSE_CHAINS, 2);
    EXPECT_EQ(MendingTide::CLAUSE_KEEP_RIPTIDE, 3);
}

TEST(EnchantMendingTideTest, OnlyItsOwnKeepRiptideBuffGoesWithTheEnchant)
{
    EXPECT_TRUE(MendingTide::IsOwnKeepRiptide(MendingTide::KEEP_RIPTIDE_MARK));
    EXPECT_FALSE(MendingTide::IsOwnKeepRiptide(1));     // 202671's own amount, from the Improved Chain Heal talent
    EXPECT_FALSE(MendingTide::IsOwnKeepRiptide(0));
}
}
