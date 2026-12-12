/*
 * mod-dungeon-bosses, the shared dungeon kit (Blackfathom Deeps KT-BFD, handoff section 3.11 P3, F52 and F55): pure
 * rules for touches on moving units and for a spot lit while someone stands on it. No engine headers; host-tested by
 * tests/kit_touch_test.cpp. The engine half is DungeonKitTouch.h (MovingTouch, WakeAsAdd, OccupancyTwin).
 *
 *   PickTouches     which bodies (moving units: Kelris's drifting nightmares) the points (players) touch this poll:
 *                   inside the body's radius plus the point's (2D) and the z band; every pair taken nearest first,
 *                   each body touched once, each point touching at most one body (onePerPoint)
 *   OccupancyLatch  a spot's lit state with a debounce: lit once occupied for litAfterMs, dark once empty for
 *                   darkAfterMs (a step off and back inside the window keeps it lit), changes reported once
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_TOUCH_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_TOUCH_LOGIC_H

#include "DungeonKitMath.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>
#include <vector>

namespace DungeonKit
{
    struct TouchBody
    {
        Vec2 at;
        float z = 0.f;
        float radius = 0.f;     // the body's touch radius (a 4 yd nightmare: 4)
    };

    struct TouchPoint
    {
        Vec2 at;
        float z = 0.f;
        float radius = 0.f;     // the toucher's own reach (0: a point)
    };

    struct TouchHit
    {
        std::size_t body = 0;   // index into the bodies
        std::size_t point = 0;  // index into the points
        float dist = 0.f;       // 2D, center to center
    };

    // Every (body, point) pair within body.radius + point.radius (2D, edges count) and |dz| <= zBand, taken nearest
    // first (ties: the lower body, then the lower point index): each body is touched at most once, and with
    // onePerPoint each point touches at most one body. Hits come back in that order.
    inline std::vector<TouchHit> PickTouches(std::span<TouchBody const> bodies, std::span<TouchPoint const> points,
        float zBand, bool onePerPoint = true)
    {
        std::vector<TouchHit> pairs;
        for (std::size_t b = 0; b < bodies.size(); ++b)
            for (std::size_t p = 0; p < points.size(); ++p)
            {
                if (std::fabs(bodies[b].z - points[p].z) > zBand)
                    continue;
                float const d = Distance(bodies[b].at, points[p].at);
                if (d <= bodies[b].radius + points[p].radius + 1e-3f)
                    pairs.push_back({ b, p, d });
            }
        std::stable_sort(pairs.begin(), pairs.end(), [](TouchHit const& x, TouchHit const& y)
        {
            return std::tie(x.dist, x.body, x.point) < std::tie(y.dist, y.body, y.point);
        });
        std::vector<TouchHit> out;
        std::vector<bool> bodyUsed(bodies.size(), false);
        std::vector<bool> pointUsed(points.size(), false);
        for (TouchHit const& h : pairs)
        {
            if (bodyUsed[h.body] || (onePerPoint && pointUsed[h.point]))
                continue;
            bodyUsed[h.body] = true;
            pointUsed[h.point] = true;
            out.push_back(h);
        }
        return out;
    }

    enum class OccupancyChange : std::uint8_t
    {
        None,
        Lit,        // became lit this update
        Dark,       // went dark this update
    };

    // A spot's lit state: Update with "someone eligible stands on it now" every poll. Lit after `litAfterMs` of
    // continuous occupancy (0: at once), dark after `darkAfterMs` of continuous emptiness (0: at once).
    class OccupancyLatch
    {
    public:
        OccupancyLatch() = default;
        OccupancyLatch(std::uint32_t litAfterMs, std::uint32_t darkAfterMs)
            : _litAfterMs(litAfterMs), _darkAfterMs(darkAfterMs) { }

        OccupancyChange Update(bool occupied, std::uint32_t diffMs)
        {
            if (occupied)
            {
                _emptyMs = 0;
                if (_lit)
                    return OccupancyChange::None;
                _occupiedMs += diffMs;
                if (_occupiedMs < _litAfterMs)
                    return OccupancyChange::None;
                _lit = true;
                ++_lights;
                return OccupancyChange::Lit;
            }
            _occupiedMs = 0;
            if (!_lit)
                return OccupancyChange::None;
            _emptyMs += diffMs;
            if (_emptyMs < _darkAfterMs)
                return OccupancyChange::None;
            _lit = false;
            _emptyMs = 0;
            return OccupancyChange::Dark;
        }

        void Reset()
        {
            _lit = false;
            _occupiedMs = 0;
            _emptyMs = 0;
            _lights = 0;
        }

        bool Lit() const { return _lit; }
        std::uint32_t Lights() const { return _lights; }    // times it went lit since the Reset

    private:
        std::uint32_t _litAfterMs = 0;
        std::uint32_t _darkAfterMs = 500;
        std::uint32_t _occupiedMs = 0;
        std::uint32_t _emptyMs = 0;
        std::uint32_t _lights = 0;
        bool _lit = false;
    };
}

#endif
