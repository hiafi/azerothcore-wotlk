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

// Custom: classless enchants W11, Curse of Arugal - pins the pure rules (EnchantCurseOfArugal.h). No Player or world is
// needed.

#include "EnchantCurseOfArugal.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantCurseOfArugalTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(CurseOfArugal::SPELL_CURSE_OF_ARUGAL_AURA,
              228200u + 20u * (ENCHANT_CURSE_OF_ARUGAL - ENCHANT_FORBIDDEN_TECHNIQUE));
}

TEST(EnchantCurseOfArugalTest, TheFormIsTheFirstTaughtSpell)
{
    EXPECT_EQ(CurseOfArugal::SPELL_WORGEN_FORM, CurseOfArugal::SPELL_CURSE_OF_ARUGAL_AURA + 1u);
}

TEST(EnchantCurseOfArugalTest, TheClausesKeepTheirNumbers)
{
    EXPECT_EQ(CurseOfArugal::CLAUSE_FORM, 1);
}
}
