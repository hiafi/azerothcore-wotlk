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

// Custom: classless enchants W7, Carnage Incarnate - pins the pure rules (EnchantCarnageIncarnate.h). No Player or
// world is needed.

#include "EnchantBearGate.h"
#include "EnchantCarnageIncarnate.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantCarnageIncarnateTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(CarnageIncarnate::SPELL_CARNAGE_INCARNATE_AURA,
              227700u + 20u * (ENCHANT_CARNAGE_INCARNATE - ENCHANT_STORMHAMMER));
}

TEST(EnchantCarnageIncarnateTest, ASwipeDrawsOneBloodPerEnemyUpToTheCap)
{
    using CarnageIncarnate::BloodGain;
    using CarnageIncarnate::GainBlood;

    EXPECT_EQ(GainBlood(0, 0), (BloodGain{ 0, false }));
    EXPECT_EQ(GainBlood(0, 1), (BloodGain{ 1, false }));
    EXPECT_EQ(GainBlood(4, 5), (BloodGain{ 9, false }));
    EXPECT_EQ(GainBlood(10, 1), (BloodGain{ 11, false }));
}

TEST(EnchantCarnageIncarnateTest, TheTwelfthBloodSpendsThemAll)
{
    using CarnageIncarnate::BloodGain;
    using CarnageIncarnate::GainBlood;

    EXPECT_EQ(GainBlood(11, 1), (BloodGain{ 0, true }));
    EXPECT_EQ(GainBlood(10, 5), (BloodGain{ 0, true }));       // the rest is lost
    EXPECT_EQ(GainBlood(0, 12), (BloodGain{ 0, true }));
    EXPECT_EQ(GainBlood(3, 4000000000u), (BloodGain{ 0, true }));   // no overflow
}

TEST(EnchantCarnageIncarnateTest, TheClausesAreOneBased)
{
    EXPECT_EQ(CarnageIncarnate::CLAUSE_REND, 1);
    EXPECT_EQ(CarnageIncarnate::CLAUSE_SWIPE, 2);
    EXPECT_EQ(CarnageIncarnate::CLAUSE_STATE, 3);
}

TEST(EnchantCarnageIncarnateTest, BestialFuryIsNotTheTankBear)
{
    EXPECT_TRUE(BearGate::IsTankBear(FORM_DIREBEAR));
    EXPECT_FALSE(BearGate::IsTankBear(FORM_BEAR));
}
}
