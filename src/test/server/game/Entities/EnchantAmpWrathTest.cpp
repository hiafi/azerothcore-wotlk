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

// Custom: classless enchants W1, Swarming Wrath - pins the pure rules (EnchantAmpWrath.h). No Player or world is
// needed.

#include "EnchantAmpWrath.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAmpWrathTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(AmpWrath::SPELL_AMP_WRATH_AURA,
              226900u + 10u * (ENCHANT_AMP_WRATH - ENCHANT_AMP_SHADOW_BOLT));
}

TEST(EnchantAmpWrathTest, EachCritAddsTwoSecondsUpToSix)
{
    int32 const base = 14000;
    int32 max = base;
    int32 const expected[] = { 2000, 2000, 2000, 0, 0 };
    for (int32 extend : expected)
    {
        EXPECT_EQ(AmpWrath::ExtensionMs(max, base), extend);
        max += AmpWrath::ExtensionMs(max, base);
    }
    EXPECT_EQ(max, base + AmpWrath::CAP_MS);
}

TEST(EnchantAmpWrathTest, TheLastCritFillsOnlyTheRoomLeft)
{
    EXPECT_EQ(AmpWrath::ExtensionMs(14000 + 5000, 14000), 1000);
    EXPECT_EQ(AmpWrath::ExtensionMs(14000 + 7000, 14000), 0);
}

TEST(EnchantAmpWrathTest, ANewApplicationStartsAFreshCap)
{
    // A recast resets the maximum to the base: the full 6 s are there again.
    EXPECT_EQ(AmpWrath::ExtensionMs(14000, 14000), AmpWrath::EXTEND_MS);
    EXPECT_EQ(AmpWrath::ExtensionMs(0, 14000), 0);
    EXPECT_EQ(AmpWrath::ExtensionMs(14000, 0), 0);
}
}
