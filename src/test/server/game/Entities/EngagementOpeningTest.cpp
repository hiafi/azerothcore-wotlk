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

// Custom: pins Engagement::MayOpenOn, which enemies outside combat an ability's extra targets may pull.

#include "EngagementMechanics.h"
#include "gtest/gtest.h"

namespace
{

Engagement::OpeningSigns HostileInReach()
{
    Engagement::OpeningSigns signs;
    signs.attackable = true;
    signs.hostile = true;
    signs.inReach = true;
    return signs;
}

TEST(EngagementOpeningTest, HostileInReachIsPulled)
{
    EXPECT_TRUE(Engagement::MayOpenOn(HostileInReach()));
}

TEST(EngagementOpeningTest, OutOfReachOrUnattackableIsNot)
{
    Engagement::OpeningSigns far = HostileInReach();
    far.inReach = false;
    EXPECT_FALSE(Engagement::MayOpenOn(far));

    Engagement::OpeningSigns safe = HostileInReach();
    safe.attackable = false;
    EXPECT_FALSE(Engagement::MayOpenOn(safe));
}

TEST(EngagementOpeningTest, BreakableControlIsNeverBroken)
{
    Engagement::OpeningSigns sapped = HostileInReach();
    sapped.breakableControl = true;
    EXPECT_FALSE(Engagement::MayOpenOn(sapped));
}

TEST(EngagementOpeningTest, NeutralOnlyBesideANeutralMainTarget)
{
    Engagement::OpeningSigns neutral = HostileInReach();
    neutral.hostile = false;
    EXPECT_FALSE(Engagement::MayOpenOn(neutral));

    neutral.mainIsNeutral = true;
    EXPECT_TRUE(Engagement::MayOpenOn(neutral));
}

TEST(EngagementOpeningTest, PlayersCrittersTotemsAndEvadersAreSkipped)
{
    Engagement::OpeningSigns player = HostileInReach();
    player.playerSide = true;
    EXPECT_FALSE(Engagement::MayOpenOn(player));

    Engagement::OpeningSigns critter = HostileInReach();
    critter.critterOrTotem = true;
    EXPECT_FALSE(Engagement::MayOpenOn(critter));

    Engagement::OpeningSigns evader = HostileInReach();
    evader.evading = true;
    EXPECT_FALSE(Engagement::MayOpenOn(evader));
}

}
