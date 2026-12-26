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

// Custom: classless enchants W2, the shared Eclipse trigger - pins the pure rules (EnchantEclipse.h): one side at a
// time, each side once per 30 s, the two sides apart. No Player or world is needed.

#include "EnchantEclipse.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::Eclipse;

TEST(EnchantEclipseTest, EachSideHasItsOwnEclipse)
{
    EXPECT_EQ(SpellOf(Side::Solar), 48517u);
    EXPECT_EQ(SpellOf(Side::Lunar), 48518u);
}

TEST(EnchantEclipseTest, AFreshCasterCanEnterEitherSide)
{
    Limits const fresh;
    EXPECT_TRUE(CanEnter(fresh, Side::Solar, false, false, 0));
    EXPECT_TRUE(CanEnter(fresh, Side::Lunar, false, false, 5000));
}

TEST(EnchantEclipseTest, NoSideWhileOneIsUp)
{
    Limits const fresh;
    EXPECT_FALSE(CanEnter(fresh, Side::Solar, true, false, 1000));
    EXPECT_FALSE(CanEnter(fresh, Side::Lunar, true, false, 1000));
    EXPECT_FALSE(CanEnter(fresh, Side::Solar, false, true, 1000));
    EXPECT_FALSE(CanEnter(fresh, Side::Lunar, false, true, 1000));
}

TEST(EnchantEclipseTest, ASideWaitsThirtySeconds)
{
    Limits const after = AfterEntering(Limits{}, Side::Solar, 10000);
    EXPECT_EQ(after.solarReadyAt, 10000u + SIDE_LIMIT_MS);
    EXPECT_FALSE(CanEnter(after, Side::Solar, false, false, 10000));
    EXPECT_FALSE(CanEnter(after, Side::Solar, false, false, 39999));
    EXPECT_TRUE(CanEnter(after, Side::Solar, false, false, 40000));
}

TEST(EnchantEclipseTest, TheOtherSideKeepsItsOwnLimit)
{
    Limits limits = AfterEntering(Limits{}, Side::Lunar, 1000);
    EXPECT_EQ(limits.solarReadyAt, 0u);
    EXPECT_TRUE(CanEnter(limits, Side::Solar, false, false, 2000));

    limits = AfterEntering(limits, Side::Solar, 17000);
    EXPECT_EQ(limits.lunarReadyAt, 31000u);
    EXPECT_EQ(limits.solarReadyAt, 47000u);
    EXPECT_TRUE(CanEnter(limits, Side::Lunar, false, false, 31000));
    EXPECT_FALSE(CanEnter(limits, Side::Solar, false, false, 31000));
}
}
