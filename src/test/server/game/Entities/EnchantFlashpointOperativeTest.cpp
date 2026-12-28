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

// Custom: classless enchants W5, Flashpoint Operative - pins the pure rules (EnchantFlashpointOperative.h). No Player
// or world is needed.

#include "EnchantFlashpointOperative.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantFlashpointOperativeTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(FlashpointOperative::SPELL_FLASHPOINT_OPERATIVE_AURA,
              227210u + 20u * (ENCHANT_FLASHPOINT_OPERATIVE - ENCHANT_ARCANE_GUNSLINGER));
}
}
