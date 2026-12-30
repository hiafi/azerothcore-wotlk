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

#ifndef AZEROTHCORE_ENCHANT_SAFE_RETURN_H
#define AZEROTHCORE_ENCHANT_SAFE_RETURN_H

// Custom: classless enchants W10, the safe return (census-w10/WP1-REPORT.md; hard seven, ruling 9 A): notes where the
// player stands and later brings it back there, unless that is unsafe. The engine checks none of this
// (Player::TeleportTo): a return would pull the player out of a boss's grab, off a boat or through a closed door. The
// caller checks its own clause (MysticEnchants::IsClauseActive) first.

#include "Define.h"

class Player;

namespace MysticEnchants::SafeReturn
{
    constexpr float MAX_RANGE = 60.0f;
    // How far the floor under the point may have moved (an elevator, a bridge). More, and the point hangs in the air.
    constexpr float FLOOR_TOLERANCE = 3.0f;

    // The noted place.
    struct Point
    {
        uint32 mapId = 0;
        uint32 instanceId = 0;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;             // on the ground, also when the player was in the air; as it was in water
        float orientation = 0.0f;
        bool hasFloor = false;      // the server knows a floor there
        bool onTransport = false;   // on a boat, a zeppelin or in a vehicle on one: the point is open sea later
    };

    // The player when it would return. Distance, sight and floor only count when the map is the same.
    struct Situation
    {
        bool alive = true;
        bool inVehicle = false;
        bool onTransport = false;
        bool inFlight = false;
        bool loggingOut = false;
        bool changingMap = false;   // a loading screen is running
        uint32 mapId = 0;
        uint32 instanceId = 0;
        float distance = 0.0f;
        bool inSight = true;
        bool hasFloor = true;
        float floorShift = 0.0f;    // how far the settled point is from the noted height
    };

    enum class Refusal : uint8
    {
        None,           // the way back is safe
        NoPoint,        // nothing was noted
        LoggingOut,
        Dead,
        InVehicle,      // a boss's grab too: the teleport would free the player
        InFlight,
        OnTransport,    // at either end
        OtherMap,       // or another instance of it
        TooFar,
        NoFloor,
        OutOfSight,     // a wall or a closed door
    };

    // ---- pure rules ----

    constexpr Refusal Check(Point const& point, Situation const& now)
    {
        if (now.loggingOut)
            return Refusal::LoggingOut;

        if (!now.alive)
            return Refusal::Dead;

        if (now.inVehicle)
            return Refusal::InVehicle;

        if (now.inFlight)
            return Refusal::InFlight;

        if (now.onTransport || point.onTransport)
            return Refusal::OnTransport;

        if (now.changingMap || now.mapId != point.mapId || now.instanceId != point.instanceId)
            return Refusal::OtherMap;

        if (now.distance > MAX_RANGE)
            return Refusal::TooFar;

        if (point.hasFloor && (!now.hasFloor || now.floorShift > FLOOR_TOLERANCE || now.floorShift < -FLOOR_TOLERANCE))
            return Refusal::NoFloor;

        return now.inSight ? Refusal::None : Refusal::OutOfSight;
    }

    // ---- the world side (EnchantSafeReturn.cpp) ----

    // Where `player` stands now, set down on the ground. Read it before the teleport out: the server's position stays
    // the old one until the client has answered, so right after a teleport it is not to be trusted.
    Point Here(Player const* player);

    // Whether `player` may go back to `point` now.
    Refusal CanReturn(Player const* player, Point const& point);

    // Notes Here() for `player`; a newer point replaces it. Kept with the player, not with a summoned creature, so it
    // outlives that one. Returns the point (for a creature to stand on).
    Point Remember(Player* player);

    // Drops the point: the enchant went off.
    void Forget(Player* player);

    // Brings `player` back to the noted point if CanReturn allows it, and drops the point either way. Combat, target and
    // pet stay. Returns why not, or Refusal::None. Safe to call from an aura's remove hook.
    Refusal Return(Player* player);
}

#endif
