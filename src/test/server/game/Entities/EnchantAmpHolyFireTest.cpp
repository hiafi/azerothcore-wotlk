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
// Custom: classless enchants W2, Sacred Embers - pins the pure rules (EnchantAmpHolyFire.h). No Player or world is
// needed.

#include "EnchantAmpHolyFire.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAmpHolyFireTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(AmpHolyFire::SPELL_AMP_HOLY_FIRE_AURA,
              226980u + 10u * (ENCHANT_AMP_HOLY_FIRE - ENCHANT_AMP_ICE_LANCE));
}

TEST(EnchantAmpHolyFireTest, OnlyHolyFireTicksReset)
{
    EXPECT_TRUE(AmpHolyFire::Resets(14914));
    EXPECT_FALSE(AmpHolyFire::Resets(585));     // Smite
    EXPECT_FALSE(AmpHolyFire::Resets(589));     // Shadow Word: Pain
    EXPECT_FALSE(AmpHolyFire::Resets(0));
}
}
