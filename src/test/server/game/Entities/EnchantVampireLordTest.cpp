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

// Custom: classless enchants W8, Vampire Lord - pins the pure rules (EnchantVampireLord.h). No Player or world is
// needed.

#include "EnchantVampireLord.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantVampireLordTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(VampireLord::SPELL_VAMPIRE_LORD_AURA,
              227780u + 20u * (ENCHANT_VAMPIRE_LORD - ENCHANT_CAUTERIZING_FLAMES));
}

TEST(EnchantVampireLordTest, TheClausesCountFromOne)
{
    EXPECT_EQ(VampireLord::CLAUSE_LEECH, 1);
    EXPECT_EQ(VampireLord::CLAUSE_BEACON, 2);
}

constexpr uint32 SHADOW = 32;
constexpr uint32 SHADOW_FIRE = 36;
using VampireLord::LeechRate;
using VampireLord::RateOf;

TEST(EnchantVampireLordTest, DirectSingleTargetShadowHitsHealAtTheFullRate)
{
    // Shadow Bolt, Mind Blast, Death Coil's hit, Shadow Lance
    EXPECT_EQ(RateOf({ .schoolMask = SHADOW, .magicClass = true }), LeechRate::Direct);
    // Shadowburn, Chaos Bolt: any Shadow bit counts
    EXPECT_EQ(RateOf({ .schoolMask = SHADOW_FIRE, .magicClass = true }), LeechRate::Direct);
}

TEST(EnchantVampireLordTest, PeriodicDamageAndChannelsHealAtTheLowRate)
{
    // Corruption, Drain Life
    EXPECT_EQ(RateOf({ .schoolMask = SHADOW, .magicClass = true, .periodic = true }), LeechRate::Periodic);
    // Mind Flay 58381 and Shadow Missile 226322: a direct hit off a channel
    EXPECT_EQ(RateOf({ .schoolMask = SHADOW, .magicClass = true, .parentChanneled = true }), LeechRate::Periodic);
}

TEST(EnchantVampireLordTest, OtherDamageDoesNotCount)
{
    // Fireball, and a spell with no school
    EXPECT_EQ(RateOf({ .schoolMask = 4, .magicClass = true }), LeechRate::None);
    EXPECT_EQ(RateOf({ .magicClass = true }), LeechRate::None);
    // Shadow Arrow (ranged class), Scourge Strike's Shadow part (melee class)
    EXPECT_EQ(RateOf({ .schoolMask = SHADOW }), LeechRate::None);
    // Shadowfury, and an area damage over time
    EXPECT_EQ(RateOf({ .schoolMask = SHADOW, .magicClass = true, .area = true }), LeechRate::None);
    EXPECT_EQ(RateOf({ .schoolMask = SHADOW, .magicClass = true, .area = true, .periodic = true }), LeechRate::None);
    // Death and Decay 52212: a single-target hit off an area
    EXPECT_EQ(RateOf({ .schoolMask = SHADOW, .magicClass = true, .parentArea = true }), LeechRate::None);
}
}
