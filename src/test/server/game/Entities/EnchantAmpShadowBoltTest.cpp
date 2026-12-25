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

// Custom: classless enchants W1, Relentless Shadow - pins the pure rules (EnchantAmpShadowBolt.h). No Player or world
// is needed.

#include "EnchantAmpShadowBolt.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAmpShadowBoltTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(AmpShadowBolt::SPELL_AMP_SHADOW_BOLT_AURA,
              226900u + 10u * (ENCHANT_AMP_SHADOW_BOLT - ENCHANT_AMP_SHADOW_BOLT));
}

TEST(EnchantAmpShadowBoltTest, TheFirstBoltGetsNothingAndStartsTheRow)
{
    EXPECT_EQ(AmpShadowBolt::BonusPct(0, false), 0);
    EXPECT_EQ(AmpShadowBolt::BonusPct(0, true), 0);
    EXPECT_EQ(AmpShadowBolt::NextStacks(0, false), 1);
    EXPECT_EQ(AmpShadowBolt::NextStacks(0, true), 1);
}

TEST(EnchantAmpShadowBoltTest, BoltsInARowClimbFivePercentToTwentyFive)
{
    uint8 stacks = 0;
    int32 const expected[] = { 0, 5, 10, 15, 20, 25, 25, 25 };
    for (int32 pct : expected)
    {
        EXPECT_EQ(AmpShadowBolt::BonusPct(stacks, true), pct);
        stacks = AmpShadowBolt::NextStacks(stacks, true);
    }
    EXPECT_EQ(stacks, AmpShadowBolt::MAX_STACKS);
}

TEST(EnchantAmpShadowBoltTest, AnotherTargetGetsNothingAndStartsOver)
{
    EXPECT_EQ(AmpShadowBolt::BonusPct(5, false), 0);
    EXPECT_EQ(AmpShadowBolt::NextStacks(5, false), 1);
    EXPECT_EQ(AmpShadowBolt::BonusPct(AmpShadowBolt::NextStacks(5, false), true), 5);
}
}
