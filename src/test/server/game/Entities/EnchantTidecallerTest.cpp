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

// Custom: classless enchants W9, Tidecaller - pins the pure rules (EnchantTidecaller.h). No Player or world is needed.

#include "EnchantNatureHeal.h"
#include "EnchantTidecaller.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantTidecallerTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(Tidecaller::SPELL_TIDECALLER_AURA, 227920u + 20u * (ENCHANT_TIDECALLER - ENCHANT_ORACLE_OF_THE_ECLIPSE));
}

// Clauses count from 1, in the order of lib/mystic_enchants_w9/tidecaller.py.
TEST(EnchantTidecallerTest, TheClauseNumbers)
{
    EXPECT_EQ(Tidecaller::CLAUSE_BOON, 1);
    EXPECT_EQ(Tidecaller::CLAUSE_EXTEND, 2);
    EXPECT_EQ(Tidecaller::CLAUSE_GIFT, 3);
    EXPECT_EQ(Tidecaller::CLAUSE_TIDAL_WAVES, 4);
}

TEST(EnchantTidecallerTest, BoonAndGiftMultiply)
{
    EXPECT_EQ(Tidecaller::RaisedTick(1000, 0, 0), 1000u);
    EXPECT_EQ(Tidecaller::RaisedTick(1000, 5, 0), 1050u);
    EXPECT_EQ(Tidecaller::RaisedTick(1000, 0, 4), 1040u);
    EXPECT_EQ(Tidecaller::RaisedTick(1000, 20, 20), 1440u);     // both full: 4 x 5% and 5 x 4%
    EXPECT_EQ(Tidecaller::RaisedTick(0, 20, 20), 0u);
}

TEST(EnchantTidecallerTest, ATickNeverShrinksOrOverflows)
{
    EXPECT_EQ(Tidecaller::RaisedTick(1000, -5, -5), 1000u);
    EXPECT_EQ(Tidecaller::RaisedTick(0x7FFFFFFF, 20, 20), 0x7FFFFFFFu);
}

TEST(EnchantTidecallerTest, TheRainGrowsBySixSecondsAtMost)
{
    int32 added = 0;
    for (int tick = 0; tick < 10; ++tick)
        added += NatureHeal::FittingExtension(Tidecaller::EXTEND_MS, added, Tidecaller::EXTEND_LIMIT_MS);

    EXPECT_EQ(NatureHeal::FittingExtension(Tidecaller::EXTEND_MS, 0, Tidecaller::EXTEND_LIMIT_MS), 1000);
    EXPECT_EQ(added, 6000);
}
}
