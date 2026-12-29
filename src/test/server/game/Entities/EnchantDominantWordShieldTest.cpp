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

// Custom: classless enchants W8, Dominant Word: Shield - pins the pure rules (EnchantDominantWordShield.h). No Player
// or world is needed.

#include "EnchantDominantWordShield.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantDominantWordShieldTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(DominantWordShield::SPELL_DOMINANT_WORD_SHIELD_AURA,
              227780u + 20u * (ENCHANT_DOMINANT_WORD_SHIELD - ENCHANT_CAUTERIZING_FLAMES));
}

// Clauses count from 1, in the order of the definitions.
TEST(EnchantDominantWordShieldTest, TheClauses)
{
    EXPECT_EQ(DominantWordShield::CLAUSE_SHIELD, 1);
    EXPECT_EQ(DominantWordShield::CLAUSE_RAPTURE, 2);
}

TEST(EnchantDominantWordShieldTest, OnlyPowerWordShield)
{
    EXPECT_TRUE(DominantWordShield::IsShieldSpell(17));
    EXPECT_FALSE(DominantWordShield::IsShieldSpell(200155));    // Greater Power Word: Shield
}

TEST(EnchantDominantWordShieldTest, TheRaisedAmount)
{
    EXPECT_EQ(DominantWordShield::Raised(1000, 250), 2500);
    EXPECT_EQ(DominantWordShield::Raised(1001, 250), 2502);
    EXPECT_EQ(DominantWordShield::Raised(55, 200), 110);
    EXPECT_EQ(DominantWordShield::Raised(2000000000, 250), 0x7FFFFFFF);
    // No number on the aura: nothing changes.
    EXPECT_EQ(DominantWordShield::Raised(1000, 0), 1000);
    EXPECT_EQ(DominantWordShield::Raised(1000, 100), 1000);
    EXPECT_EQ(DominantWordShield::Raised(0, 250), 0);
}

TEST(EnchantDominantWordShieldTest, TheShieldIsShortAndTheCooldownShorter)
{
    EXPECT_EQ(DominantWordShield::SHIELD_DURATION_MS, 5000);
    EXPECT_EQ(DominantWordShield::COOLDOWN_CUT_MS, 1000u);
}
}
