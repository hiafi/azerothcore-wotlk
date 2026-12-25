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

// Custom: classless enchants P1, Harbinger of Pestilence - pins the pure rules (EnchantHarbinger.h). No Player or world
// is needed.

#include "EnchantHarbinger.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantHarbingerTest, TheAurasStartTheirIdBlocks)
{
    EXPECT_EQ(Harbinger::SPELL_HARBINGER_AURA, 226220u + 20u * (ENCHANT_HARBINGER - ENCHANT_PURE_SHADOW));
}

using namespace MysticEnchants::Harbinger;

TEST(EnchantHarbingerTest, OnlyPlagueDamageTakesTheBetterSchool)
{
    for (uint32 spell : { SPELL_PLAGUE, SPELL_PLAGUE_COPY, SPELL_BILE_BURST, SPELL_BILE_SWARM })
    {
        EXPECT_TRUE(IsPlagueDamage(spell));
        Probes const probes = ProbesOf(spell);
        EXPECT_NE(probes.nature, 0u);
        EXPECT_NE(probes.shadow, 0u);
        EXPECT_NE(probes.nature, probes.shadow);
        // A probe that is Plague damage itself would recurse in BetterDonePct.
        EXPECT_FALSE(IsPlagueDamage(probes.nature));
        EXPECT_FALSE(IsPlagueDamage(probes.shadow));
    }

    for (uint32 spell : { SPELL_INSECT_SWARM, SPELL_INSECT_SWARM_COPY, SPELL_HARBINGER_AURA, SPELL_HARBINGER_STACK })
    {
        EXPECT_FALSE(IsPlagueDamage(spell));
        EXPECT_EQ(ProbesOf(spell).nature, 0u);
        EXPECT_EQ(ProbesOf(spell).shadow, 0u);
    }

    EXPECT_FALSE(IsPlagueDamage(0));
}

TEST(EnchantHarbingerTest, ASwarmSpreadsAsItselfAndACopyNever)
{
    EXPECT_EQ(SwarmCopyOf(SPELL_INSECT_SWARM), uint32(SPELL_INSECT_SWARM_COPY));
    EXPECT_EQ(SwarmCopyOf(SPELL_PLAGUE), uint32(SPELL_PLAGUE_COPY));
    EXPECT_EQ(SwarmCopyOf(SPELL_INSECT_SWARM_COPY), 0u);
    EXPECT_EQ(SwarmCopyOf(SPELL_PLAGUE_COPY), 0u);
    EXPECT_EQ(SwarmCopyOf(SPELL_BILE_SWARM), 0u);
}

TEST(EnchantHarbingerTest, TheBurstGrowsWithTheStacksHeld)
{
    EXPECT_EQ(BurstDamage(100, 1), 100);
    EXPECT_EQ(BurstDamage(100, 5), 500);
    EXPECT_EQ(BurstDamage(100, 9), 500);
    EXPECT_EQ(BurstDamage(100, 0), 100);    // a burst cast without its value is one stack's
}

TEST(EnchantHarbingerTest, TheBurstHitsFiveEnemiesBesidesALivingTarget)
{
    EXPECT_EQ(BurstTargets(true), 6u);
    EXPECT_EQ(BurstTargets(false), 5u);
}

TEST(EnchantHarbingerTest, HauntAndSoulburnMultiply)
{
    EXPECT_FLOAT_EQ(HauntMultiplier(0, 0), 1.0f);
    EXPECT_FLOAT_EQ(HauntMultiplier(20, 0), 1.2f);
    EXPECT_FLOAT_EQ(HauntMultiplier(20, 20), 1.44f);
}
}
