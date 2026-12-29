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

// Custom: classless enchants W7, Corrupted Bear Form - pins the pure rules (EnchantCorruptedBearForm.h). No Player
// or world is needed.

#include "EnchantCorruptedBearForm.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantCorruptedBearFormTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(CorruptedBearForm::SPELL_CORRUPTED_BEAR_FORM_AURA,
              227700u + 20u * (ENCHANT_CORRUPTED_BEAR_FORM - ENCHANT_STORMHAMMER));
}
}
