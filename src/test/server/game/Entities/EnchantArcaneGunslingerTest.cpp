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

// Custom: classless enchants W5, Arcane Gunslinger - pins the pure rules (EnchantArcaneGunslinger.h). No Player or
// world is needed.

#include "EnchantArcaneGunslinger.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantArcaneGunslingerTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(ArcaneGunslinger::SPELL_ARCANE_GUNSLINGER_AURA,
              227210u + 20u * (ENCHANT_ARCANE_GUNSLINGER - ENCHANT_ARCANE_GUNSLINGER));
    EXPECT_EQ(ArcaneGunslinger::SPELL_ARCANE_BULLET, 227211u);
    EXPECT_EQ(ArcaneGunslinger::SPELL_GUNSLINGER, 227212u);
}

TEST(EnchantArcaneGunslingerTest, AutoShotItselfAndArcaneShotGrantStacks)
{
    using namespace ArcaneGunslinger;
    EXPECT_TRUE(GrantsGunslinger(SPELL_AUTO_SHOT, SPELL_AUTO_SHOT));
    EXPECT_TRUE(GrantsGunslinger(SPELL_ARCANE_SHOT, SPELL_ARCANE_SHOT));
    EXPECT_TRUE(GrantsGunslinger(SPELL_ARCANE_SHOT_FREE, SPELL_ARCANE_SHOT_FREE));
    EXPECT_TRUE(GrantsGunslinger(226999, SPELL_ARCANE_SHOT));       // a twin of Arcane Shot, through OriginalOf
}

TEST(EnchantArcaneGunslingerTest, OtherShotsGrantNothing)
{
    using namespace ArcaneGunslinger;
    EXPECT_FALSE(GrantsGunslinger(SPELL_WILD_QUIVER_AUTO_SHOT, SPELL_WILD_QUIVER_AUTO_SHOT));   // Auto Shot's bit
    EXPECT_FALSE(GrantsGunslinger(SPELL_ARCANE_BULLET, SPELL_ARCANE_BULLET));
    EXPECT_FALSE(GrantsGunslinger(SPELL_ARCANE_BARRAGE, SPELL_ARCANE_BARRAGE));
    EXPECT_FALSE(GrantsGunslinger(56641, 56641));                   // Steady Shot
    EXPECT_FALSE(GrantsGunslinger(226999, SPELL_AUTO_SHOT));        // Auto Shot counts by its own id only
}

TEST(EnchantArcaneGunslingerTest, StacksCapAtFive)
{
    using namespace ArcaneGunslinger;
    EXPECT_EQ(StacksAfterGain(0), 1);
    EXPECT_EQ(StacksAfterGain(4), 5);
    EXPECT_EQ(StacksAfterGain(5), 5);
    EXPECT_EQ(GUNSLINGER_MAX, 5);
}

TEST(EnchantArcaneGunslingerTest, BarrageGainsFourPercentPerStack)
{
    using namespace ArcaneGunslinger;
    EXPECT_EQ(BarrageBonusPct(0), 0u);
    EXPECT_EQ(BarrageBonusPct(1), 4u);
    EXPECT_EQ(BarrageBonusPct(5), 20u);
    EXPECT_EQ(BarrageBonusPct(9), 20u);
}
}
