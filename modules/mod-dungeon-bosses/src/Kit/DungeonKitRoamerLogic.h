/*
 * mod-dungeon-bosses, the shared dungeon kit: pure rules behind DungeonKitRoamers.h (Razorfen Downs KT-RFD, F57 and
 * F69: Amnennar's Frost Spectres and storms, The Long Cold's ramp storms and spectres; FACTS-FRAMEWORK L99 "roaming
 * hazard casters"). No engine headers; host-tested by tests/kit_roamers_test.cpp.
 *
 *   StaggerPhase       where a new roamer's glow falls in the shared period: the middle of the widest gap between the
 *                      roamers already glowing (two at 12 s: one every 6 s; four: one every 3 s)
 *   GlowClock          one roamer's glow: wait, glow `glowMs` (the warning), fire, wait `periodMs - glowMs`, ...
 *   ArenaBox           the bounding box of an arena (every region kind), for the random leg candidates
 *   RoamCandidates     `count` points drawn uniformly in that box (the caller's 0..1 source), kept when the arena holds
 *                      them at `z`
 *   PickRoamLeg        the first candidate whose leg from `from` is `minLegYd` to `maxLegYd` long and that the caller's
 *                      clean test passes; else the clean one nearest to that band; nullopt when none is clean
 *   PingPongNext       a wall-to-wall leg: the other end
 *   RoamPhaseClock     a roamer that first chases a mark for `chaseMs`, then roams (or ends)
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_ROAMER_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_ROAMER_LOGIC_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <vector>

namespace DungeonKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // The staggered glow clock
    // ----------------------------------------------------------------------------------------------------------------

    std::uint32_t constexpr kRoamPeriodMs = 12000;     // Amnennar's spectres: a nova every 12 s each
    std::uint32_t constexpr kRoamGlowMs = 2000;        // ... after a 2 s glow

    // `phases` are the existing roamers' times to their next glow start (ms, each in [0, periodMs)). Returns the time
    // to the new roamer's first glow start: the middle of the widest gap between them, measured around the period
    // (none: `periodMs / 2`; one at t: t + periodMs / 2). Ties: the earliest gap.
    inline std::uint32_t StaggerPhase(std::vector<std::uint32_t> phases, std::uint32_t periodMs)
    {
        if (!periodMs)
            return 0;
        if (phases.empty())
            return periodMs / 2;
        for (std::uint32_t& p : phases)
            p %= periodMs;
        std::sort(phases.begin(), phases.end());
        std::uint32_t bestGap = 0;
        std::uint32_t bestStart = phases.front();
        for (std::size_t i = 0; i < phases.size(); ++i)
        {
            std::uint32_t const from = phases[i];
            std::uint32_t const to = i + 1 < phases.size() ? phases[i + 1] : phases.front() + periodMs;
            std::uint32_t const gap = to - from;
            if (gap > bestGap)
            {
                bestGap = gap;
                bestStart = from;
            }
        }
        return (bestStart + bestGap / 2) % periodMs;
    }

    enum class GlowStep : std::uint8_t
    {
        None,
        GlowStart,      // the warning begins (register the circle, cast the glow look)
        Fire,           // the glow ran out (the nova lands: the registry resolves the circle)
    };

    // One roamer's clock. Start(firstGlowInMs) waits that long, then GlowStart; `glowMs` later Fire; then
    // `periodMs - glowMs` of waiting and the next GlowStart. At most one step per Update (a long diff carries over).
    class GlowClock
    {
    public:
        void Start(std::uint32_t firstGlowInMs, std::uint32_t periodMs = kRoamPeriodMs,
            std::uint32_t glowMs = kRoamGlowMs)
        {
            _periodMs = std::max<std::uint32_t>(periodMs, 1);
            _glowMs = std::min(glowMs, _periodMs);
            _leftMs = firstGlowInMs;
            _glowing = false;
            _active = true;
        }

        void Stop()
        {
            _active = false;
            _glowing = false;
        }

        GlowStep Update(std::uint32_t diff)
        {
            if (!_active)
                return GlowStep::None;
            if (_leftMs > diff)
            {
                _leftMs -= diff;
                return GlowStep::None;
            }
            std::uint32_t const over = diff - _leftMs;
            if (!_glowing)
            {
                _glowing = true;
                _leftMs = _glowMs > over ? _glowMs - over : 0;
                return GlowStep::GlowStart;
            }
            _glowing = false;
            std::uint32_t const wait = _periodMs - _glowMs;
            _leftMs = wait > over ? wait - over : 0;
            return GlowStep::Fire;
        }

        bool Active() const { return _active; }
        bool Glowing() const { return _active && _glowing; }
        // The time to the next glow start (StaggerPhase's input): while glowing, the rest of the glow plus the wait.
        std::uint32_t NextGlowInMs() const
        {
            if (!_active)
                return 0;
            return _glowing ? _leftMs + (_periodMs - _glowMs) : _leftMs;
        }
        std::uint32_t PeriodMs() const { return _periodMs; }

    private:
        std::uint32_t _periodMs = kRoamPeriodMs;
        std::uint32_t _glowMs = kRoamGlowMs;
        std::uint32_t _leftMs = 0;
        bool _glowing = false;
        bool _active = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Random legs in an arena
    // ----------------------------------------------------------------------------------------------------------------

    // The bounding box of every region of `arena` (an empty arena: a zero box).
    inline Box2 ArenaBox(Arena const& arena)
    {
        Box2 box;
        bool first = true;
        auto grow = [&](Vec2 p)
        {
            if (first)
            {
                box = Box2{ p.x, p.x, p.y, p.y };
                first = false;
                return;
            }
            box.minX = std::min(box.minX, p.x);
            box.maxX = std::max(box.maxX, p.x);
            box.minY = std::min(box.minY, p.y);
            box.maxY = std::max(box.maxY, p.y);
        };
        for (ArenaRegion const& r : arena.regions)
        {
            switch (r.kind)
            {
                case ArenaRegion::Kind::Polygon:
                    for (Vec2 const& p : r.polygon)
                        grow(p);
                    break;
                case ArenaRegion::Kind::Circle:
                    grow({ r.center.x - r.radius, r.center.y - r.radius });
                    grow({ r.center.x + r.radius, r.center.y + r.radius });
                    break;
                case ArenaRegion::Kind::FrameBox:
                    grow(FramePoint(r.frame, r.frameBox.minX, r.frameBox.minY));
                    grow(FramePoint(r.frame, r.frameBox.maxX, r.frameBox.minY));
                    grow(FramePoint(r.frame, r.frameBox.maxX, r.frameBox.maxY));
                    grow(FramePoint(r.frame, r.frameBox.minX, r.frameBox.maxY));
                    break;
            }
        }
        return box;
    }

    // `count` draws in the arena's box (two calls of `rand01` each, x then y), kept when the arena holds them at `z`.
    inline std::vector<Vec2> RoamCandidates(Arena const& arena, float z, std::uint32_t count,
        std::function<float()> const& rand01)
    {
        std::vector<Vec2> out;
        if (arena.Empty() || !rand01)
            return out;
        Box2 const box = ArenaBox(arena);
        out.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i)
        {
            float const u = std::clamp(rand01(), 0.f, 1.f);
            float const v = std::clamp(rand01(), 0.f, 1.f);
            Vec2 const p{ box.minX + u * (box.maxX - box.minX), box.minY + v * (box.maxY - box.minY) };
            if (arena.Contains(p, z))
                out.push_back(p);
        }
        return out;
    }

    // The next leg's end: the first candidate (the caller's order: random) that `clean` passes (empty: all pass) and
    // whose distance from `from` lies in [minLegYd, maxLegYd] (maxLegYd <= 0: no upper bound); else the clean one
    // whose distance is nearest that band; nullopt when none is clean.
    inline std::optional<Vec2> PickRoamLeg(Vec2 from, std::vector<Vec2> const& candidates, float minLegYd,
        float maxLegYd, std::function<bool(Vec2)> const& clean = {})
    {
        std::optional<Vec2> fallback;
        float fallbackMiss = std::numeric_limits<float>::max();
        for (Vec2 const& c : candidates)
        {
            if (clean && !clean(c))
                continue;
            float const d = Distance(from, c);
            float miss = 0.f;
            if (d < minLegYd)
                miss = minLegYd - d;
            else if (maxLegYd > 0.f && d > maxLegYd)
                miss = d - maxLegYd;
            if (miss <= 0.f)
                return c;
            if (miss < fallbackMiss)
            {
                fallbackMiss = miss;
                fallback = c;
            }
        }
        return fallback;
    }

    // A wall-to-wall roamer's next leg: toward `b` when it last went to `a` (`towardB` false), else toward `a`.
    inline Vec2 PingPongNext(Vec2 a, Vec2 b, bool& towardB)
    {
        towardB = !towardB;
        return towardB ? b : a;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Chase, then roam (Amnennar's Blizzard: 12 s on its mark at half a player's speed; heroic: then it drifts)
    // ----------------------------------------------------------------------------------------------------------------

    enum class RoamPhase : std::uint8_t
    {
        Roam,       // random legs, wall-to-wall legs or a path
        Chase,      // after its mark
        Ended,      // the chase ran out with afterChase End (the caller despawns it)
    };

    enum class AfterChase : std::uint8_t
    {
        Roam,       // drift on (heroic storms)
        End,        // gone (normal storms)
    };

    class RoamPhaseClock
    {
    public:
        // chaseMs 0: roaming from the start.
        void Start(std::uint32_t chaseMs, AfterChase after)
        {
            _after = after;
            _chaseLeftMs = chaseMs;
            _phase = chaseMs ? RoamPhase::Chase : RoamPhase::Roam;
        }

        // The phase after `diff`; `markGone` (the mark died or left) ends the chase early.
        RoamPhase Update(std::uint32_t diff, bool markGone = false)
        {
            if (_phase != RoamPhase::Chase)
                return _phase;
            if (markGone || _chaseLeftMs <= diff)
            {
                _chaseLeftMs = 0;
                _phase = _after == AfterChase::Roam ? RoamPhase::Roam : RoamPhase::Ended;
            }
            else
                _chaseLeftMs -= diff;
            return _phase;
        }

        RoamPhase Phase() const { return _phase; }
        std::uint32_t ChaseLeftMs() const { return _chaseLeftMs; }

    private:
        RoamPhase _phase = RoamPhase::Roam;
        AfterChase _after = AfterChase::Roam;
        std::uint32_t _chaseLeftMs = 0;
    };
}

#endif
