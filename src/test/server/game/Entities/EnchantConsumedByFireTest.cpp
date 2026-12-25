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

// Custom: classless enchants W1, Consumed by Fire - pins the pure rules (EnchantConsumedByFire.h). No Player or world
// is needed.

#include "EnchantConsumedByFire.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantConsumedByFireTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(ConsumedByFire::SPELL_CONSUMED_BY_FIRE_AURA,
              226400u + 20u * (ENCHANT_CONSUMED_BY_FIRE - ENCHANT_MIDNIGHT_FLAMES));
}
}
