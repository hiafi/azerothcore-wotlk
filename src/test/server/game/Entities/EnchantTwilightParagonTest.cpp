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

// Custom: classless enchants W2, Twilight Paragon - pins the pure rules (EnchantTwilightParagon.h). No Player or world
// is needed.

#include "EnchantTwilightParagon.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantTwilightParagonTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(TwilightParagon::SPELL_TWILIGHT_PARAGON_AURA,
              226600u + 20u * (ENCHANT_TWILIGHT_PARAGON - ENCHANT_ASTRAL_BOMBER));
}

TEST(EnchantTwilightParagonTest, TheIdsStayInTheBlock)
{
    uint32 const first = TwilightParagon::SPELL_TWILIGHT_PARAGON_AURA;
    for (uint32 id : { uint32(TwilightParagon::SPELL_PARAGON_ENGINE_AURA), uint32(TwilightParagon::SPELL_PARAGON_OF_LIGHT),
                       uint32(TwilightParagon::SPELL_PARAGON_OF_DARKNESS),
                       uint32(TwilightParagon::SPELL_TWILIGHT_EXORCISM), uint32(TwilightParagon::SPELL_TWILIGHT_FLAY),
                       uint32(TwilightParagon::SPELL_TWILIGHT_SEAR) })
    {
        EXPECT_GT(id, first);
        EXPECT_LT(id, first + 20u);
    }
}

TEST(EnchantTwilightParagonTest, SmiteHolyFireAndThePenanceBoltBuild)
{
    EXPECT_TRUE(TwilightParagon::BuildsLight(585));
    EXPECT_TRUE(TwilightParagon::BuildsLight(14914));
    EXPECT_TRUE(TwilightParagon::BuildsLight(47666));
    EXPECT_FALSE(TwilightParagon::BuildsLight(47540));     // the Penance cast is a dummy
    EXPECT_FALSE(TwilightParagon::BuildsLight(47750));     // the Penance heal bolt
    EXPECT_FALSE(TwilightParagon::BuildsLight(879));
    EXPECT_FALSE(TwilightParagon::BuildsLight(TwilightParagon::SPELL_TWILIGHT_EXORCISM));
}

TEST(EnchantTwilightParagonTest, OnlyExorcismSpends)
{
    EXPECT_TRUE(TwilightParagon::SpendsLight(879));
    EXPECT_FALSE(TwilightParagon::SpendsLight(201236));    // Radiant Exorcism's cleave
    EXPECT_FALSE(TwilightParagon::SpendsLight(585));
    EXPECT_FALSE(TwilightParagon::SpendsLight(TwilightParagon::SPELL_TWILIGHT_EXORCISM));
}

TEST(EnchantTwilightParagonTest, OnlyThePenanceBoltCountsWhenTriggered)
{
    EXPECT_TRUE(TwilightParagon::Counts(47666, true));
    EXPECT_TRUE(TwilightParagon::Counts(47666, false));
    EXPECT_TRUE(TwilightParagon::Counts(585, false));
    EXPECT_FALSE(TwilightParagon::Counts(585, true));
    EXPECT_FALSE(TwilightParagon::Counts(14914, true));
    EXPECT_TRUE(TwilightParagon::Counts(879, false));
    EXPECT_FALSE(TwilightParagon::Counts(879, true));
    EXPECT_FALSE(TwilightParagon::Counts(58381, false));
}

TEST(EnchantTwilightParagonTest, TheSpentStacksAreBetweenOneAndTen)
{
    EXPECT_EQ(TwilightParagon::SpentStacks(0), 1);
    EXPECT_EQ(TwilightParagon::SpentStacks(-5), 1);
    EXPECT_EQ(TwilightParagon::SpentStacks(1), 1);
    EXPECT_EQ(TwilightParagon::SpentStacks(7), 7);
    EXPECT_EQ(TwilightParagon::SpentStacks(10), 10);
    EXPECT_EQ(TwilightParagon::SpentStacks(11), 10);
}

TEST(EnchantTwilightParagonTest, DarknessLastsOneSecondPerStackAndNeverShortens)
{
    EXPECT_EQ(TwilightParagon::DarknessDurationMs(1, 0), 1000u);
    EXPECT_EQ(TwilightParagon::DarknessDurationMs(10, 0), 10000u);
    EXPECT_EQ(TwilightParagon::DarknessDurationMs(12, 0), 10000u);
    EXPECT_EQ(TwilightParagon::DarknessDurationMs(3, 5000), 5000u);
    EXPECT_EQ(TwilightParagon::DarknessDurationMs(6, 2500), 6000u);
}

TEST(EnchantTwilightParagonTest, TheTicksPickTheirExtraHit)
{
    EXPECT_EQ(TwilightParagon::DarknessHitOf(58381), uint32(TwilightParagon::SPELL_TWILIGHT_FLAY));
    EXPECT_EQ(TwilightParagon::DarknessHitOf(49821), uint32(TwilightParagon::SPELL_TWILIGHT_SEAR));
    EXPECT_EQ(TwilightParagon::DarknessHitOf(15407), 0u);  // the channels themselves deal nothing
    EXPECT_EQ(TwilightParagon::DarknessHitOf(48045), 0u);
    EXPECT_EQ(TwilightParagon::DarknessHitOf(TwilightParagon::SPELL_TWILIGHT_FLAY), 0u);
}

TEST(EnchantTwilightParagonTest, MindSearGivesItsExtraHitToTheEnemyNearestTheChannelTarget)
{
    EXPECT_TRUE(TwilightParagon::DarknessHitsNearestOnly(49821));
    EXPECT_FALSE(TwilightParagon::DarknessHitsNearestOnly(58381));  // Mind Flay's tick hits only its target
}
}
