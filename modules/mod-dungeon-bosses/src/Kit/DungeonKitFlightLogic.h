/*
 * mod-dungeon-bosses, the shared dungeon kit (Molten Core WP KT-MC, F18): the pure rules of the straight flight
 * (DungeonKitFlight.h): how far it goes, how long it takes, and what it runs over. Host test: tests/mcore_kit_test.cpp.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_FLIGHT_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_FLIGHT_LOGIC_H

#include "DungeonKitMath.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace DungeonKit
{
    // Why a flight ended.
    enum class FlightEnd : std::uint8_t
    {
        Ran,        // ran its full length, or to the wall; the fear goes on standing still
        Broken,     // the fear went before it got there (damage, a dispel, a fear break)
        Gone        // the player died, left the map or logged out
    };

    inline char const* FlightEndName(FlightEnd why)
    {
        switch (why)
        {
            case FlightEnd::Ran: return "ran";
            case FlightEnd::Broken: return "broken";
            case FlightEnd::Gone: return "gone";
        }
        return "?";
    }

    constexpr float kFlightMinYd = 1.f;         // shorter than this (a wall at their back): they stand feared
    constexpr float kFlightWallInsetYd = 0.75f; // stop this far short of the wall

    // The bearing straight away from `source`; on top of it, `fallback` (the runner's own facing).
    inline float FlightBearing(Vec2 source, Vec2 runner, float fallback)
    {
        return Distance(source, runner) < 0.1f ? fallback : BearingTo(source, runner);
    }

    // The yards run: `wanted`, cut at a wall `wallYd` away (< 0: none within the ray) less the inset; 0 when there is
    // no room to run.
    inline float FlightYards(float wanted, float wallYd, float inset = kFlightWallInsetYd)
    {
        float yd = std::max(0.f, wanted);
        if (wallYd >= 0.f)
            yd = std::min(yd, std::max(0.f, wallYd - inset));
        return yd < kFlightMinYd ? 0.f : yd;
    }

    inline std::uint32_t FlightMs(float yards, float speed)
    {
        return speed > 0.f ? static_cast<std::uint32_t>(std::lround(yards / speed * 1000.f)) : 0;
    }

    // The leg a -> b (one poll of a flight) touches the circle.
    inline bool LegTouches(Vec2 a, Vec2 b, Vec2 center, float radius)
    {
        return SegmentDistance(a, b, center) <= radius;
    }

    // The leg a -> b enters the circle: it touches it and did not start inside. One entry per pool per run however
    // often the flight is polled.
    inline bool LegEnters(Vec2 a, Vec2 b, Vec2 center, float radius)
    {
        return Distance(a, center) > radius && LegTouches(a, b, center, radius);
    }
}

#endif
