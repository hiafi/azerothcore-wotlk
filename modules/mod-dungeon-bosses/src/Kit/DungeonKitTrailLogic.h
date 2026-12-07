/*
 * mod-dungeon-bosses, the shared dungeon kit (Stormwind Stockade WP KT-S, HANDOFF section 3.11, F21): pure rules for a
 * fixed trail, a polyline a unit walks leg by leg in straight lines (Kam Deepfury's sparks, the hard mode Sapper's).
 * No engine headers; host-tested by tests/kit_stockade_test.cpp. The engine half is CrawlPickupSpec::trail
 * (DungeonKitChase.h): each leg is a MovePoint with no path generation, so the walker never bends round the mesh.
 *
 *   TrailLength     the 2D length of a polyline
 *   NearestOnTrail  the polyline point nearest a spot: distance, segment, distance along the trail
 *   NearTrail       a spot within `yd` of a trail (Kam's "a bomb landing within 1 yd of a trail lights a spark")
 *   PointAlong      the point `along` yd from the trail's start (clamped)
 *   TrailSpeedFor   the speed that walks `lengthYd` in `ms` (Kam: a trail in 8 s)
 *   TrailWalk       the legs: where to walk now, when a leg is done, a stalled leg re-issued, the yards left
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_TRAIL_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_TRAIL_LOGIC_H

#include "DungeonKitMath.h"
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>
#include <vector>

namespace DungeonKit
{
    inline float TrailLength(std::span<Vec2 const> pts)
    {
        float total = 0.f;
        for (std::size_t i = 1; i < pts.size(); ++i)
            total += Distance(pts[i - 1], pts[i]);
        return total;
    }

    // The polyline point nearest `p`. `segment` is the index of the segment's first point (pts[segment] to
    // pts[segment + 1]); `along` the distance from the trail's start to that point along the trail. A one-point trail
    // is that point (segment 0, along 0); an empty one is infinitely far.
    struct TrailNear
    {
        float distance = std::numeric_limits<float>::infinity();
        std::size_t segment = 0;
        float along = 0.f;
    };

    inline TrailNear NearestOnTrail(std::span<Vec2 const> pts, Vec2 p)
    {
        TrailNear best;
        if (pts.empty())
            return best;
        if (pts.size() == 1)
        {
            best.distance = Distance(pts[0], p);
            return best;
        }
        float walked = 0.f;
        for (std::size_t i = 0; i + 1 < pts.size(); ++i)
        {
            float along = 0.f;
            float const d = SegmentDistance(pts[i], pts[i + 1], p, &along);
            if (d < best.distance)
            {
                best.distance = d;
                best.segment = i;
                best.along = walked + along;
            }
            walked += Distance(pts[i], pts[i + 1]);
        }
        return best;
    }

    // Point-to-segment on every leg (D4 KD3: a landing within 1 yd of a trail lights a spark there).
    inline bool NearTrail(std::span<Vec2 const> pts, Vec2 p, float yd)
    {
        return NearestOnTrail(pts, p).distance <= yd;
    }

    inline Vec2 PointAlong(std::span<Vec2 const> pts, float along)
    {
        if (pts.empty())
            return {};
        if (along <= 0.f)
            return pts.front();
        for (std::size_t i = 0; i + 1 < pts.size(); ++i)
        {
            float const len = Distance(pts[i], pts[i + 1]);
            if (along <= len)
            {
                float const t = len > 1e-6f ? along / len : 0.f;
                return { pts[i].x + t * (pts[i + 1].x - pts[i].x), pts[i].y + t * (pts[i + 1].y - pts[i].y) };
            }
            along -= len;
        }
        return pts.back();
    }

    // yd/s that walks `lengthYd` in `ms` (0 when either is not positive). Kam's three trails in 8 s: 2.58, 2.82, 2.28.
    constexpr float TrailSpeedFor(float lengthYd, std::uint32_t ms)
    {
        return lengthYd > 0.f && ms > 0 ? lengthYd * 1000.f / static_cast<float>(ms) : 0.f;
    }

    // A walker's legs on a fixed trail. Start puts it on the trail at the segment nearest where it stands (a spark lit
    // halfway along by a bomb walks the rest); each Update says whether to issue a MovePoint to the next point (a leg
    // done, or a leg that stalled: the walker idle short of the point), or that the trail is done.
    class TrailWalk
    {
    public:
        static constexpr float kLegReachYd = 0.4f;          // an idle walker within this of a point: that leg is done
        static constexpr float kSnapYd = 0.05f;             // within this, done even while still moving
        static constexpr std::uint32_t kReissueMs = 250;    // a stalled leg is re-issued at most this often

        enum class Order : std::uint8_t
        {
            None,       // keep walking (or nothing to do: not started, or done earlier)
            Move,       // issue a MovePoint to `to` (point index `index`)
            Done        // the last point is reached (returned once)
        };

        struct Step
        {
            Order order = Order::None;
            std::size_t index = 0;
            Vec2 to;
        };

        // The first order is Move to the end of the segment nearest `from` (Done at once for a trail of fewer than two
        // points, or when `from` already stands on the last point).
        Step Start(std::vector<Vec2> pts, Vec2 from, float legReach = kLegReachYd)
        {
            _pts = std::move(pts);
            _done = false;
            _doneReported = false;
            _sinceIssueMs = 0;
            _started = true;
            if (_pts.size() < 2)
                return Finish();
            _next = NearestOnTrail(_pts, from).segment + 1;
            while (_next < _pts.size() && Distance(from, _pts[_next]) <= legReach)
                ++_next;
            if (_next >= _pts.size())
                return Finish();
            return Issue();
        }

        // `pos` where the walker is now; `idle` it has no move in progress (its spline finished or was cut). A leg is
        // done when the walker has stopped within `legReach` of its point (or is on it): a leg is never cut short while
        // the walker still moves, so the walk keeps to the trail at a bend (at most one update's pause there).
        Step Update(Vec2 pos, bool idle, std::uint32_t diffMs, float legReach = kLegReachYd)
        {
            if (!_started || _done)
                return {};
            _sinceIssueMs += diffMs;
            float const d = Distance(pos, _pts[_next]);
            if (d <= kSnapYd || (idle && d <= legReach))
            {
                ++_next;
                if (_next >= _pts.size())
                    return Finish();
                return Issue();
            }
            if (idle && _sinceIssueMs >= kReissueMs)
                return Issue();
            return {};
        }

        // The 2D yards still to walk: to the next point, then the remaining legs (0 when done or not started).
        float RemainingYd(Vec2 pos) const
        {
            if (!_started || _done || _next >= _pts.size())
                return 0.f;
            float total = Distance(pos, _pts[_next]);
            for (std::size_t i = _next + 1; i < _pts.size(); ++i)
                total += Distance(_pts[i - 1], _pts[i]);
            return total;
        }

        bool Started() const { return _started; }
        bool Done() const { return _done; }
        std::size_t Next() const { return _next; }
        std::vector<Vec2> const& Points() const { return _pts; }

        void Clear()
        {
            _pts.clear();
            _next = 0;
            _started = false;
            _done = false;
            _doneReported = false;
            _sinceIssueMs = 0;
        }

    private:
        Step Issue()
        {
            _sinceIssueMs = 0;
            return { Order::Move, _next, _pts[_next] };
        }

        Step Finish()
        {
            _done = true;
            if (_doneReported)
                return {};
            _doneReported = true;
            return { Order::Done, _pts.empty() ? 0 : _pts.size() - 1, _pts.empty() ? Vec2{} : _pts.back() };
        }

        std::vector<Vec2> _pts;
        std::size_t _next = 0;
        std::uint32_t _sinceIssueMs = 0;
        bool _started = false;
        bool _done = false;
        bool _doneReported = false;
    };
}

#endif
