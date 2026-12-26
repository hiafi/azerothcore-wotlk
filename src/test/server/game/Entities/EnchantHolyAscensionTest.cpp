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

// Custom: classless enchants W3, Holy Ascension - pins the pure rules (EnchantHolyAscension.h). No Player or world is
// needed.

#include "EnchantHolyAscension.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantHolyAscensionTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(HolyAscension::SPELL_HOLY_ASCENSION_AURA,
              226740u + 20u * (ENCHANT_HOLY_ASCENSION - ENCHANT_ARCANE_THUNDER_SEER));
    EXPECT_EQ(HolyAscension::SPELL_HOLY_ASCENSION_BUFF, HolyAscension::SPELL_HOLY_ASCENSION_AURA + 1);
    EXPECT_EQ(HolyAscension::SPELL_ASCENDED_WAVE, HolyAscension::SPELL_HOLY_ASCENSION_AURA + 2);
    EXPECT_EQ(HolyAscension::SPELL_LIGHT_OF_THE_ASCENDED, HolyAscension::SPELL_HOLY_ASCENSION_AURA + 3);
}

TEST(EnchantHolyAscensionTest, OnlyHolyFireGrants)
{
    EXPECT_TRUE(HolyAscension::Grants(HolyAscension::SPELL_HOLY_FIRE));
    EXPECT_FALSE(HolyAscension::Grants(HolyAscension::SPELL_SMITE));
    EXPECT_FALSE(HolyAscension::Grants(HolyAscension::SPELL_EXORCISM));
}

TEST(EnchantHolyAscensionTest, EachPartComesOnlyWithItsClause)
{
    EXPECT_EQ(HolyAscension::PartAmount(true, HolyAscension::EXORCISM_BONUS_PCT), 30);
    EXPECT_EQ(HolyAscension::PartAmount(false, HolyAscension::EXORCISM_BONUS_PCT), 0);
    EXPECT_EQ(HolyAscension::PartAmount(true, HolyAscension::HOLY_SHOCK_PART), 100);
}

TEST(EnchantHolyAscensionTest, TheBuffLastsUntilBothPartsAreSpent)
{
    EXPECT_FALSE(HolyAscension::IsUsedUp(30, 100));
    EXPECT_FALSE(HolyAscension::IsUsedUp(0, 100));
    EXPECT_FALSE(HolyAscension::IsUsedUp(30, 0));
    EXPECT_TRUE(HolyAscension::IsUsedUp(0, 0));
}

TEST(EnchantHolyAscensionTest, ExorcismAndSmiteRaises)
{
    EXPECT_EQ(HolyAscension::Raised(1000, HolyAscension::EXORCISM_BONUS_PCT), 1300);
    EXPECT_EQ(HolyAscension::Raised(1000, HolyAscension::LIGHT_BONUS_PCT), 1400);
    EXPECT_EQ(HolyAscension::Raised(0, 30), 0);
    EXPECT_EQ(HolyAscension::Raised(-5, 30), 0);
}

TEST(EnchantHolyAscensionTest, TheWaveIsHalfTheRaisedHitWithoutTheTargetsTakenModifiers)
{
    EXPECT_EQ(HolyAscension::WaveDamage(1300, 1.0f), 650);
    EXPECT_EQ(HolyAscension::WaveDamage(1300, 1.3f), 500);
    EXPECT_EQ(HolyAscension::WaveDamage(1300, 0.0f), 650);
    EXPECT_EQ(HolyAscension::WaveDamage(0, 1.0f), 0);
}

TEST(EnchantHolyAscensionTest, OnlyARealHolyShockIsASureCrit)
{
    EXPECT_TRUE(HolyAscension::ForcesCrit(HolyAscension::SPELL_HOLY_SHOCK_DAMAGE, true, 100, true));
    EXPECT_FALSE(HolyAscension::ForcesCrit(HolyAscension::SPELL_HOLY_SHOCK_DAMAGE, false, 100, true)); // Divine Toll
    EXPECT_FALSE(HolyAscension::ForcesCrit(HolyAscension::SPELL_HOLY_SHOCK_DAMAGE, true, 0, true));    // spent
    EXPECT_FALSE(HolyAscension::ForcesCrit(HolyAscension::SPELL_HOLY_SHOCK_DAMAGE, true, 100, false)); // no clause
    EXPECT_FALSE(HolyAscension::ForcesCrit(HolyAscension::SPELL_EXORCISM, true, 100, true));
}

TEST(EnchantHolyAscensionTest, TheWaveHitsAtMostFive)
{
    EXPECT_EQ(HolyAscension::WaveCount(0), 0u);
    EXPECT_EQ(HolyAscension::WaveCount(2), 2u);
    EXPECT_EQ(HolyAscension::WaveCount(8), 5u);
}
}
