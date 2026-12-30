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

// Custom: classless enchants W10, the Shadow - pins the pure rules (EnchantShadowClone.h). No Player or world is needed.

#include "EnchantShadowClone.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::ShadowClone;

TEST(EnchantShadowCloneTest, TheRowsAreTheSharedOnes)
{
    EXPECT_EQ(SPELL_SHADOW_TINT, 228340u);
    EXPECT_EQ(SPELL_SHADOW_THROW, 228341u);
    EXPECT_EQ(NPC_SHADOW, 300390u);
}

TEST(EnchantShadowCloneTest, ItGoesWithItsPlayerAndItsAura)
{
    EXPECT_TRUE(Stays(true, true, true));
    EXPECT_FALSE(Stays(false, false, false));   // logged out or on another map
    EXPECT_FALSE(Stays(true, false, true));     // dead
    EXPECT_FALSE(Stays(true, true, false));     // the Dance is over
}
}
