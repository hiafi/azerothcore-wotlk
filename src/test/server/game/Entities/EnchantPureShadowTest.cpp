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

// Custom: classless enchants P1, Pure Shadow and its three amplifiers - pins the pure rules (EnchantPureShadow.h). No
// Player or world is needed.

#include "EnchantPureShadow.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantPureShadowTest, TheAurasStartTheirIdBlocks)
{
    EXPECT_EQ(PureShadow::SPELL_PURE_SHADOW_AURA, 226220u);
    EXPECT_EQ(PureShadow::SPELL_DEEPENING_SHADOW_AURA,
        226220u + 20u * (ENCHANT_DEEPENING_SHADOW - ENCHANT_PURE_SHADOW));
    EXPECT_EQ(PureShadow::SPELL_PIERCING_SHADOW_AURA, 226220u + 20u * (ENCHANT_PIERCING_SHADOW - ENCHANT_PURE_SHADOW));
    EXPECT_EQ(PureShadow::SPELL_QUICKENED_FURY_AURA, 226220u + 20u * (ENCHANT_QUICKENED_FURY - ENCHANT_PURE_SHADOW));
}

TEST(EnchantPureShadowTest, OnlyTenStacksAreSpent)
{
    EXPECT_FALSE(PureShadow::CanSpend(0));
    EXPECT_FALSE(PureShadow::CanSpend(9));
    EXPECT_TRUE(PureShadow::CanSpend(10));
}

// The targets hit take one full hit together, missed targets in the area or not.
TEST(EnchantPureShadowTest, ShadowCrashDealsOneHitInTotal)
{
    // Each target's damage as the engine hands it over: scaled by 10 / targets above 10 targets.
    auto const total = [](std::size_t all, std::size_t hit)
    {
        int32 const damage = all > 10 ? int32(12000 * 10 / all) : 12000;
        return int32(hit) * PureShadow::SplitDamage(damage, all, hit);
    };

    for (std::size_t targets : { 1, 2, 3, 5, 10, 12, 20 })
        EXPECT_EQ(total(targets, targets), 12000) << targets;

    EXPECT_EQ(total(2, 1), 12000);
    EXPECT_EQ(total(10, 4), 12000);
    EXPECT_EQ(total(20, 5), 12000);
    EXPECT_EQ(PureShadow::SplitDamage(12000, 1, 0), 12000);
}
}
