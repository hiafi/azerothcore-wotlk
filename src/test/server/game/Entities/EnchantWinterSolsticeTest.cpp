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

// Custom: classless enchants W2, Winter Solstice - pins the pure rules (EnchantWinterSolstice.h). No Player or world is
// needed.

#include "EnchantWinterSolstice.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantWinterSolsticeTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(WinterSolstice::SPELL_WINTER_SOLSTICE_AURA,
              226600u + 20u * (ENCHANT_WINTER_SOLSTICE - ENCHANT_ASTRAL_BOMBER));
    EXPECT_EQ(WinterSolstice::SPELL_WINTER_SKY, WinterSolstice::SPELL_WINTER_SOLSTICE_AURA + 1);
    EXPECT_EQ(WinterSolstice::SPELL_COMET, WinterSolstice::SPELL_WINTER_SOLSTICE_AURA + 2);
}

TEST(EnchantWinterSolsticeTest, FrostboltAndIceLanceBuildStarsurgeSpends)
{
    using WinterSolstice::HitRole;
    EXPECT_EQ(WinterSolstice::RoleOf(116), HitRole::Builder);
    EXPECT_EQ(WinterSolstice::RoleOf(30455), HitRole::Builder);
    EXPECT_EQ(WinterSolstice::RoleOf(200333), HitRole::Spender);
    // Starfire, Wrath, Fireball, the Comet itself: nothing.
    EXPECT_EQ(WinterSolstice::RoleOf(2912), HitRole::None);
    EXPECT_EQ(WinterSolstice::RoleOf(5176), HitRole::None);
    EXPECT_EQ(WinterSolstice::RoleOf(133), HitRole::None);
    EXPECT_EQ(WinterSolstice::RoleOf(WinterSolstice::SPELL_COMET), HitRole::None);
}

TEST(EnchantWinterSolsticeTest, ASpendUsesEveryStackUpToFive)
{
    EXPECT_EQ(WinterSolstice::StacksSpent(0), 0);
    EXPECT_EQ(WinterSolstice::StacksSpent(1), 1);
    EXPECT_EQ(WinterSolstice::StacksSpent(5), 5);
    EXPECT_EQ(WinterSolstice::StacksSpent(9), 5);
}

TEST(EnchantWinterSolsticeTest, TheCometDealsOneStacksDamagePerStack)
{
    EXPECT_EQ(WinterSolstice::CometDamage(300, 1), 300);
    EXPECT_EQ(WinterSolstice::CometDamage(300, 3), 900);
    EXPECT_EQ(WinterSolstice::CometDamage(300, 5), 1500);
    EXPECT_EQ(WinterSolstice::CometDamage(300, 7), 1500);
    // A cast without a stack value still deals one stack's.
    EXPECT_EQ(WinterSolstice::CometDamage(300, 0), 300);
}

TEST(EnchantWinterSolsticeTest, OneFingersOfFrostChargePerTwoStacks)
{
    EXPECT_EQ(WinterSolstice::ChargesEarned(0), 0);
    EXPECT_EQ(WinterSolstice::ChargesEarned(1), 0);
    EXPECT_EQ(WinterSolstice::ChargesEarned(2), 1);
    EXPECT_EQ(WinterSolstice::ChargesEarned(3), 1);
    EXPECT_EQ(WinterSolstice::ChargesEarned(4), 2);
    EXPECT_EQ(WinterSolstice::ChargesEarned(5), 2);
}

TEST(EnchantWinterSolsticeTest, TheChargesStopAtTwo)
{
    EXPECT_EQ(WinterSolstice::ChargesAfterGain(0, 1), 1);
    EXPECT_EQ(WinterSolstice::ChargesAfterGain(0, 2), 2);
    EXPECT_EQ(WinterSolstice::ChargesAfterGain(1, 1), 2);
    EXPECT_EQ(WinterSolstice::ChargesAfterGain(1, 2), 2);
    EXPECT_EQ(WinterSolstice::ChargesAfterGain(2, 2), 2);
}
}
