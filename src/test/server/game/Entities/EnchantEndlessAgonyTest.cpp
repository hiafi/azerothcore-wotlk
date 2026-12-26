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

// Custom: classless enchants W2, Endless Agony - pins the pure rules (EnchantEndlessAgony.h). No Player or world is
// needed.

#include "EnchantEndlessAgony.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantEndlessAgonyTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(EndlessAgony::SPELL_ENDLESS_AGONY_AURA,
              226600u + 20u * (ENCHANT_ENDLESS_AGONY - ENCHANT_ASTRAL_BOMBER));
}

TEST(EnchantEndlessAgonyTest, TheStackFollowsTheAura)
{
    EXPECT_EQ(EndlessAgony::SPELL_ENDLESS_AGONY_STACK, EndlessAgony::SPELL_ENDLESS_AGONY_AURA + 1u);
}

TEST(EnchantEndlessAgonyTest, OnlyTheMindFlayTickBuilds)
{
    EXPECT_TRUE(EndlessAgony::BuildsStack(58381));
    EXPECT_FALSE(EndlessAgony::BuildsStack(15407));    // the channel
    EXPECT_FALSE(EndlessAgony::BuildsStack(49821));    // Mind Sear's tick
    EXPECT_FALSE(EndlessAgony::BuildsStack(200246));   // the tentacles' own Mind Flay
}

TEST(EnchantEndlessAgonyTest, BothBanesAndNothingElse)
{
    EXPECT_TRUE(EndlessAgony::IsBane(980));
    EXPECT_TRUE(EndlessAgony::IsBane(200825));
    EXPECT_FALSE(EndlessAgony::IsBane(69404));         // an NPC Curse of Agony sharing the class bit
    EXPECT_FALSE(EndlessAgony::IsBane(172));           // Corruption
    EXPECT_FALSE(EndlessAgony::IsBane(58381));
}

TEST(EnchantEndlessAgonyTest, FivePercentPerStackUpToFive)
{
    EXPECT_EQ(EndlessAgony::BaneTakenPct(0), 0u);
    EXPECT_EQ(EndlessAgony::BaneTakenPct(1), 5u);
    EXPECT_EQ(EndlessAgony::BaneTakenPct(3), 15u);
    EXPECT_EQ(EndlessAgony::BaneTakenPct(5), 25u);
    EXPECT_EQ(EndlessAgony::BaneTakenPct(9), 25u);
}
}
