/*
 * mod-dungeon-bosses, the shared dungeon kit (Molten Core WP KT-MC, F28): the pure rules of a line between two moving
 * ends that hits whoever crosses it, once per crossing (DungeonKitChain.h). Host test: tests/mcore_kit_test.cpp.
 *
 * A crossing. The line is the segment between the two ends, `halfWidth` to each side. A player crosses when they
 * step into it, or when they were on one side at the last poll and are on the other side now with the line between (a
 * charge, a sprint, or the line itself swept over them: only the positions relative to the line count, so it does not
 * matter who moved). Walking on through and out the other side is the same crossing. The next one counts only after
 * they were clear of the line by `rearmYd`. Whoever stands in the line when it lights is hit by its first poll.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_CROSSING_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_CROSSING_LOGIC_H

#include "DungeonKitMath.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>

namespace DungeonKit
{
    // A point as the line sees it.
    struct ChainSpot
    {
        float along = 0.f;      // yd from end A toward end B
        float side = 0.f;       // yd off the line, signed (left of A -> B is positive)
        float off = 0.f;        // yd from the segment (its ends round)
        float length = 0.f;     // the segment's length then
    };

    inline ChainSpot SpotOnChain(Vec2 a, Vec2 b, Vec2 p)
    {
        ChainSpot s;
        s.length = Distance(a, b);
        s.off = SegmentDistance(a, b, p);
        if (s.length < 0.01f)
        {
            s.side = Distance(a, p);
            return s;
        }
        float const ux = (b.x - a.x) / s.length;
        float const uy = (b.y - a.y) / s.length;
        s.along = (p.x - a.x) * ux + (p.y - a.y) * uy;
        s.side = (p.y - a.y) * ux - (p.x - a.x) * uy;
        return s;
    }

    // Between two polls the spot passed from one side to the other with the line between.
    inline bool SweptThrough(ChainSpot const& was, ChainSpot const& now)
    {
        if ((was.side > 0.f) == (now.side > 0.f))
            return false;
        float const span = std::abs(was.side) + std::abs(now.side);
        float const t = span > 0.f ? std::abs(was.side) / span : 0.f;
        float const along = was.along + (now.along - was.along) * t;
        float const length = was.length + (now.length - was.length) * t;
        return along >= 0.f && along <= length;
    }

    class CrossingJudge
    {
    public:
        explicit CrossingJudge(float halfWidth = 1.f, float rearmYd = 1.f) : _half(halfWidth), _rearm(rearmYd) { }

        // One poll for one player. True: this is a crossing, hit them.
        bool Observe(std::uint64_t who, ChainSpot const& now)
        {
            bool const inside = now.off <= _half;
            auto it = _seen.find(who);
            if (it == _seen.end())
            {
                _seen[who] = { now, inside };
                return inside;
            }
            Seen& seen = it->second;
            bool const crossed = !seen.on && (inside || SweptThrough(seen.last, now));
            if (inside)
                seen.on = true;
            else if (now.off > _half + _rearm)
                seen.on = false;
            else if (crossed)
                seen.on = true;     // swept through and still right beside it: one crossing
            seen.last = now;
            return crossed;
        }

        // Not judged this poll (dead, an end of the line): their next poll starts fresh.
        void Forget(std::uint64_t who) { _seen.erase(who); }
        void Clear() { _seen.clear(); }
        float HalfWidth() const { return _half; }

    private:
        struct Seen
        {
            ChainSpot last;
            bool on = false;        // in the line, or not clear of it yet
        };

        float _half;
        float _rearm;
        std::unordered_map<std::uint64_t, Seen> _seen;
    };

    // How long the line has lain across a circle without a break (a chain held across the boss).
    class LiesAcross
    {
    public:
        std::uint32_t Observe(Vec2 a, Vec2 b, Vec2 center, float radius, std::uint32_t diffMs)
        {
            if (SegmentDistance(a, b, center) <= radius)
                _ms += diffMs;
            else
                _ms = 0;
            return _ms;
        }

        std::uint32_t Ms() const { return _ms; }
        void Reset() { _ms = 0; }

    private:
        std::uint32_t _ms = 0;
    };
}

#endif
