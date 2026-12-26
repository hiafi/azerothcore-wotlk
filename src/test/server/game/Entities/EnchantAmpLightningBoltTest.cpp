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

// Custom: classless enchants W3, Forked Bolt - pins the pure rules (EnchantAmpLightningBolt.h). No Player or world is
// needed.

#include "EnchantAmpLightningBolt.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAmpLightningBoltTest, TheSpellsStartTheirIdBlock)
{
    EXPECT_EQ(AmpLightningBolt::SPELL_AMP_LIGHTNING_BOLT_AURA,
              227010u + 10u * (ENCHANT_AMP_LIGHTNING_BOLT - ENCHANT_AMP_LIGHTNING_BOLT));
    EXPECT_EQ(AmpLightningBolt::SPELL_FORK, AmpLightningBolt::SPELL_AMP_LIGHTNING_BOLT_AURA + 1u);
}

TEST(EnchantAmpLightningBoltTest, OnlyLightningBoltForks)
{
    EXPECT_TRUE(AmpLightningBolt::Forks(403));
    EXPECT_FALSE(AmpLightningBolt::Forks(421));                         // Chain Lightning
    EXPECT_FALSE(AmpLightningBolt::Forks(202591));                      // the Lightning Overload copy
    EXPECT_FALSE(AmpLightningBolt::Forks(AmpLightningBolt::SPELL_FORK)); // the fork itself
}

TEST(EnchantAmpLightningBoltTest, TheForkIsThirtyPercentOfTheHit)
{
    EXPECT_EQ(AmpLightningBolt::COPY_PCT, 30);
    EXPECT_EQ(AmpLightningBolt::ForkDamage(1000), 300);
    EXPECT_EQ(AmpLightningBolt::ForkDamage(1001), 300);
    EXPECT_EQ(AmpLightningBolt::ForkDamage(2), 1);         // anything that hit forks for at least 1
    EXPECT_EQ(AmpLightningBolt::ForkDamage(0), 0);
    EXPECT_EQ(AmpLightningBolt::ForkDamage(-5), 0);
    EXPECT_EQ(AmpLightningBolt::ForkDamage(2000000000), 600000000);  // no overflow
}

TEST(EnchantAmpLightningBoltTest, TheForkDropsTheBoltTargetsTakenModifiers)
{
    EXPECT_EQ(AmpLightningBolt::ForkDamage(1300, 1.3f), 300);  // the bolt's target took 30% more
    EXPECT_EQ(AmpLightningBolt::ForkDamage(500, 0.5f), 300);   // the bolt's target took half
    EXPECT_EQ(AmpLightningBolt::ForkDamage(1000, 0.0f), 300);  // a factor of 0 counts as 1
}

TEST(EnchantAmpLightningBoltTest, TheForkReachesEightYards)
{
    EXPECT_FLOAT_EQ(AmpLightningBolt::FORK_RADIUS, 8.0f);
    EXPECT_EQ(AmpLightningBolt::CLAUSE, 1);
}
}
