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

// Custom: classless enchants W3, Righteous Flames - pins the pure rules (EnchantRighteousFlames.h). No Player or world
// is needed.

#include "EnchantRighteousFlames.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantRighteousFlamesTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(RighteousFlames::SPELL_RIGHTEOUS_FLAMES_AURA,
              226740u + 20u * (ENCHANT_RIGHTEOUS_FLAMES - ENCHANT_ARCANE_THUNDER_SEER));
    EXPECT_EQ(RighteousFlames::SPELL_RIGHTEOUS_FLAMES_BUFF, RighteousFlames::SPELL_RIGHTEOUS_FLAMES_AURA + 1);
    EXPECT_EQ(RighteousFlames::SPELL_RIGHTEOUS_BLAZE, RighteousFlames::SPELL_RIGHTEOUS_FLAMES_AURA + 2);
}

TEST(EnchantRighteousFlamesTest, MageAndWarlockFireSpellsWithACastTimeBuild)
{
    using RighteousFlames::IsFireBuilder;
    EXPECT_TRUE(IsFireBuilder(133, 3, 0x4, 2500, false));       // Fireball
    EXPECT_TRUE(IsFireBuilder(11366, 3, 0x4, 5000, false));     // Pyroblast, also when Hot Streak made it instant
    EXPECT_TRUE(IsFireBuilder(348, 5, 0x4, 2000, false));       // Immolate
    EXPECT_TRUE(IsFireBuilder(50796, 5, 0x24, 2500, false));    // Chaos Bolt, Fire + Shadow
    EXPECT_TRUE(IsFireBuilder(200820, 5, 0x24, 1500, false));   // Hand of Gul'dan, Shadow + Fire
    EXPECT_TRUE(IsFireBuilder(RighteousFlames::SPELL_FUEGO, 0, 0x4, 2000, false));
}

TEST(EnchantRighteousFlamesTest, InstantChanneledOtherSchoolsAndOtherClassesDoNot)
{
    using RighteousFlames::IsFireBuilder;
    EXPECT_FALSE(IsFireBuilder(2136, 3, 0x4, 0, false));        // Fire Blast: instant
    EXPECT_FALSE(IsFireBuilder(1949, 5, 0x4, 0, true));         // Hellfire: a channel
    EXPECT_FALSE(IsFireBuilder(5740, 5, 0x4, 2000, true));      // any channel, even one with a cast time
    EXPECT_FALSE(IsFireBuilder(116, 3, 0x10, 2500, false));     // Frostbolt
    EXPECT_FALSE(IsFireBuilder(14914, 6, 0x2, 2000, false));    // Holy Fire is Holy
    EXPECT_FALSE(IsFireBuilder(51505, 11, 0x4, 2000, false));   // a shaman Fire spell (Lava Burst)
    EXPECT_FALSE(IsFireBuilder(226999, 0, 0x4, 2000, false));   // a family-0 Fire spell that is not Fuego
}

TEST(EnchantRighteousFlamesTest, HolyFireSpendsOnlyAtFiveStacks)
{
    using RighteousFlames::Spends;
    EXPECT_FALSE(Spends(RighteousFlames::SPELL_HOLY_FIRE, 0));
    EXPECT_FALSE(Spends(RighteousFlames::SPELL_HOLY_FIRE, 4));
    EXPECT_TRUE(Spends(RighteousFlames::SPELL_HOLY_FIRE, 5));
    EXPECT_FALSE(Spends(585, 5));                               // Smite
}

TEST(EnchantRighteousFlamesTest, EachFireCastAddsOneSecond)
{
    EXPECT_EQ(RighteousFlames::Extended(7000), 8000);
    EXPECT_EQ(RighteousFlames::Extended(RighteousFlames::Extended(7000)), 9000);   // no cap
    EXPECT_EQ(RighteousFlames::Extended(-1), 1000);
}

TEST(EnchantRighteousFlamesTest, TheBlazeHitsAtMostFiveMore)
{
    EXPECT_EQ(RighteousFlames::BlazeExtraCount(0), 0u);
    EXPECT_EQ(RighteousFlames::BlazeExtraCount(3), 3u);
    EXPECT_EQ(RighteousFlames::BlazeExtraCount(9), 5u);
}
}
