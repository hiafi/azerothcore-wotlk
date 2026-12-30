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

// Custom: classless enchants W11, a form an enchant teaches - pins the pure rules (EnchantFormGate.h). No Player or
// world is needed.

#include "EnchantCurseOfArugal.h"
#include "EnchantFormGate.h"
#include "EnchantSerpentForm.h"
#include "HeroMechanics.h"
#include "gtest/gtest.h"
#include <algorithm>

namespace
{
using namespace MysticEnchants;

TEST(EnchantFormGateTest, OpensOnlyWithAllThree)
{
    EXPECT_TRUE(FormGate::IsOpen(true, true, true));
    EXPECT_FALSE(FormGate::IsOpen(false, true, true));  // unslotted in the form
    EXPECT_FALSE(FormGate::IsOpen(true, false, true));  // no form, or plain Cat Form: its aura is not this form's
    EXPECT_FALSE(FormGate::IsOpen(true, true, false));  // the clause was lost in the form
}

TEST(EnchantFormGateTest, TheFormEndsOnlyWhenItsClauseIsLostWithTheEnchantOn)
{
    EXPECT_TRUE(FormGate::LosesForm(true, true, false));
    EXPECT_FALSE(FormGate::LosesForm(true, true, true));
    EXPECT_FALSE(FormGate::LosesForm(true, false, false));  // not in the form
    EXPECT_FALSE(FormGate::LosesForm(false, true, false));  // a saved form before the enchant's aura is on (the login)
}

TEST(EnchantFormGateTest, AListenerNeedsItsAuraItsClauseAndItsForm)
{
    auto const always = [](Player const*) { return true; };
    EXPECT_TRUE(FormGate::IsValid({ 1, always, 2 }));
    EXPECT_TRUE(FormGate::IsValid({ 1, always, 2, 3 }));
    EXPECT_FALSE(FormGate::IsValid({ 0, always, 2, 3 }));
    EXPECT_FALSE(FormGate::IsValid({ 1, nullptr, 2, 3 }));
    EXPECT_FALSE(FormGate::IsValid({ 1, always, 0, 3 }));
}

// A Hero that knows only an enchant's form counts as a druid in the form: points kept on a target change, energy haste.
TEST(EnchantFormGateTest, TheFormsAreInTheDruidKit)
{
    auto const kit = Hero::GetKitKeySpells(Hero::Kit::DruidForm);
    for (uint32 form : { uint32(SerpentForm::SPELL_SERPENT_FORM), uint32(CurseOfArugal::SPELL_WORGEN_FORM) })
        EXPECT_NE(std::find(kit.begin(), kit.end(), form), kit.end()) << form;
}
}
