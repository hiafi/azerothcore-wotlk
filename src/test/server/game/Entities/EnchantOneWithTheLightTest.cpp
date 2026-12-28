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

// Custom: classless enchants W6, One With The Light - pins the pure rules (EnchantOneWithTheLight.h). No Player or
// world is needed.

#include "EnchantOneWithTheLight.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantOneWithTheLightTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(OneWithTheLight::SPELL_ONE_WITH_THE_LIGHT_AURA,
              227350u + 20u * (ENCHANT_ONE_WITH_THE_LIGHT - ENCHANT_TEMPLAR_OF_FLAME));
    EXPECT_EQ(OneWithTheLight::SPELL_HOLY_HIT, OneWithTheLight::SPELL_ONE_WITH_THE_LIGHT_AURA + 1u);
    EXPECT_EQ(OneWithTheLight::SPELL_EMPOWERED_LIGHT, OneWithTheLight::SPELL_ONE_WITH_THE_LIGHT_AURA + 2u);
}

TEST(EnchantOneWithTheLightTest, OnlyCrusaderStrikeAndDivineStormAreStrikes)
{
    EXPECT_TRUE(OneWithTheLight::IsStrike(35395));
    EXPECT_TRUE(OneWithTheLight::IsStrike(53385));
    EXPECT_FALSE(OneWithTheLight::IsStrike(OneWithTheLight::SPELL_HOLY_HIT));    // the hit never re-enters
    EXPECT_FALSE(OneWithTheLight::IsStrike(879));       // Exorcism
    EXPECT_FALSE(OneWithTheLight::IsStrike(201060));    // Judgement
}

TEST(EnchantOneWithTheLightTest, HolyFireSpendsTheStacks)
{
    EXPECT_TRUE(OneWithTheLight::SpendsEmpoweredLight(14914, false, 1, false));
    EXPECT_TRUE(OneWithTheLight::SpendsEmpoweredLight(14914, false, 4, false));
}

TEST(EnchantOneWithTheLightTest, KindledFaithKeepsTheStacks)
{
    // Kindled Faith's -100% already makes the cast instant (default 10): the stacks are kept.
    EXPECT_FALSE(OneWithTheLight::SpendsEmpoweredLight(14914, false, 4, true));
    EXPECT_FALSE(OneWithTheLight::SpendsEmpoweredLight(14914, false, 1, true));
}

TEST(EnchantOneWithTheLightTest, TheCastStartDecides)
{
    // The state is read at the cast's start: stacks that shortened the cast are spent even if Kindled Faith procs
    // during it (W6 review finding 2), and Kindled Faith up at the start keeps them.
    bool const kindledFaithAtStart = false;
    EXPECT_TRUE(OneWithTheLight::SpendsEmpoweredLight(14914, false, 2, kindledFaithAtStart));
    EXPECT_FALSE(OneWithTheLight::SpendsEmpoweredLight(14914, false, 2, !kindledFaithAtStart));
    EXPECT_FALSE(OneWithTheLight::SpendsEmpoweredLight(14914, false, 0, kindledFaithAtStart));  // none at the start
}

TEST(EnchantOneWithTheLightTest, NothingElseSpendsThem)
{
    EXPECT_FALSE(OneWithTheLight::SpendsEmpoweredLight(14914, false, 0, false));    // no stacks
    EXPECT_FALSE(OneWithTheLight::SpendsEmpoweredLight(14914, true, 4, false));     // a triggered Holy Fire
    EXPECT_FALSE(OneWithTheLight::SpendsEmpoweredLight(585, false, 4, false));      // Smite
    EXPECT_FALSE(OneWithTheLight::SpendsEmpoweredLight(35395, false, 4, false));    // Crusader Strike
}

TEST(EnchantOneWithTheLightTest, EachStackCutsAQuarterOfTheCast)
{
    EXPECT_EQ(OneWithTheLight::HolyFireCastMs(2000, 0), 2000);
    EXPECT_EQ(OneWithTheLight::HolyFireCastMs(2000, 1), 1500);
    EXPECT_EQ(OneWithTheLight::HolyFireCastMs(2000, 2), 1000);
    EXPECT_EQ(OneWithTheLight::HolyFireCastMs(2000, 3), 500);
    EXPECT_EQ(OneWithTheLight::HolyFireCastMs(2000, 4), 0);
    EXPECT_EQ(OneWithTheLight::HolyFireCastMs(2000, 9), 0);     // never past the cap
    EXPECT_EQ(OneWithTheLight::EMPOWERED_LIGHT_MAX_STACKS, 4);
}
}
