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

// Custom: classless enchants W1, Stoked Fire - pins the pure rules (EnchantAmpSmite.h). No Player or world is needed.

#include "EnchantAmpSmite.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAmpSmiteTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(AmpSmite::SPELL_AMP_SMITE_AURA,
              226900u + 10u * (ENCHANT_AMP_SMITE - ENCHANT_AMP_SHADOW_BOLT));
}

// Every Smite cast cuts, crit or not; the script passes OriginalOf, so a spell that counts as Smite cuts too.
TEST(EnchantAmpSmiteTest, EverySmiteCuts)
{
    EXPECT_TRUE(AmpSmite::CutsHolyFire(585));
    EXPECT_FALSE(AmpSmite::CutsHolyFire(14914));   // Holy Fire itself
    EXPECT_FALSE(AmpSmite::CutsHolyFire(47666));   // Penance
}
}
