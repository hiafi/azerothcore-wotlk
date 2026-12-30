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

// Custom: classless enchants W10, the safe return - pins every refusal (EnchantSafeReturn.h). No Player or world is
// needed.

#include "EnchantSafeReturn.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::SafeReturn;

Point StartPoint()
{
    Point point;
    point.mapId = 409;
    point.instanceId = 7;
    point.hasFloor = true;
    return point;
}

Situation SafeSituation()
{
    Situation now;
    now.mapId = 409;
    now.instanceId = 7;
    now.distance = 25.0f;
    return now;
}

TEST(EnchantSafeReturnTest, AnOrdinaryReturnIsSafe)
{
    EXPECT_EQ(Check(StartPoint(), SafeSituation()), Refusal::None);
}

TEST(EnchantSafeReturnTest, NotTheDeadOrThoseLoggingOut)
{
    Situation now = SafeSituation();
    now.alive = false;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::Dead);
    now.loggingOut = true;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::LoggingOut);
}

TEST(EnchantSafeReturnTest, NotOutOfAGrabOrAFlight)
{
    Situation now = SafeSituation();
    now.inVehicle = true;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::InVehicle);
    now = SafeSituation();
    now.inFlight = true;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::InFlight);
}

TEST(EnchantSafeReturnTest, NotWithATransportAtEitherEnd)
{
    Situation now = SafeSituation();
    now.onTransport = true;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::OnTransport);
    Point start = StartPoint();
    start.onTransport = true;
    EXPECT_EQ(Check(start, SafeSituation()), Refusal::OnTransport);
}

TEST(EnchantSafeReturnTest, NotToAnotherMapOrInstance)
{
    Situation now = SafeSituation();
    now.mapId = 0;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::OtherMap);
    now = SafeSituation();
    now.instanceId = 8;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::OtherMap);
    now = SafeSituation();
    now.changingMap = true;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::OtherMap);
}

TEST(EnchantSafeReturnTest, NotFurtherThanSixtyYards)
{
    Situation now = SafeSituation();
    now.distance = 60.0f;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::None);
    now.distance = 60.1f;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::TooFar);
}

TEST(EnchantSafeReturnTest, NotThroughAClosedDoor)
{
    Situation now = SafeSituation();
    now.inSight = false;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::OutOfSight);
}

TEST(EnchantSafeReturnTest, NotWhereTheFloorIsGone)
{
    Situation now = SafeSituation();
    now.hasFloor = false;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::NoFloor);
    now = SafeSituation();
    now.floorShift = -3.5f;     // an elevator went down
    EXPECT_EQ(Check(StartPoint(), now), Refusal::NoFloor);
    now.floorShift = 3.5f;      // or came up
    EXPECT_EQ(Check(StartPoint(), now), Refusal::NoFloor);
    now.floorShift = -1.0f;
    EXPECT_EQ(Check(StartPoint(), now), Refusal::None);
}

TEST(EnchantSafeReturnTest, AFloorTheServerNeverKnewIsNotAskedFor)
{
    Point start = StartPoint();
    start.hasFloor = false;
    Situation now = SafeSituation();
    now.hasFloor = false;
    EXPECT_EQ(Check(start, now), Refusal::None);
}
}
