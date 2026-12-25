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

// Custom: classless enchants W1, Gathering Dread - pins the pure rules (EnchantAmpHaunt.h). No Player or world is
// needed.

#include "EnchantAmpHaunt.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAmpHauntTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(AmpHaunt::SPELL_AMP_HAUNT_AURA,
              226900u + 10u * (ENCHANT_AMP_HAUNT - ENCHANT_AMP_SHADOW_BOLT));
}

TEST(EnchantAmpHauntTest, OnlyTicksOnALivingHauntedTargetAreStored)
{
    EXPECT_TRUE(AmpHaunt::Stores(true, true, 100));
    EXPECT_FALSE(AmpHaunt::Stores(false, true, 100));      // the killing tick
    EXPECT_FALSE(AmpHaunt::Stores(true, false, 100));      // no Haunt of yours on it
    EXPECT_FALSE(AmpHaunt::Stores(true, true, 0));         // fully absorbed
}

TEST(EnchantAmpHauntTest, TheStoreReleasesFifteenPercent)
{
    int32 stored = 0;
    for (uint32 tick : { 400u, 600u, 1000u })
        stored = AmpHaunt::AddToStore(stored, tick);
    EXPECT_EQ(stored, 2000);
    EXPECT_EQ(AmpHaunt::ReleaseDamage(stored), 300);
    EXPECT_EQ(AmpHaunt::ReleaseDamage(0), 0);
    EXPECT_EQ(AmpHaunt::ReleaseDamage(-5), 0);
}

TEST(EnchantAmpHauntTest, TheStoreDoesNotOverflow)
{
    EXPECT_EQ(AmpHaunt::AddToStore(2147483000, 100000u), 2147483647);
    EXPECT_EQ(AmpHaunt::ReleaseDamage(2147483647), 322122547);
}

TEST(EnchantAmpHauntTest, EveryEndReleasesButTheTargetsDeath)
{
    EXPECT_TRUE(AmpHaunt::Releases(true, false));           // cast again
    EXPECT_TRUE(AmpHaunt::Releases(false, false));          // expired, dispelled, moved
    EXPECT_FALSE(AmpHaunt::Releases(false, true));          // the target died
}
}
