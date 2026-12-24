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

// Custom: classless enchants P1, Frozen Chaos - pins the pure rules (EnchantFrozenChaos.h). No Player or world is
// needed.

#include "EnchantFrozenChaos.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantFrozenChaosTest, TheAurasStartTheirIdBlocks)
{
    EXPECT_EQ(FrozenChaos::SPELL_FROZEN_CHAOS_AURA, 226220u + 20u * (ENCHANT_FROZEN_CHAOS - ENCHANT_PURE_SHADOW));
}

TEST(EnchantFrozenChaosTest, OnlyTheFourFrostSpellsGrantACharge)
{
    for (uint32 spell : { 116, 30455, 120, 8056 })
        EXPECT_TRUE(FrozenChaos::GrantsCharge(spell)) << spell;

    // Item and creature copies, Frostfire Bolt, Chaos Bolt
    for (uint32 spell : { 0, 10179, 25304, 10161, 8058, 44614, 50796 })
        EXPECT_FALSE(FrozenChaos::GrantsCharge(spell)) << spell;
}

using Held = FrozenChaos::HeldCooldown;
using std::chrono::milliseconds;
using std::chrono::seconds;

TEST(EnchantFrozenChaosTest, TheHeldCooldownKeepsItsEndTime)
{
    Held::TimePoint const start{ seconds(1000) };
    Held held;
    held.Hold(start + seconds(12));
    EXPECT_TRUE(held.IsHeld());

    // Five seconds later seven are left; released once only.
    EXPECT_EQ(held.Release(start + seconds(5)), start + seconds(12));
    EXPECT_FALSE(held.IsHeld());
    EXPECT_EQ(held.Release(start + seconds(5)), std::nullopt);
}

TEST(EnchantFrozenChaosTest, AHeldCooldownThatRanOutIsNotPutBack)
{
    Held::TimePoint const start{ seconds(1000) };
    Held held;
    held.Hold(start + seconds(12));
    EXPECT_EQ(held.Release(start + seconds(12)), std::nullopt);
    EXPECT_FALSE(held.IsHeld());
}

TEST(EnchantFrozenChaosTest, OnlyTheFirstChargeHolds)
{
    Held::TimePoint const start{ seconds(1000) };
    Held held;
    held.Hold(start + seconds(12));
    held.Hold(start + seconds(30));
    EXPECT_EQ(held.Release(start), start + seconds(12));
}

TEST(EnchantFrozenChaosTest, EmberstormCutsTheHeldCooldown)
{
    Held::TimePoint const start{ seconds(1000) };
    Held held;
    held.Reduce(milliseconds(1500));
    EXPECT_FALSE(held.IsHeld());

    held.Hold(start + seconds(12));
    held.Reduce(milliseconds(1500));
    held.Reduce(milliseconds(4000));
    EXPECT_EQ(held.Release(start), start + milliseconds(6500));

    held.Hold(start + seconds(3));
    held.Reduce(milliseconds(4000));
    EXPECT_EQ(held.Release(start), std::nullopt);
}
}
