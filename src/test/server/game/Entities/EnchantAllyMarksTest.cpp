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

// Custom: classless enchants W10, marks on allies - pins the freeze's rules (EnchantAllyMarks.h). No Unit is needed.

#include "EnchantAllyMarks.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::AllyMarks;

// A mark with `left` ms under a channel that ticks every `interval` ms and is stopped after `stop` ms: what it has
// left. -1 when it ran out before the channel stopped.
int32 LeftAfter(int32 left, int32 interval, int32 stop)
{
    int32 const lead = LeadFor(interval);
    int32 duration = left + lead;
    int64 last = 0;
    for (int64 tick = interval; tick <= stop; tick += interval)
    {
        duration -= int32(tick - last);
        if (duration <= 0)
            return -1;

        duration += LostSince(tick, last, -1000);
        last = tick;
    }

    duration -= int32(stop - last);
    return duration > 0 ? AfterFreeze(duration, LostSince(stop, last, -1000), lead) : -1;
}

TEST(EnchantAllyMarksTest, AMarkKeepsItsTime)
{
    EXPECT_EQ(LeftAfter(5000, 1000, 4000), 5000);
    EXPECT_EQ(LeftAfter(5000, 500, 2000), 5000);        // Missile Barrage
}

TEST(EnchantAllyMarksTest, AMarkShorterThanATickLives)
{
    EXPECT_EQ(LeftAfter(100, 1000, 4000), 100);
    EXPECT_EQ(LeftAfter(1, 1000, 4000), 1);
}

TEST(EnchantAllyMarksTest, AStoppedChannelLeavesNothingExtra)
{
    EXPECT_EQ(LeftAfter(3000, 1000, 0), 3000);
    EXPECT_EQ(LeftAfter(3000, 1000, 10), 3000);
    EXPECT_EQ(LeftAfter(3000, 1000, 2700), 3000);
}

TEST(EnchantAllyMarksTest, AMarkPutOnDuringTheChannelLostOnlyItsOwnTime)
{
    EXPECT_EQ(LostSince(3000, 2000, 2400), 600);
    EXPECT_EQ(LostSince(3000, 2000, 500), 1000);
    EXPECT_EQ(LostSince(3000, 3000, 500), 0);
    EXPECT_EQ(LostSince(3000, 2000, 3000), 0);
}

TEST(EnchantAllyMarksTest, ItRunsOutByItselfAfterALateTick)
{
    EXPECT_EQ(AfterFreeze(100, 0, 1250), 1);
}
}
