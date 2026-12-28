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

// Custom: classless enchants W6, Elemental Assassin - pins the pure rules (EnchantElementalAssassin.h). No Player or
// world is needed.

#include "EnchantElementalAssassin.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantElementalAssassinTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(ElementalAssassin::SPELL_ELEMENTAL_ASSASSIN_AURA,
              227350u + 20u * (ENCHANT_ELEMENTAL_ASSASSIN - ENCHANT_TEMPLAR_OF_FLAME));
}
TEST(EnchantElementalAssassinTest, EachShockGrantsTheBladeOfItsElement)
{
    using namespace ElementalAssassin;
    EXPECT_EQ(BladeOf(SPELL_EARTH_SHOCK), uint32(SPELL_BLADE_NATURE));
    EXPECT_EQ(BladeOf(SPELL_FLAME_SHOCK), uint32(SPELL_BLADE_FIRE));
    EXPECT_EQ(BladeOf(SPELL_FROST_SHOCK), uint32(SPELL_BLADE_FROST));
    EXPECT_EQ(BladeOf(SPELL_BACKSTAB), 0u);
    EXPECT_EQ(BladeOf(403), 0u);    // Lightning Bolt
    EXPECT_EQ(BladeOf(0), 0u);
}

TEST(EnchantElementalAssassinTest, EachBladeHasItsOwnBackstabHalf)
{
    using namespace ElementalAssassin;
    EXPECT_EQ(BackstabHalfOf(SPELL_BLADE_NATURE), uint32(SPELL_BLADE_NATURE_BACKSTAB));
    EXPECT_EQ(BackstabHalfOf(SPELL_BLADE_FIRE), uint32(SPELL_BLADE_FIRE_BACKSTAB));
    EXPECT_EQ(BackstabHalfOf(SPELL_BLADE_FROST), uint32(SPELL_BLADE_FROST_BACKSTAB));
    EXPECT_EQ(BackstabHalfOf(SPELL_BLADE_NATURE_BACKSTAB), 0u);
    EXPECT_EQ(BackstabHalfOf(SPELL_ELEMENTAL_ASSASSIN_BUFF), 0u);
}

TEST(EnchantElementalAssassinTest, OnlyTheShockCastCounts)
{
    using namespace ElementalAssassin;
    EXPECT_TRUE(CountsAsShockCast(SPELL_EARTH_SHOCK, false));
    EXPECT_TRUE(CountsAsShockCast(SPELL_FLAME_SHOCK, false));
    EXPECT_TRUE(CountsAsShockCast(SPELL_FROST_SHOCK, false));
    EXPECT_FALSE(CountsAsShockCast(SPELL_EARTH_SHOCK, true));   // Earthen Ascendance's copies
    EXPECT_FALSE(CountsAsShockCast(SPELL_FLAME_SHOCK, true));   // Elemental Weapons' spread
    EXPECT_FALSE(CountsAsShockCast(SPELL_BACKSTAB, false));
}

TEST(EnchantElementalAssassinTest, TheEmpoweredShockHitsThirtyPercentHarder)
{
    using namespace ElementalAssassin;
    EXPECT_EQ(EmpoweredHit(1000, 30), 1300);
    EXPECT_EQ(EmpoweredHit(1001, 30), 1301);    // rounded down
    EXPECT_EQ(EmpoweredHit(1000, 0), 1000);
    EXPECT_EQ(EmpoweredHit(1000, -10), 1000);   // never less
    EXPECT_EQ(EmpoweredHit(0, 30), 0);
    EXPECT_EQ(EmpoweredHit(-5, 30), 0);
}

TEST(EnchantElementalAssassinTest, TheEmpoweredShockLastsThreeSecondsLonger)
{
    using namespace ElementalAssassin;
    EXPECT_EQ(ExtendedDuration(12000, 3), 15000);
    EXPECT_EQ(ExtendedDuration(7500, 3), 10500);
    EXPECT_EQ(ExtendedDuration(12000, 0), 12000);
    EXPECT_EQ(ExtendedDuration(-1, 3), -1);     // an aura without a duration is left alone
    EXPECT_EQ(ExtendedDuration(0, 3), 0);
}

TEST(EnchantElementalAssassinTest, TheClausesAreOneBased)
{
    using namespace ElementalAssassin;
    EXPECT_EQ(CLAUSE_BLADES, 1);
    EXPECT_EQ(CLAUSE_ASSASSIN, 2);
}
}
