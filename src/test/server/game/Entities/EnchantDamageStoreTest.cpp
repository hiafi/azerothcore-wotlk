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

// Custom: classless enchants W10, the damage-taken store - pins the pure rules (EnchantDamageStore.h). No Unit is
// needed.

#include "EnchantDamageStore.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::DamageStore;

TEST(EnchantDamageStoreTest, OnlyDamageFromSomeoneElseCounts)
{
    EXPECT_TRUE(Counts(false, 1));
    EXPECT_FALSE(Counts(false, 0));     // fully absorbed
    EXPECT_FALSE(Counts(true, 500));    // a fall
}

TEST(EnchantDamageStoreTest, PaysWhenItRanOutOrWasPutOnAgain)
{
    EXPECT_TRUE(Pays(false, true));
    EXPECT_TRUE(Pays(true, false));
    EXPECT_FALSE(Pays(false, false));   // death, a dispel, moved to another ally
}

TEST(EnchantDamageStoreTest, PaysAShare)
{
    EXPECT_EQ(Share(1000, 30), 300u);
    EXPECT_EQ(Share(999, 30), 299u);
    EXPECT_EQ(Share(0, 30), 0u);
    EXPECT_EQ(Share(-5, 30), 0u);
    EXPECT_EQ(Share(1000, 0), 0u);
    EXPECT_EQ(Share(2147483647, 100), 2147483647u);
}
}
