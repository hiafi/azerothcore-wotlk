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

// Custom: classless enchants W6, White Walker - pins the pure rules (EnchantWhiteWalker.h). No Player or world is
// needed.

#include "EnchantWhiteWalker.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantWhiteWalkerTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(WhiteWalker::SPELL_WHITE_WALKER_AURA,
              227350u + 20u * (ENCHANT_WHITE_WALKER - ENCHANT_TEMPLAR_OF_FLAME));
}
}
