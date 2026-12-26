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

// Custom: classless enchants W3, Arcane Thunder Seer - pins the pure rules (EnchantArcaneThunderSeer.h). No Player or
// world is needed.

#include "EnchantArcaneThunderSeer.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantArcaneThunderSeerTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(ArcaneThunderSeer::SPELL_ARCANE_THUNDER_SEER_AURA,
              226740u + 20u * (ENCHANT_ARCANE_THUNDER_SEER - ENCHANT_ARCANE_THUNDER_SEER));
    EXPECT_EQ(ArcaneThunderSeer::SPELL_ARCANE_THUNDER, 226741u);
    EXPECT_EQ(ArcaneThunderSeer::SPELL_THUNDER_SEER, 226742u);
}

TEST(EnchantArcaneThunderSeerTest, OnlyTheArcaneMissileBuildsThunder)
{
    using namespace ArcaneThunderSeer;
    EXPECT_TRUE(BuildsThunder(SPELL_ARCANE_MISSILE));      // Shadow Missile 226322 resolves to it (OriginalOf)
    EXPECT_FALSE(BuildsThunder(SPELL_ARCANE_MISSILES));    // the channel itself deals nothing
    EXPECT_FALSE(BuildsThunder(SPELL_LIGHTNING_BOLT));
    EXPECT_FALSE(BuildsThunder(226322u));                  // the raw twin id: only through OriginalOf
}

TEST(EnchantArcaneThunderSeerTest, LightningBoltAndChainLightningSpendOnlyTheBoltGrantsSeer)
{
    using namespace ArcaneThunderSeer;
    EXPECT_TRUE(SpendsThunder(SPELL_LIGHTNING_BOLT));
    EXPECT_TRUE(SpendsThunder(SPELL_CHAIN_LIGHTNING));
    EXPECT_FALSE(SpendsThunder(202591u));                  // the Lightning Bolt overload copy
    EXPECT_FALSE(SpendsThunder(202592u));                  // the Chain Lightning overload copy
    EXPECT_FALSE(SpendsThunder(51505u));                   // Lava Burst
    EXPECT_TRUE(GrantsSeer(SPELL_LIGHTNING_BOLT));
    EXPECT_FALSE(GrantsSeer(SPELL_CHAIN_LIGHTNING));
}

TEST(EnchantArcaneThunderSeerTest, OnlyArcaneMissilesIsCut)
{
    using namespace ArcaneThunderSeer;
    EXPECT_TRUE(IsSeerChannel(SPELL_ARCANE_MISSILES));     // Shadow Missiles 226321 resolves to it
    EXPECT_FALSE(IsSeerChannel(SPELL_ARCANE_MISSILE));
    EXPECT_FALSE(IsSeerChannel(10u));                      // Blizzard
    EXPECT_FALSE(IsSeerChannel(15407u));                   // Mind Flay
}

TEST(EnchantArcaneThunderSeerTest, ThunderAddsTenPercentPerStack)
{
    using namespace ArcaneThunderSeer;
    EXPECT_FLOAT_EQ(DamageMultiplier(0, 10), 1.0f);
    EXPECT_FLOAT_EQ(DamageMultiplier(1, 10), 1.1f);
    EXPECT_FLOAT_EQ(DamageMultiplier(5, 10), 1.5f);
    EXPECT_FLOAT_EQ(DamageMultiplier(5, 0), 1.0f);
}

TEST(EnchantArcaneThunderSeerTest, SeerCutsFifteenPercentPerStack)
{
    using namespace ArcaneThunderSeer;
    EXPECT_EQ(ChannelKeptPct(0, 15), 100);
    EXPECT_EQ(ChannelKeptPct(1, 15), 85);
    EXPECT_EQ(ChannelKeptPct(2, 15), 70);
    EXPECT_EQ(ChannelKeptPct(3, 15), 55);
    EXPECT_EQ(ChannelKeptPct(3, 0), 100);
    EXPECT_EQ(ChannelKeptPct(9, 15), MIN_CHANNEL_KEPT_PCT);  // never below a tenth
}

// Ruling 3C: with Missile Barrage (2500 ms, 500 ms interval) and 3 stacks the cuts multiply: 1375 ms, 275 ms, still
// 5 missiles. Alone: 5000 x 0.55 = 2750 ms at 550 ms.
TEST(EnchantArcaneThunderSeerTest, TheCutsMultiplyAndKeepFiveMissiles)
{
    using namespace ArcaneThunderSeer;
    int32 const kept = ChannelKeptPct(3, 15);
    EXPECT_EQ(CutMs(2500, kept), 1375);
    EXPECT_EQ(CutMs(500, kept), 275);
    EXPECT_EQ(CutMs(5000, kept), 2750);
    EXPECT_EQ(CutMs(1000, kept), 550);
    EXPECT_EQ(CutMs(1000, ChannelKeptPct(2, 15)), 700);
    EXPECT_EQ(CutMs(1000, FULL_CHANNEL_PCT), 1000);
    EXPECT_EQ(CutMs(-1, kept), -1);
    EXPECT_EQ(CutMs(0, kept), 0);
}

// The duration fits as many intervals after the cut as before, for any hasted interval and stack count.
TEST(EnchantArcaneThunderSeerTest, TheMissileCountNeverDrops)
{
    using namespace ArcaneThunderSeer;
    for (uint32 stacks = 0; stacks <= 3; ++stacks)
    {
        int32 const kept = ChannelKeptPct(stacks, 15);
        for (int32 interval = 200; interval <= 1000; interval += 7)
        {
            int32 const duration = interval * 5;
            int32 const cutInterval = CutMs(interval, kept);
            ASSERT_GT(cutInterval, 0);
            EXPECT_GE(CutMs(duration, kept) / cutInterval, 5) << stacks << " " << interval;
        }
    }
}
}
