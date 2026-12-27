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

// Custom: classless enchants W4, Titanic Mutilate - pins the pure rules (EnchantTitanicMutilate.h). No Player or world
// is needed.

#include "EnchantTitanicMutilate.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantTitanicMutilateTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(TitanicMutilate::SPELL_TITANIC_MUTILATE_AURA,
              227030u + 20u * (ENCHANT_TITANIC_MUTILATE - ENCHANT_MASTER_OF_SHADOWS));
}

TEST(EnchantTitanicMutilateTest, TheTwinAndItsStrikeFollowTheAura)
{
    EXPECT_EQ(TitanicMutilate::SPELL_TITANIC_MUTILATE, TitanicMutilate::SPELL_TITANIC_MUTILATE_AURA + 1);
    EXPECT_EQ(TitanicMutilate::SPELL_TITANIC_MUTILATE_STRIKE, TitanicMutilate::SPELL_TITANIC_MUTILATE_AURA + 2);
    EXPECT_EQ(TitanicMutilate::CLAUSE_TITANIC_MUTILATE, 1);
}

TEST(EnchantTitanicMutilateTest, ABleedOfYoursRaisesTheStrikeByTwentyPercent)
{
    EXPECT_EQ(TitanicMutilate::StrikeDamage(1000, true), 1200);
    EXPECT_EQ(TitanicMutilate::StrikeDamage(1000, false), 1000);
    EXPECT_EQ(TitanicMutilate::StrikeDamage(1234, true), 1481);    // 1480.8 rounds up
    EXPECT_EQ(TitanicMutilate::StrikeDamage(0, true), 0);
}
}
