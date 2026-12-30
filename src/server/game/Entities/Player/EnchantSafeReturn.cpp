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

// Custom: classless enchants W10, the safe return: the world side (EnchantSafeReturn.h).

#include "EnchantSafeReturn.h"
#include "DataMap.h"
#include "Map.h"
#include "Player.h"
#include "WorldSession.h"

namespace MysticEnchants::SafeReturn
{
    static constexpr char const* POINT_KEY = "MysticEnchants.SafeReturn.Point";

    struct StoredPoint : public DataMap::Base
    {
        Point point;
    };

    // Sets `z` down on the ground (it stays where it is in water). Returns whether there is a floor.
    static bool Settle(Player const* player, float x, float y, float& z)
    {
        float ground = INVALID_HEIGHT;
        player->UpdateAllowedPositionZ(x, y, z, &ground);
        return ground > INVALID_HEIGHT;
    }

    Point Here(Player const* player)
    {
        Point point;
        point.mapId = player->GetMapId();
        point.instanceId = player->GetInstanceId();
        player->GetPosition(point.x, point.y, point.z);
        point.orientation = player->GetOrientation();
        point.onTransport = player->GetTransport() != nullptr;
        point.hasFloor = Settle(player, point.x, point.y, point.z);
        return point;
    }

    Refusal CanReturn(Player const* player, Point const& point)
    {
        Situation now;
        now.alive = player->IsAlive();
        now.inVehicle = player->GetVehicle() != nullptr;
        now.onTransport = player->GetTransport() != nullptr;
        now.inFlight = player->IsInFlight();
        now.loggingOut = player->GetSession()->PlayerLogout();
        now.changingMap = !player->IsInWorld() || player->IsBeingTeleportedFar();
        now.mapId = player->GetMapId();
        now.instanceId = player->GetInstanceId();

        // The rest reads the map around the point, so only once the point is known to be on this map.
        Refusal const refusal = Check(point, now);
        if (refusal != Refusal::None)
            return refusal;

        now.distance = player->GetExactDist(point.x, point.y, point.z);
        float z = point.z;
        now.hasFloor = Settle(player, point.x, point.y, z);
        now.floorShift = z - point.z;
        now.inSight = player->IsWithinLOS(point.x, point.y, point.z);   // doors count
        return Check(point, now);
    }

    Point Remember(Player* player)
    {
        Point const point = Here(player);
        player->CustomData.GetDefault<StoredPoint>(POINT_KEY)->point = point;
        return point;
    }

    void Forget(Player* player)
    {
        player->CustomData.Erase(POINT_KEY);
    }

    Refusal Return(Player* player)
    {
        StoredPoint const* stored = player->CustomData.Get<StoredPoint>(POINT_KEY);
        if (!stored)
            return Refusal::NoPoint;

        Point const point = stored->point;
        Forget(player);

        Refusal const refusal = CanReturn(player, point);
        if (refusal == Refusal::None)
            player->NearTeleportTo(point.x, point.y, point.z, point.orientation);

        return refusal;
    }
}
