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

// Custom: classless enchants W7, the bear gate - pins which form it is and what a listener needs (EnchantBearGate.h).
// No Player or world is needed.

#include "EnchantBearGate.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::BearGate;

bool Active(Player const* /*player*/) { return true; }
void OnClose(Player* /*player*/) { }

TEST(EnchantBearGateTest, OnlyFormEightIsTheTankBear)
{
    EXPECT_TRUE(IsTankBear(FORM_DIREBEAR));     // Bear Form 5487 and Dire Bear Form 9634
    EXPECT_FALSE(IsTankBear(FORM_BEAR));        // Bestial Fury
    EXPECT_FALSE(IsTankBear(FORM_CAT));
    EXPECT_FALSE(IsTankBear(FORM_NONE));
}

TEST(EnchantBearGateTest, AListenerNeedsItsClauseCheckAndSomethingToDo)
{
    EXPECT_TRUE(IsValid({ 227740, &Active, 227741, nullptr }));
    EXPECT_TRUE(IsValid({ 227760, &Active, 0, &OnClose }));
    EXPECT_FALSE(IsValid({ 0, &Active, 227741, nullptr }));
    EXPECT_FALSE(IsValid({ 227740, nullptr, 227741, nullptr }));
    EXPECT_FALSE(IsValid({ 227740, &Active, 0, nullptr }));
}
}
