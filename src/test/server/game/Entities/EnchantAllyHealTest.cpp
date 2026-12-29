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

// Custom: classless enchants W8, the shared heal-from-damage helper - pins the pure rules (EnchantAllyHeal.h). No
// Player or world is needed.

#include "EnchantAllyHeal.h"
#include "EnchantAtonement.h"
#include "gtest/gtest.h"
#include <limits>

namespace
{
using namespace MysticEnchants::AllyHeal;

struct Dummy
{
    int id;
    float pct;
};

std::vector<int> Kept(std::vector<Dummy> allies, std::size_t count)
{
    KeepMostInjured(allies, count, [](Dummy const& ally) { return ally.pct; });
    std::vector<int> ids;
    for (Dummy const& ally : allies)
        ids.push_back(ally.id);

    return ids;
}

TEST(EnchantAllyHealTest, OnlyTheAliveAndHurtNeedHealing)
{
    EXPECT_TRUE(NeedsHealing(1, 100));
    EXPECT_TRUE(NeedsHealing(99, 100));
    EXPECT_FALSE(NeedsHealing(100, 100));
    EXPECT_FALSE(NeedsHealing(0, 100));
}

TEST(EnchantAllyHealTest, TheLowestPercentComesFirst)
{
    std::vector<Dummy> const allies = { { 1, 90.0f }, { 2, 30.0f }, { 3, 60.0f }, { 4, 30.0f } };
    EXPECT_EQ(Kept(allies, 10), (std::vector<int>{ 2, 4, 3, 1 }));     // equals keep their order
    EXPECT_EQ(Kept(allies, 3), (std::vector<int>{ 2, 4, 3 }));
    EXPECT_EQ(Kept(allies, 1), (std::vector<int>{ 2 }));
    EXPECT_TRUE(Kept(allies, 0).empty());
    EXPECT_TRUE(Kept({}, 5).empty());
}

TEST(EnchantAllyHealTest, TheAllyBuffRaisesTheHealAndTheCapHoldsIt)
{
    EXPECT_EQ(AmountFor(200, 0, 10000, 0), 200u);
    EXPECT_EQ(AmountFor(200, 100, 10000, 0), 400u);     // Lesser Frozen Light, an amplifier: +100%
    EXPECT_EQ(AmountFor(200, -150, 10000, 0), 0u);
    EXPECT_EQ(AmountFor(6000, 0, 10000, 45), 4500u);    // Cryotherapy: 45% of maximum health
    EXPECT_EQ(AmountFor(4000, 100, 10000, 45), 4500u);  // the buff cannot pass the cap
    EXPECT_EQ(AmountFor(4400, 0, 10000, 45), 4400u);
}

TEST(EnchantAllyHealTest, ALargeAmountStaysAPositiveAuraAmount)
{
    uint32 const most = std::numeric_limits<uint32>::max();
    EXPECT_EQ(AmountFor(most, 100, 1, 0), 0x7FFFFFFFu);
    EXPECT_EQ(Unpaid(0x7FFFFFFF, 6, 0), 0x7FFFFFFFu);
    EXPECT_EQ(PerTick(most, most, HotMode::RollOver, 1), 0x7FFFFFFF);
}

TEST(EnchantAllyHealTest, ALargeGroupSharesWhatTheFullCountWouldGet)
{
    // The helper's split is Atonement's.
    EXPECT_EQ(MysticEnchants::Atonement::HealPerAlly(1000, 20, 5, 5), 200u);
    EXPECT_EQ(MysticEnchants::Atonement::HealPerAlly(1000, 20, 5, 10), 100u);
    EXPECT_EQ(MysticEnchants::Atonement::HealPerAlly(4, 20, 5, 1), 0u);    // too little: no search
}

TEST(EnchantAllyHealTest, AFirstHealOverTimePaysItsTotalInEitherMode)
{
    EXPECT_EQ(PerTick(200, 0, HotMode::RollOver, 2), 100);
    EXPECT_EQ(PerTick(200, 0, HotMode::Replace, 2), 100);
    EXPECT_EQ(PerTick(200, 0, HotMode::RollOver, 0), 0);
    EXPECT_EQ(PerTick(1, 0, HotMode::RollOver, 2), 0);
}

TEST(EnchantAllyHealTest, ARunningHealOverTimeOwesTheTicksNotDone)
{
    EXPECT_EQ(Unpaid(100, 2, 0), 200u);
    EXPECT_EQ(Unpaid(100, 2, 1), 100u);
    EXPECT_EQ(Unpaid(100, 2, 2), 0u);
    EXPECT_EQ(Unpaid(100, 2, 3), 0u);
    EXPECT_EQ(Unpaid(-5, 2, 0), 0u);
}

TEST(EnchantAllyHealTest, RollOverCarriesTheUnpaidRestAndReplaceDropsIt)
{
    // Cryotherapy: 200 over 2 seconds, again after the first tick, pays 300.
    EXPECT_EQ(PerTick(200, Unpaid(100, 2, 1), HotMode::RollOver, 2), 150);
    EXPECT_EQ(PerTick(200, Unpaid(100, 2, 1), HotMode::Replace, 2), 100);
}

TEST(EnchantAllyHealTest, ReplaceKeepsGroveMedicineAtItsRate)
{
    // 6 ticks of 100, again every 3 seconds: replaced it stays 100 a tick, rolled over it would settle at twice that.
    int32 replaced = 0;
    int32 rolled = 0;
    for (int refresh = 0; refresh < 30; ++refresh)
    {
        replaced = PerTick(600, Unpaid(replaced, 6, 3), HotMode::Replace, 6);
        rolled = PerTick(600, Unpaid(rolled, 6, 3), HotMode::RollOver, 6);
    }

    EXPECT_EQ(replaced, 100);
    EXPECT_GE(rolled, 195);
}

TEST(EnchantAllyHealTest, WithoutLeavesOutOneUnitOrThoseWithTheAura)
{
    EXPECT_TRUE(StaysIn(false, false, false));
    EXPECT_FALSE(StaysIn(true, false, false));
    EXPECT_FALSE(StaysIn(false, true, true));
    EXPECT_TRUE(StaysIn(false, true, false));
    // No aura asked for: having one does not matter.
    EXPECT_TRUE(StaysIn(false, false, true));
}
}
