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

// Custom: classless enchants W2, Solar Flare - pins the pure rules (EnchantSolarFlare.h). No Player or world is needed.

#include "EnchantSolarFlare.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantSolarFlareTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(SolarFlare::SPELL_SOLAR_FLARE_AURA,
              226600u + 20u * (ENCHANT_SOLAR_FLARE - ENCHANT_ASTRAL_BOMBER));
}

TEST(EnchantSolarFlareTest, SolarRaisesFireSpells)
{
    EXPECT_FLOAT_EQ(SolarFlare::SolarFirePct(true, false, 30.0f, 0.0f, 0.0f), 30.0f);
    EXPECT_FLOAT_EQ(SolarFlare::SolarFirePct(true, false, 30.0f, 0.0f, 20.0f), 50.0f);    // with the Mastery share
}

TEST(EnchantSolarFlareTest, NothingWithoutSolarOrForOtherSchools)
{
    EXPECT_FLOAT_EQ(SolarFlare::SolarFirePct(true, false, 0.0f, 0.0f, 20.0f), 0.0f);      // Lunar or none: no bonus
    EXPECT_FLOAT_EQ(SolarFlare::SolarFirePct(false, false, 30.0f, 0.0f, 0.0f), 0.0f);     // Arcane, Frost, ...
    EXPECT_FLOAT_EQ(SolarFlare::SolarFirePct(false, true, 30.0f, 0.0f, 0.0f), 0.0f);      // Nature: Eclipse's own
}

TEST(EnchantSolarFlareTest, ASpellWithNatureIsNotRaisedTwice)
{
    EXPECT_FLOAT_EQ(SolarFlare::SolarFirePct(true, true, 30.0f, 0.0f, 0.0f), 0.0f);
}

TEST(EnchantSolarFlareTest, CelestialAlignmentCountsAsSolar)
{
    EXPECT_FLOAT_EQ(SolarFlare::SolarFirePct(true, false, 0.0f, 30.0f, 0.0f), 30.0f);
    EXPECT_FLOAT_EQ(SolarFlare::SolarFirePct(true, false, 20.0f, 30.0f, 10.0f), 40.0f);   // at least its amount
    EXPECT_FLOAT_EQ(SolarFlare::SolarFirePct(true, false, 40.0f, 30.0f, 0.0f), 40.0f);
}

TEST(EnchantSolarFlareTest, TheClausesAreTheDataOnes)
{
    EXPECT_EQ(SolarFlare::CLAUSE_HOT_STREAK, 1);
    EXPECT_EQ(SolarFlare::CLAUSE_SOLAR_FIRE, 2);
    EXPECT_EQ(SolarFlare::SPELL_WRATH, 5176u);
}
}
