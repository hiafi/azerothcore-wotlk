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

// Custom: classless enchants W7, the shared block hook - pins what a listener needs (EnchantBlockHook.h). No Player or
// world is needed.

#include "EnchantBlockHook.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::BlockHook;

bool Active(Player const* /*blocker*/) { return true; }
void OnBlock(Blocked const& /*blocked*/) { }

TEST(EnchantBlockHookTest, AListenerNeedsItsAuraItsClauseCheckAndItsCallback)
{
    EXPECT_TRUE(IsValid({ 227720, &Active, &OnBlock }));
    EXPECT_FALSE(IsValid({ 0, &Active, &OnBlock }));
    EXPECT_FALSE(IsValid({ 227720, nullptr, &OnBlock }));
    EXPECT_FALSE(IsValid({ 227720, &Active, nullptr }));
}
}
