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

// Custom: classless enchants W6, Lava Sweep - pins the pure rules (EnchantLavaSweep.h). No Player or world is needed.

#include "EnchantLavaSweep.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantLavaSweepTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(LavaSweep::SPELL_LAVA_SWEEP_AURA,
              227350u + 20u * (ENCHANT_LAVA_SWEEP - ENCHANT_TEMPLAR_OF_FLAME));
    EXPECT_EQ(LavaSweep::SPELL_LAVA_SWEEP, LavaSweep::SPELL_LAVA_SWEEP_AURA + 1);
}

// 200% to the target, 100% to the others [start]: an other enemy takes half the target's hit.
TEST(EnchantLavaSweepTest, TheMainTargetTakesTheWholeHitTheOthersTheirShare)
{
    EXPECT_EQ(LavaSweep::HitDamage(1000, true, 200, 100, false, 50, false, 25), 1000);
    EXPECT_EQ(LavaSweep::HitDamage(1000, false, 200, 100, false, 50, false, 25), 500);
    EXPECT_EQ(LavaSweep::HitDamage(1000, false, 200, 200, false, 50, false, 25), 1000);
    EXPECT_EQ(LavaSweep::HitDamage(1000, false, 200, -10, false, 50, false, 25), 0);
    EXPECT_EQ(LavaSweep::HitDamage(1000, false, 0, 100, false, 50, false, 25), 0);
}

TEST(EnchantLavaSweepTest, FlametongueAndAOneHanderEachRaiseTheHit)
{
    EXPECT_EQ(LavaSweep::HitDamage(1000, true, 200, 100, true, 50, false, 25), 1500);
    EXPECT_EQ(LavaSweep::HitDamage(1000, true, 200, 100, false, 50, true, 25), 1250);
    EXPECT_EQ(LavaSweep::HitDamage(1000, true, 200, 100, true, 50, true, 25), 1875);
    EXPECT_EQ(LavaSweep::HitDamage(1000, false, 200, 100, true, 50, true, 25), 937);
    EXPECT_EQ(LavaSweep::HitDamage(1000, true, 200, 100, true, -50, true, -25), 1000);
}

TEST(EnchantLavaSweepTest, NothingChangesAHitOfNoDamage)
{
    EXPECT_EQ(LavaSweep::HitDamage(0, false, 200, 100, true, 50, true, 25), 0);
    EXPECT_EQ(LavaSweep::HitDamage(-5, false, 200, 100, true, 50, true, 25), -5);
}

// Lava Lash and Lava Sweep share one cooldown; Ice Lash keeps its own.
TEST(EnchantLavaSweepTest, TheTwoLashesAreEachOthersSibling)
{
    EXPECT_EQ(LavaSweep::SiblingOf(LavaSweep::SPELL_LAVA_LASH), uint32(LavaSweep::SPELL_LAVA_SWEEP));
    EXPECT_EQ(LavaSweep::SiblingOf(LavaSweep::SPELL_LAVA_SWEEP), uint32(LavaSweep::SPELL_LAVA_LASH));
    EXPECT_EQ(LavaSweep::SiblingOf(226361u), 0u); // Ice Lash
    EXPECT_EQ(LavaSweep::SiblingOf(17364u), 0u);  // Stormstrike
    EXPECT_EQ(LavaSweep::SiblingOf(0u), 0u);
}

TEST(EnchantLavaSweepTest, TheMirroredCooldownNeverShortensALongerOne)
{
    EXPECT_TRUE(LavaSweep::MirrorsCooldown(0, 6000));
    EXPECT_TRUE(LavaSweep::MirrorsCooldown(5999, 6000));
    EXPECT_FALSE(LavaSweep::MirrorsCooldown(6000, 6000));
    EXPECT_FALSE(LavaSweep::MirrorsCooldown(9000, 6000));
    EXPECT_FALSE(LavaSweep::MirrorsCooldown(0, 0));
    EXPECT_FALSE(LavaSweep::MirrorsCooldown(0, -100));
}
}
