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
}
