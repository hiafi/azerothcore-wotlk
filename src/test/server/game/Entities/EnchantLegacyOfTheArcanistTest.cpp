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

// Custom: classless enchants W3, Legacy of the Arcanist - pins the pure rules (EnchantLegacyOfTheArcanist.h). No Player
// or world is needed.

#include "EnchantLegacyOfTheArcanist.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

constexpr uint32 FIRE = 0x04;
constexpr uint32 NATURE = 0x08;
constexpr uint32 FROST = 0x10;
constexpr uint32 SHADOW = 0x20;
constexpr uint32 ARCANE = 0x40;

TEST(EnchantLegacyOfTheArcanistTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(LegacyOfTheArcanist::SPELL_LEGACY_OF_THE_ARCANIST_AURA,
              226740u + 20u * (ENCHANT_LEGACY_OF_THE_ARCANIST - ENCHANT_ARCANE_THUNDER_SEER));
}

TEST(EnchantLegacyOfTheArcanistTest, EachSchoolHasItsOwnMeteor)
{
    EXPECT_EQ(LegacyOfTheArcanist::METEORS[0], LegacyOfTheArcanist::SPELL_ARCANE_METEOR);
    EXPECT_EQ(LegacyOfTheArcanist::SCHOOL_MASKS[0], ARCANE);
    EXPECT_EQ(LegacyOfTheArcanist::METEORS[1], LegacyOfTheArcanist::SPELL_FIRE_METEOR);
    EXPECT_EQ(LegacyOfTheArcanist::SCHOOL_MASKS[1], FIRE);
    EXPECT_EQ(LegacyOfTheArcanist::METEORS[2], LegacyOfTheArcanist::SPELL_FROST_METEOR);
    EXPECT_EQ(LegacyOfTheArcanist::SCHOOL_MASKS[2], FROST);
    EXPECT_EQ(LegacyOfTheArcanist::METEORS[3], LegacyOfTheArcanist::SPELL_NATURE_METEOR);
    EXPECT_EQ(LegacyOfTheArcanist::SCHOOL_MASKS[3], NATURE);
}

TEST(EnchantLegacyOfTheArcanistTest, EverySchoolOfATwoSchoolSpellCounts)
{
    uint32 const frostfire = FIRE | FROST;
    EXPECT_FALSE(LegacyOfTheArcanist::HasSchool(frostfire, 0));
    EXPECT_TRUE(LegacyOfTheArcanist::HasSchool(frostfire, 1));
    EXPECT_TRUE(LegacyOfTheArcanist::HasSchool(frostfire, 2));
    EXPECT_FALSE(LegacyOfTheArcanist::HasSchool(frostfire, 3));
    // Plague (Shadow and Nature): Nature only. Shadow alone: nothing.
    EXPECT_TRUE(LegacyOfTheArcanist::HasSchool(SHADOW | NATURE, 3));
    for (std::size_t i = 0; i < LegacyOfTheArcanist::SCHOOL_COUNT; ++i)
        EXPECT_FALSE(LegacyOfTheArcanist::HasSchool(SHADOW, i));
    EXPECT_FALSE(LegacyOfTheArcanist::HasSchool(ARCANE, LegacyOfTheArcanist::SCHOOL_COUNT));
}

TEST(EnchantLegacyOfTheArcanistTest, ASchoolCallsOncePerEightSeconds)
{
    EXPECT_TRUE(LegacyOfTheArcanist::CanCall(false, 0, 0));
    EXPECT_FALSE(LegacyOfTheArcanist::CanCall(true, 10000, 10000));
    EXPECT_FALSE(LegacyOfTheArcanist::CanCall(true, 10000, 17999));
    EXPECT_TRUE(LegacyOfTheArcanist::CanCall(true, 10000, 18000));
    EXPECT_TRUE(LegacyOfTheArcanist::CanCall(true, 0xFFFFF000u, 0x00001000u));    // across a wrap: 8192 ms later
    EXPECT_EQ(LegacyOfTheArcanist::LIMIT_MS, 8000u);
}

TEST(EnchantLegacyOfTheArcanistTest, MeteorsHitTheTargetAndFourMore)
{
    EXPECT_EQ(LegacyOfTheArcanist::SplashLimit(), 4u);
    EXPECT_TRUE(LegacyOfTheArcanist::IsOwnSpell(LegacyOfTheArcanist::SPELL_FIRE_METEOR));
    EXPECT_TRUE(LegacyOfTheArcanist::IsOwnSpell(LegacyOfTheArcanist::SPELL_LEGACY_OF_THE_ARCANIST_AURA));
    EXPECT_FALSE(LegacyOfTheArcanist::IsOwnSpell(133));                 // Fireball
    EXPECT_FALSE(LegacyOfTheArcanist::IsOwnSpell(226885));
}
}
