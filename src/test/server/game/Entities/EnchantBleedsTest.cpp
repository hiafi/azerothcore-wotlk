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

// Custom: classless enchants W4, bleeds you applied - pins the pure rules (EnchantBleeds.h). No Player or world is
// needed.

#include "EnchantBleeds.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantBleedsTest, TheBleedMechanicMakesABleed)
{
    EXPECT_EQ(Bleeds::BLEED_MASK, 1ULL << 15);
    EXPECT_TRUE(Bleeds::IsBleedMask(1ULL << MECHANIC_BLEED));
    EXPECT_TRUE(Bleeds::IsBleedMask((1ULL << MECHANIC_BLEED) | (1ULL << MECHANIC_SNARE)));   // a bleed that slows
    EXPECT_FALSE(Bleeds::IsBleedMask(0));
    EXPECT_FALSE(Bleeds::IsBleedMask(1ULL << MECHANIC_SNARE));
    EXPECT_FALSE(Bleeds::IsBleedMask(1ULL << MECHANIC_STUN));
}

TEST(EnchantBleedsTest, OnlyTheCastersOwnBleedsCount)
{
    uint64 const bleed = 1ULL << MECHANIC_BLEED;
    EXPECT_TRUE(Bleeds::Counts(bleed, true));
    EXPECT_FALSE(Bleeds::Counts(bleed, false));                       // another player's Rend
    EXPECT_FALSE(Bleeds::Counts(1ULL << MECHANIC_SILENCE, true));     // a silence alone is no bleed
    EXPECT_FALSE(Bleeds::Counts(0, true));
}
}
