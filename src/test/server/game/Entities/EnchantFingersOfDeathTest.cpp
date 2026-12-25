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

// Custom: classless enchants W1, Fingers of Death - pins the pure rules (EnchantFingersOfDeath.h). No Player or world
// is needed.

#include "EnchantFingersOfDeath.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantFingersOfDeathTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(FingersOfDeath::SPELL_FINGERS_OF_DEATH_AURA,
              226400u + 20u * (ENCHANT_FINGERS_OF_DEATH - ENCHANT_MIDNIGHT_FLAMES));
}

TEST(EnchantFingersOfDeathTest, AGrantIsTwoCharges)
{
    EXPECT_EQ(FingersOfDeath::GRANTED_CHARGES, 2);
}

TEST(EnchantFingersOfDeathTest, EachIceLanceSpendsOne)
{
    EXPECT_EQ(FingersOfDeath::ChargesAfterSpend(2), 1);
    EXPECT_EQ(FingersOfDeath::ChargesAfterSpend(1), 0);
    EXPECT_EQ(FingersOfDeath::ChargesAfterSpend(0), 0);
}

TEST(EnchantFingersOfDeathTest, TwoClauses)
{
    EXPECT_EQ(FingersOfDeath::CLAUSE_LANCE, 1);
    EXPECT_EQ(FingersOfDeath::CLAUSE_VAMPIRIC_TOUCH, 2);
}
}
