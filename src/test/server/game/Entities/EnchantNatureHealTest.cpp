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

// Custom: classless enchants W9 - pins the pure rules the Nature healers share (EnchantNatureHeal.h,
// Heal::IsNaturePeriodicHeal). No Player or world is needed.

#include "EnchantNatureHeal.h"
#include "HealMechanics.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::NatureHeal;

TEST(EnchantNatureHealTest, BothFamiliesNatureHealsOverTimeCount)
{
    // Family and school of the live rows, 2026-12-29. Shaman: 61295, 51945. Druid: 774, 200568, 8936, 33763, 48438,
    // 200563, 200567, and the enchant's 227961.
    EXPECT_TRUE(Heal::IsNaturePeriodicHeal(SPELLFAMILY_SHAMAN, SPELL_SCHOOL_MASK_NATURE, true));
    EXPECT_TRUE(Heal::IsNaturePeriodicHeal(SPELLFAMILY_DRUID, SPELL_SCHOOL_MASK_NATURE, true));
}

TEST(EnchantNatureHealTest, OtherHealsDoNotCount)
{
    EXPECT_FALSE(Heal::IsNaturePeriodicHeal(SPELLFAMILY_PRIEST, SPELL_SCHOOL_MASK_HOLY, true));     // Renew
    EXPECT_FALSE(Heal::IsNaturePeriodicHeal(SPELLFAMILY_SHAMAN, SPELL_SCHOOL_MASK_NATURE, false));  // Healing Rain
    EXPECT_FALSE(Heal::IsNaturePeriodicHeal(SPELLFAMILY_GENERIC, SPELL_SCHOOL_MASK_NATURE, true));  // from an item
}

TEST(EnchantNatureHealTest, OnlyALongerOneWouldBeShortened)
{
    EXPECT_TRUE(WouldShorten(21001, 21000));
    EXPECT_FALSE(WouldShorten(21000, 21000));
    EXPECT_FALSE(WouldShorten(3000, 21000));
    EXPECT_TRUE(WouldShorten(-1, 21000));
}

TEST(EnchantNatureHealTest, TheNextTickKeepsItsTime)
{
    EXPECT_EQ(KeptTimer(1200, 3000), 1200);
    EXPECT_EQ(KeptTimer(2900, 2500), 2500);
}

TEST(EnchantNatureHealTest, AnExtensionStopsAtItsLimit)
{
    EXPECT_EQ(FittingExtension(1000, 0, 6000), 1000);
    EXPECT_EQ(FittingExtension(1000, 5000, 6000), 1000);
    EXPECT_EQ(FittingExtension(1000, 5500, 6000), 500);
    EXPECT_EQ(FittingExtension(1000, 6000, 6000), 0);
    EXPECT_EQ(FittingExtension(1000, 7000, 6000), 0);
    EXPECT_EQ(FittingExtension(0, 0, 6000), 0);
}

TEST(EnchantNatureHealTest, ALivingSeedHoldsTheTalentsShare)
{
    EXPECT_EQ(LivingSeedAmount(1999, 10), 199);
    EXPECT_EQ(LivingSeedAmount(2000, 30), 600);
    EXPECT_EQ(LivingSeedAmount(2000, 0), 0);
    EXPECT_EQ(LivingSeedAmount(0, 30), 0);
}
}
