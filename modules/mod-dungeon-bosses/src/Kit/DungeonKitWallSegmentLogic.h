/*
 * mod-dungeon-bosses, the shared dungeon kit: the wall-clipped segment's pure rules (Maraudon KT-MAR, F28: Razorlash's
 * Razor Hedge, "the Lash line from 6 yd out to the first wall, at most 39 yd", heroic "5 yd per end per 10 s until it
 * meets a wall or another hedge"). Built on the two-way wall ray's chord (DungeonKitWallRayLogic.h): the chord through
 * the origin along the bearing gives the walls both ways; the segment is a stretch of that line. No engine headers;
 * host-tested by tests/kit_roamers_test.cpp (the wall ray's test home). The engine half is DungeonKit::WallSegmentFrom
 * in DungeonKitRoamers.h.
 *
 * Positions on the segment's line are `t` yards from the origin along the bearing (negative: behind the origin).
 *
 *   WallSegment          the stretch [lo, hi] of the line, inside the walls [minT, maxT]
 *   SegmentOnChord       the segment from startYd to startYd + lengthYd, cut at the front wall, optionally at the
 *                        first crossing with another segment (less gapYd)
 *   FirstCrossingAlong   the nearest crossing with another segment between two t values (either direction)
 *   GrowSegment          both ends lengthen by stepYd, each stopped at its wall and at the first other segment
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_WALL_SEGMENT_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_WALL_SEGMENT_LOGIC_H

#include "DungeonKitMath.h"
#include "DungeonKitWallRayLogic.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace DungeonKit
{
    struct WallSegment
    {
        bool valid = false;
        Vec2 origin;                // the line's origin (the boss at the Lash)
        float bearing = 0.f;        // the line's direction (origin toward the far end)
        float z = 0.f;              // the origin's height (the engine fills each end's floor)
        float lo = 0.f;             // the near end, t yd from the origin
        float hi = 0.f;             // the far end (hi > lo when valid)
        float minT = 0.f;           // the wall behind the origin (-chord.backYd)
        float maxT = 0.f;           // the wall ahead (chord.frontYd)

        static constexpr float kEps = 0.01f;

        Vec2 At(float t) const { return Advance(origin, bearing, t); }
        Vec2 A() const { return At(lo); }                       // the near end
        Vec2 B() const { return At(hi); }                       // the far end
        Vec2 Mid() const { return At((lo + hi) * 0.5f); }       // the Hedgeroot's spot
        float Length() const { return valid ? hi - lo : 0.f; }
        bool LoAtWall() const { return lo <= minT + kEps; }
        bool HiAtWall() const { return hi >= maxT - kEps; }
    };

    // The nearest crossing of the segment's line between t = `fromT` and t = `toT` (either order: the search runs from
    // fromT toward toT) with any valid segment of `others`; its t, or nullopt. A crossing at fromT itself counts (an
    // end touching a hedge stays stopped by it).
    inline std::optional<float> FirstCrossingAlong(WallSegment const& seg, float fromT, float toT,
        std::vector<WallSegment> const& others)
    {
        if (std::fabs(toT - fromT) < WallSegment::kEps)
            return std::nullopt;
        Vec2 const from = seg.At(fromT);
        Vec2 const to = seg.At(toT);
        float const span = toT - fromT;
        std::optional<float> best;
        for (WallSegment const& o : others)
        {
            if (!o.valid)
                continue;
            std::optional<Vec2> const hit = SegmentsMeet(from, to, o.A(), o.B());
            if (!hit)
                continue;
            float const along = Distance(from, *hit);
            float const t = fromT + (span > 0.f ? along : -along);
            if (!best || std::fabs(t - fromT) < std::fabs(*best - fromT))
                best = t;
        }
        return best;
    }

    // The segment on `chord` (its `through` is the origin): from startYd to startYd + lengthYd along the chord's
    // bearing, cut at the front wall and, with `others`, at the first crossing beyond startYd less gapYd. Valid when
    // at least max(minLengthYd, a hair) long: a wall nearer than startYd leaves no segment.
    inline WallSegment SegmentOnChord(WallChord const& chord, float startYd, float lengthYd, float minLengthYd = 0.f,
        std::vector<WallSegment> const& others = {}, float gapYd = 0.f)
    {
        WallSegment s;
        s.origin = chord.through;
        s.bearing = chord.bearing;
        s.z = chord.aZ;
        s.minT = -chord.backYd;
        s.maxT = chord.frontYd;
        s.lo = std::max(startYd, s.minT);
        s.hi = std::min(startYd + std::max(0.f, lengthYd), s.maxT);
        if (!others.empty() && s.hi > s.lo)
            if (std::optional<float> const cut = FirstCrossingAlong(s, s.lo, s.hi, others))
                s.hi = std::max(s.lo, *cut - std::max(0.f, gapYd));
        s.valid = chord.valid && s.hi - s.lo > WallSegment::kEps && s.hi - s.lo >= minLengthYd;
        return s;
    }

    struct SegmentGrowth
    {
        float loGrewYd = 0.f;
        float hiGrewYd = 0.f;
        bool loBlocked = false;     // the near end stands at its wall or at another segment now
        bool hiBlocked = false;
        float Grew() const { return loGrewYd + hiGrewYd; }
        bool Stopped() const { return loBlocked && hiBlocked; }
    };

    // Each end lengthens by `stepYd` toward its wall (lo toward minT, hi toward maxT), stopped at the wall and at the
    // first crossing with `others` (less gapYd; never shrinking). The caller leaves the segment itself out of `others`.
    // A blocked end grows again on a later step when what blocked it is gone (a cut hedge).
    inline SegmentGrowth GrowSegment(WallSegment& seg, float stepYd, std::vector<WallSegment> const& others,
        float gapYd = 0.f)
    {
        SegmentGrowth g;
        if (!seg.valid)
        {
            g.loBlocked = g.hiBlocked = true;
            return g;
        }
        float const gap = std::max(0.f, gapYd);
        float const step = std::max(0.f, stepYd);

        float hi = std::min(seg.hi + step, seg.maxT);
        bool hiBlocked = hi >= seg.maxT - WallSegment::kEps;
        if (std::optional<float> const cut = FirstCrossingAlong(seg, seg.hi, seg.hi + step + gap, others))
        {
            float const limit = std::max(seg.hi, *cut - gap);
            if (limit <= hi + WallSegment::kEps)
            {
                hi = std::min(hi, limit);
                hiBlocked = true;
            }
        }
        float lo = std::max(seg.lo - step, seg.minT);
        bool loBlocked = lo <= seg.minT + WallSegment::kEps;
        if (std::optional<float> const cut = FirstCrossingAlong(seg, seg.lo, seg.lo - step - gap, others))
        {
            float const limit = std::min(seg.lo, *cut + gap);
            if (limit >= lo - WallSegment::kEps)
            {
                lo = std::max(lo, limit);
                loBlocked = true;
            }
        }
        g.hiGrewYd = hi - seg.hi;
        g.loGrewYd = seg.lo - lo;
        g.hiBlocked = hiBlocked;
        g.loBlocked = loBlocked;
        seg.hi = hi;
        seg.lo = lo;
        return g;
    }
}

#endif
