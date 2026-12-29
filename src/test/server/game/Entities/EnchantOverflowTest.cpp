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

// Custom: classless enchants W9, Overflow - pins the pure rules (EnchantOverflow.h). No Player or world is needed.

#include "EnchantOverflow.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantOverflowTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(Overflow::SPELL_OVERFLOW_AURA, 227920u + 20u * (ENCHANT_OVERFLOW - ENCHANT_ORACLE_OF_THE_ECLIPSE));
}

TEST(EnchantOverflowTest, TheClauseCountsFromOne)
{
    EXPECT_EQ(Overflow::CLAUSE_ENGINE, 1);
}

TEST(EnchantOverflowTest, TheThirdHealingTouchOverflows)
{
    EXPECT_FALSE(Overflow::Overflows(0));
    EXPECT_FALSE(Overflow::Overflows(1));
    EXPECT_TRUE(Overflow::Overflows(2));
    EXPECT_TRUE(Overflow::Overflows(3));
}

// The third cast takes the stacks away, so six casts in a row overflow twice.
TEST(EnchantOverflowTest, CastsDuringOverflowCountTowardTheNext)
{
    uint8 flowing = 0;
    int overflows = 0;
    for (int cast = 0; cast < 6; ++cast)
    {
        bool const full = Overflow::Overflows(flowing);
        overflows += full;
        flowing = full ? 0 : flowing + 1;
    }

    EXPECT_EQ(overflows, 2);
    EXPECT_EQ(flowing, 0);
}
}
