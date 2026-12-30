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

// Custom: classless enchants W11, Serpent Form - pins the pure rules (EnchantSerpentForm.h). No Player or world is
// needed.

#include "EnchantSerpentForm.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantSerpentFormTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(SerpentForm::SPELL_SERPENT_FORM_AURA,
              228200u + 20u * (ENCHANT_SERPENT_FORM - ENCHANT_FORBIDDEN_TECHNIQUE));
}

TEST(EnchantSerpentFormTest, TheFormIsTheFirstTaughtSpell)
{
    EXPECT_EQ(SerpentForm::SPELL_SERPENT_FORM, SerpentForm::SPELL_SERPENT_FORM_AURA + 1u);
}

TEST(EnchantSerpentFormTest, TheClausesKeepTheirNumbers)
{
    EXPECT_EQ(SerpentForm::CLAUSE_FORM, 1);
}
}
