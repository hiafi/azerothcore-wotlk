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

// Custom: classless enchants W9, Disciple of the Tides - pins the pure rules (EnchantDiscipleOfTheTides.h). No Player
// or world is needed.

#include "EnchantDiscipleOfTheTides.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantDiscipleOfTheTidesTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(DiscipleOfTheTides::SPELL_DISCIPLE_OF_THE_TIDES_AURA,
              227920u + 20u * (ENCHANT_DISCIPLE_OF_THE_TIDES - ENCHANT_ORACLE_OF_THE_ECLIPSE));
}

TEST(EnchantDiscipleOfTheTidesTest, TheClausesCountFromOne)
{
    EXPECT_EQ(DiscipleOfTheTides::CLAUSE_BLESSED_WAVES, 1);
    EXPECT_EQ(DiscipleOfTheTides::CLAUSE_TIDAL_SHIELD, 2);
}

TEST(EnchantDiscipleOfTheTidesTest, TheShieldIsAShareOfTheWholeHeal)
{
    EXPECT_EQ(DiscipleOfTheTides::ShieldAmount(3000, 3000, 50, 10), 1500);
    EXPECT_EQ(DiscipleOfTheTides::ShieldAmount(3000, 1, 50, 10), 1500);     // any of it landed: the full share
    EXPECT_EQ(DiscipleOfTheTides::ShieldAmount(3000, 0, 50, 10), 300);      // all of it was overhealing
    EXPECT_EQ(DiscipleOfTheTides::ShieldAmount(0, 0, 50, 10), 0);
    EXPECT_EQ(DiscipleOfTheTides::ShieldAmount(100000000, 1, 50, 10), 50000000);
}

TEST(EnchantDiscipleOfTheTidesTest, TheLargerShieldStays)
{
    EXPECT_EQ(DiscipleOfTheTides::KeptShield(1500, 0), 1500);
    EXPECT_EQ(DiscipleOfTheTides::KeptShield(300, 900), 900);   // an overheal never shrinks the running shield
    EXPECT_EQ(DiscipleOfTheTides::KeptShield(1500, 900), 1500); // and they never add up
}
}
