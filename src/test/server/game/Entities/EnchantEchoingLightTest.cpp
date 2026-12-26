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

// Custom: classless enchants W3, Surging Echoes - pins the pure rules (EnchantEchoingLight.h). No Player or world is
// needed.

#include "EnchantEchoingLight.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantEchoingLightTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(EchoingLight::SPELL_ECHOING_LIGHT_AURA,
              226740u + 20u * (ENCHANT_ECHOING_LIGHT - ENCHANT_ARCANE_THUNDER_SEER));
}

TEST(EnchantEchoingLightTest, AnOverloadRollsTheTalentRanksChanceTimesProcChance)
{
    EXPECT_FLOAT_EQ(EchoingLight::SurgeChancePct(10, 0.0f), 10.0f);
    EXPECT_FLOAT_EQ(EchoingLight::SurgeChancePct(20, 0.0f), 20.0f);
    EXPECT_FLOAT_EQ(EchoingLight::SurgeChancePct(20, 50.0f), 30.0f);
    EXPECT_FLOAT_EQ(EchoingLight::SurgeChancePct(20, -10.0f), 20.0f);   // a negative Proc Chance counts as 0
    EXPECT_FLOAT_EQ(EchoingLight::SurgeChancePct(60, 100.0f), 100.0f);  // capped
    EXPECT_FLOAT_EQ(EchoingLight::SurgeChancePct(0, 50.0f), 0.0f);      // no talent rank
}

TEST(EnchantEchoingLightTest, OnlyAnOverloadCopysCritRollsSurge)
{
    EXPECT_TRUE(EchoingLight::RollsSurge(true, true));
    EXPECT_FALSE(EchoingLight::RollsSurge(true, false));    // a copy that did not crit
    EXPECT_FALSE(EchoingLight::RollsSurge(false, true));    // any other crit: the talent's own row covers it
}

TEST(EnchantEchoingLightTest, OnlyAnOwnSmiteWithSurgeGrantsEcho)
{
    EXPECT_TRUE(EchoingLight::GrantsEcho(true, false));
    EXPECT_FALSE(EchoingLight::GrantsEcho(false, false));
    EXPECT_FALSE(EchoingLight::GrantsEcho(true, true));
    EXPECT_EQ(EchoingLight::ECHO_PER_SURGE_SMITE, 2);
}
}
