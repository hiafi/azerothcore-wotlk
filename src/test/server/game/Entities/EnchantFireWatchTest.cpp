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

// Custom: classless enchants W5, Fire Watch - pins the pure rules (EnchantFireWatch.h). No Player or world is needed.

#include "EnchantFireWatch.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantFireWatchTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(FireWatch::SPELL_FIRE_WATCH_AURA,
              227210u + 20u * (ENCHANT_FIRE_WATCH - ENCHANT_ARCANE_GUNSLINGER));
    EXPECT_EQ(FireWatch::SPELL_EXPLOSIVE_CHARGE, FireWatch::SPELL_FIRE_WATCH_AURA + 1);
    EXPECT_EQ(FireWatch::SPELL_EXPLOSIVE_CHARGE_BLAST, FireWatch::SPELL_FIRE_WATCH_AURA + 2);
    EXPECT_EQ(FireWatch::SPELL_FIRE_WATCH_BUFF, FireWatch::SPELL_FIRE_WATCH_AURA + 3);
}

TEST(EnchantFireWatchTest, OnlyLavaLashLeavesACharge)
{
    EXPECT_TRUE(FireWatch::LeavesCharge(60103));    // Lava Lash; Ice Lash 226361 arrives here as 60103 (OriginalOf)
    EXPECT_FALSE(FireWatch::LeavesCharge(226361));  // its own id never reaches the rule
    EXPECT_FALSE(FireWatch::LeavesCharge(17364));   // Stormstrike
    EXPECT_FALSE(FireWatch::LeavesCharge(0));
}

TEST(EnchantFireWatchTest, TheChargeExplodesWhenItEndsOrItsTargetDies)
{
    EXPECT_TRUE(FireWatch::Explodes(AURA_REMOVE_BY_EXPIRE));
    EXPECT_TRUE(FireWatch::Explodes(AURA_REMOVE_BY_DEATH));
    EXPECT_TRUE(FireWatch::Explodes(AURA_REMOVE_BY_ENEMY_SPELL));
    EXPECT_FALSE(FireWatch::Explodes(AURA_REMOVE_BY_DEFAULT));    // a new Lash (it exploded the old one itself), evade
    EXPECT_FALSE(FireWatch::Explodes(AURA_REMOVE_BY_CANCEL));
}

TEST(EnchantFireWatchTest, AStackAtMostOnceASecond)
{
    int32 const max = 15000;
    EXPECT_TRUE(FireWatch::GrantsStack(false, 0, 0));           // no buff yet
    EXPECT_FALSE(FireWatch::GrantsStack(true, max, max));       // the same blast's next target
    EXPECT_FALSE(FireWatch::GrantsStack(true, max - 999, max));
    EXPECT_TRUE(FireWatch::GrantsStack(true, max - 1000, max)); // the next ground fire tick (2 sec)
    EXPECT_TRUE(FireWatch::GrantsStack(true, 1, max));
}

TEST(EnchantFireWatchTest, FivePercentMoreTrapDamagePerStack)
{
    EXPECT_EQ(FireWatch::STACK_MAX, 5);
    EXPECT_EQ(FireWatch::Boosted(1000, 0), 1000u);
    EXPECT_EQ(FireWatch::Boosted(1000, 1), 1050u);
    EXPECT_EQ(FireWatch::Boosted(1000, 3), 1150u);
    EXPECT_EQ(FireWatch::Boosted(1000, 5), 1250u);
    EXPECT_EQ(FireWatch::Boosted(1000, 9), 1250u);              // capped at five stacks
    EXPECT_EQ(FireWatch::Boosted(0, 5), 0u);
    EXPECT_EQ(FireWatch::Boosted(2000000000u, 5), 2500000000u);   // no 32-bit overflow on the way
}
}
