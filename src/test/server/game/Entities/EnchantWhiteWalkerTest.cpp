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

// Custom: classless enchants W6, White Walker - pins the pure rules (EnchantWhiteWalker.h). No Player or world is
// needed.

#include "EnchantWhiteWalker.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;
using WhiteWalker::OnStrike;

constexpr uint32 SINISTER_STRIKE = 1752;
constexpr uint32 EVISCERATE = 2098;
constexpr uint32 BACKSTAB = 53;

TEST(EnchantWhiteWalkerTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(WhiteWalker::SPELL_WHITE_WALKER_AURA,
              227350u + 20u * (ENCHANT_WHITE_WALKER - ENCHANT_TEMPLAR_OF_FLAME));
    EXPECT_EQ(WhiteWalker::SPELL_SLICE_AND_ICE, WhiteWalker::SPELL_WHITE_WALKER_AURA + 1);
}

TEST(EnchantWhiteWalkerTest, CritsLaunchALanceOnlyWhileSliceAndIceIsUp)
{
    EXPECT_TRUE(OnStrike(SINISTER_STRIKE, true, false, 0, true, true, true).launchesLance);
    EXPECT_TRUE(OnStrike(EVISCERATE, true, false, 5, true, true, true).launchesLance);
    EXPECT_FALSE(OnStrike(SINISTER_STRIKE, false, false, 0, true, true, true).launchesLance);
    EXPECT_FALSE(OnStrike(SINISTER_STRIKE, true, false, 0, false, true, true).launchesLance);
    EXPECT_FALSE(OnStrike(SINISTER_STRIKE, true, true, 0, true, true, true).launchesLance);     // triggered
    EXPECT_FALSE(OnStrike(SINISTER_STRIKE, true, false, 0, true, false, true).launchesLance);    // clause 2 off
    EXPECT_FALSE(OnStrike(BACKSTAB, true, false, 0, true, true, true).launchesLance);
}

TEST(EnchantWhiteWalkerTest, EviscerateRollsTwentyPercentPerPoint)
{
    EXPECT_FLOAT_EQ(OnStrike(EVISCERATE, false, false, 1, true, true, true).fingersChancePct, 20.0f);
    EXPECT_FLOAT_EQ(OnStrike(EVISCERATE, false, false, 3, true, true, true).fingersChancePct, 60.0f);
    EXPECT_FLOAT_EQ(OnStrike(EVISCERATE, true, false, 5, true, true, true).fingersChancePct, 100.0f);
    EXPECT_FLOAT_EQ(OnStrike(EVISCERATE, false, false, 0, true, true, true).fingersChancePct, 0.0f);
    EXPECT_FLOAT_EQ(OnStrike(EVISCERATE, false, false, 5, true, true, false).fingersChancePct, 0.0f);  // clause 3
    EXPECT_FLOAT_EQ(OnStrike(EVISCERATE, false, false, 5, false, true, true).fingersChancePct, 0.0f);  // no buff
    EXPECT_FLOAT_EQ(OnStrike(SINISTER_STRIKE, true, false, 5, true, true, true).fingersChancePct, 0.0f);
}

TEST(EnchantWhiteWalkerTest, ExactlyOneTwoHander)
{
    EXPECT_TRUE(WhiteWalker::HoldsOneTwoHander(true, false));
    EXPECT_FALSE(WhiteWalker::HoldsOneTwoHander(true, true));      // Titan's Grip: two two-handers
    EXPECT_FALSE(WhiteWalker::HoldsOneTwoHander(false, false));
    EXPECT_FALSE(WhiteWalker::HoldsOneTwoHander(false, true));
}

TEST(EnchantWhiteWalkerTest, EnvenomRefreshesSliceAndIceInstead)
{
    EXPECT_EQ(WhiteWalker::SliceAndDiceIdFor(true), WhiteWalker::SPELL_SLICE_AND_ICE);
    EXPECT_EQ(WhiteWalker::SliceAndDiceIdFor(false), 5171u);
}
}
