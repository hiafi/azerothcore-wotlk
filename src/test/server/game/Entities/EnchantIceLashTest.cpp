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

// Custom: classless enchants P1, Ice Lash - pins the pure rules (EnchantIceLash.h). No Player or world is needed.

#include "EnchantIceLash.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantIceLashTest, TheAurasStartTheirIdBlocks)
{
    EXPECT_EQ(IceLash::SPELL_ICE_LASH_AURA, 226220u + 20u * (ENCHANT_ICE_LASH - ENCHANT_PURE_SHADOW));
}

TEST(EnchantIceLashTest, FrostbrandRaisesTheHitByThePercent)
{
    EXPECT_EQ(IceLash::HitDamage(1000, true, 40), 1400);
    EXPECT_EQ(IceLash::HitDamage(7, true, 40), 9);
}

TEST(EnchantIceLashTest, WithoutFrostbrandTheHitStays)
{
    EXPECT_EQ(IceLash::HitDamage(1000, false, 40), 1000);
}

TEST(EnchantIceLashTest, NothingRaisesAMissOrLowersAHit)
{
    EXPECT_EQ(IceLash::HitDamage(0, true, 40), 0);
    EXPECT_EQ(IceLash::HitDamage(-5, true, 40), -5);
    EXPECT_EQ(IceLash::HitDamage(1000, true, -40), 1000);
}

TEST(EnchantIceLashTest, AHugeHitDoesNotOverflowOnTheWay)
{
    EXPECT_EQ(IceLash::HitDamage(1'000'000'000, true, 40), 1'400'000'000);
}
}
