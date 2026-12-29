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

// Custom: classless enchants W8, Holy Radiance - pins the pure rules (EnchantHolyRadiance.h). No Player or world is
// needed.

#include "EnchantHolyRadiance.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantHolyRadianceTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(HolyRadiance::SPELL_HOLY_RADIANCE_AURA,
              227780u + 20u * (ENCHANT_HOLY_RADIANCE - ENCHANT_CAUTERIZING_FLAMES));
}

// Clauses count from 1, in the order of the definitions.
TEST(EnchantHolyRadianceTest, TheClauses)
{
    EXPECT_EQ(HolyRadiance::CLAUSE_SPREAD, 1);
    EXPECT_EQ(HolyRadiance::CLAUSE_COST, 2);
    EXPECT_EQ(HolyRadiance::CLAUSE_PENANCE, 3);
}

TEST(EnchantHolyRadianceTest, GreaterHealAndFlashHealSpread)
{
    EXPECT_TRUE(HolyRadiance::IsSpreadingHeal(2060));
    EXPECT_TRUE(HolyRadiance::IsSpreadingHeal(2061));
    EXPECT_FALSE(HolyRadiance::IsSpreadingHeal(47750));     // Penance
    EXPECT_FALSE(HolyRadiance::IsSpreadingHeal(596));       // Prayer of Healing
    EXPECT_FALSE(HolyRadiance::IsSpreadingHeal(139));       // Renew
}

TEST(EnchantHolyRadianceTest, OnlyTheFirstPenanceBoltConsumes)
{
    EXPECT_TRUE(HolyRadiance::ConsumesRenew(47750, 1));
    EXPECT_FALSE(HolyRadiance::ConsumesRenew(47750, 0));
    EXPECT_FALSE(HolyRadiance::ConsumesRenew(47750, 2));
    EXPECT_FALSE(HolyRadiance::ConsumesRenew(47750, 3));
    EXPECT_FALSE(HolyRadiance::ConsumesRenew(200160, 1));   // Empowered Penance's extra bolts
    EXPECT_FALSE(HolyRadiance::ConsumesRenew(47666, 1));    // the damage bolt
}

TEST(EnchantHolyRadianceTest, TheShare)
{
    EXPECT_EQ(HolyRadiance::Share(4000, 15), 600u);
    EXPECT_EQ(HolyRadiance::Share(4000, 10), 400u);
    EXPECT_EQ(HolyRadiance::Share(4000, 0), 0u);
    EXPECT_EQ(HolyRadiance::Share(4000, -5), 0u);
    EXPECT_EQ(HolyRadiance::Share(4000000000u, 15), 600000000u);
}

// Renew: 15 s, a tick every 3 s.
TEST(EnchantHolyRadianceTest, TheRestOfARenew)
{
    EXPECT_EQ(HolyRadiance::RenewRest(100, 15000, 3000, 0), 500u);
    EXPECT_EQ(HolyRadiance::RenewRest(100, 15000, 3000, 2), 300u);
    EXPECT_EQ(HolyRadiance::RenewRest(100, 15000, 3000, 4), 100u);
    EXPECT_EQ(HolyRadiance::RenewRest(100, 15000, 3000, 5), 0u);
    EXPECT_EQ(HolyRadiance::RenewRest(100, 15000, 3000, 9), 0u);
    // Extended by 3 s: one more tick.
    EXPECT_EQ(HolyRadiance::RenewRest(100, 18000, 3000, 4), 200u);
    // Hasted to 2.5 s: six whole ticks. To 2 s: seven and a half, the half paid by the last tick.
    EXPECT_EQ(HolyRadiance::RenewRest(100, 15000, 2500, 0), 600u);
    EXPECT_EQ(HolyRadiance::RenewRest(100, 15000, 2000, 6), 150u);
    EXPECT_EQ(HolyRadiance::RenewRest(100, 15000, 2000, 7), 0u);
    // Nothing to pay, and a permanent aura (-1).
    EXPECT_EQ(HolyRadiance::RenewRest(0, 15000, 3000, 0), 0u);
    EXPECT_EQ(HolyRadiance::RenewRest(100, -1, 3000, 0), 0u);
    EXPECT_EQ(HolyRadiance::RenewRest(100, 15000, 0, 0), 0u);
}
}
