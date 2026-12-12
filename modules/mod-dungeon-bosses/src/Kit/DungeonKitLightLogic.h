/*
 * mod-dungeon-bosses, the shared dungeon kit (Gnomeregan WP-KT-G, handoff sections 3.11 and 3.4 F23, F53): pure rules
 * for turning lights, cones that turn without stopping around an anchor (the Mobile Alert System's searchlights, the
 * Whole Workshop's lights on Thermaplugg). No engine headers; host-tested by tests/kit_lights_test.cpp. The engine half
 * is DungeonKitLights.h (TurningLights).
 *
 *   LightClock     `count` lights evenly spaced, turning at degPerSec (+1 counter-clockwise, -1 clockwise); Hold
 *                  stops them for a while, Reverse stops them and turns them the other way after the stop, SetSpeed
 *                  changes the rate (the heroic +10% per Spotted). Continuous, not stepped (TurningBeams steps)
 *   LightArc       the bearings one light's middle sweeps over the next N ms (the stop first, then the turn): the bot
 *                  look ahead knows the direction and the reversal
 *   SweptSector    the one cone that covers a light of `coneDeg` over its arc (full circle past 360 degrees)
 *   ScaledLookAhead a late look-ahead window shrunk at a faster turn (its swept angle held; GN2-7 RF9)
 *   LookAheadReachYd the look-ahead sectors' length: their own when set, else the light's (STAGE-HEROIC-11 fix A)
 *   InLight        is a point inside a light (2D cone from the apex, InFrontalCone's rule, optional inner radius)
 *   TouchLatch     one touch per player per latch (the Spotted 3 s latch), shared by every light of a set
 *   TurnTo         (Uldaman WP-KT-U, F14) a step turn: after the hold, the lights turn the shortest way to a bearing
 *                  over a set time, then stand (or resume the continuous rate). Olaf's Guard: degPerSec 0, a 2 s
 *                  TurnTo every 8 s; the look ahead covers the step's arc
 *   BestCover      the bearing whose cone covers the most points (Olaf turns toward the most players); ties go to the
 *                  smallest turn from the current bearing
 *   Line lights    (Blackfathom Deeps KT-BFD, F24: Ghamoo-ra's Spout, a 45 by 4 yd jet turning about him) InLineLight:
 *                  is a point on a line `widthYd` wide from the apex; LineSweptZones: the floor a turning line covers
 *                  over its arc as one sector (the arc's opening, reaching the line's far corners) plus the line at
 *                  each end of the arc; InLineSweep answers the union (the bot look ahead registers exactly these)
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_LIGHT_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_LIGHT_LOGIC_H

#include "DungeonKitMath.h"
#include "DungeonKitZoneLogic.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>

namespace DungeonKit
{
    // The arc a light's middle sweeps: from `from` (radians, [0, 2pi)) by `sweep` (signed radians: + is
    // counter-clockwise). sweep 0: the light stands still for the whole horizon.
    struct LightArc
    {
        float from = 0.f;
        float sweep = 0.f;
    };

    // A cone covering a light over its arc: `bearing` is the cone's middle, `angleDeg` its full opening (360: the
    // whole circle).
    struct LightSector
    {
        float bearing = 0.f;
        float angleDeg = 0.f;

        bool Full() const { return angleDeg >= 360.f; }
    };

    // Turning lights. Bearings in radians on the map plane (0 = +x, north; growing counter-clockwise, toward +y west).
    class LightClock
    {
    public:
        LightClock() = default;
        LightClock(float startBearing, float degPerSec, std::uint8_t count, int direction = 1)
            : _bearing(BeamClock::Wrap(startBearing)), _degPerSec(std::max(0.f, degPerSec)),
              _count(std::max<std::uint8_t>(1, count)), _direction(direction < 0 ? -1 : 1) { }

        float Bearing() const { return _bearing; }
        float DegPerSec() const { return _degPerSec; }
        int Direction() const { return _direction; }
        std::uint8_t Count() const { return _count; }
        std::uint32_t HoldLeftMs() const { return _holdLeftMs; }
        bool Turning() const { return _holdLeftMs == 0 && (_stepLeftMs > 0 || _degPerSec > 0.f); }
        bool Stepping() const { return _stepLeftMs > 0; }
        std::uint32_t StepLeftMs() const { return _stepLeftMs; }
        std::uint32_t Reversals() const { return _reversals; }
        float TurnedDeg() const { return _turnedDeg; }     // total turned, both ways (a log number)

        // Light `i`'s bearing now (light 0 is Bearing(); the others 360 / count apart, counter-clockwise).
        float BearingOf(std::uint8_t i) const
        {
            return BeamClock::Wrap(_bearing + kTwoPi * static_cast<float>(i % _count) / static_cast<float>(_count));
        }

        // `diffMs` passes: the hold runs down first, then a step turn (TurnTo), the rest of the time turns the lights
        // at the continuous rate.
        void Advance(std::uint32_t diffMs)
        {
            std::uint32_t const held = std::min(diffMs, _holdLeftMs);
            _holdLeftMs -= held;
            std::uint32_t turning = diffMs - held;
            if (turning && _stepLeftMs)
            {
                std::uint32_t const stepped = std::min(turning, _stepLeftMs);
                float const rad = _stepRadPerMs * static_cast<float>(stepped);
                _stepLeftMs -= stepped;
                _bearing = _stepLeftMs ? BeamClock::Wrap(_bearing + rad) : _stepTarget;
                _turnedDeg += std::fabs(rad) * 180.f / kPi;
                turning -= stepped;
            }
            if (turning == 0 || _degPerSec <= 0.f)
                return;
            float const deg = _degPerSec * static_cast<float>(turning) / 1000.f;
            _bearing = BeamClock::Wrap(_bearing + static_cast<float>(_direction) * deg * kPi / 180.f);
            _turnedDeg += deg;
        }

        // The lights stand still for `ms` from now (a longer hold already running is kept).
        void Hold(std::uint32_t ms) { _holdLeftMs = std::max(_holdLeftMs, ms); }

        // MA4: the lights stop for `stopMs`, then turn the other way. A running step turn is dropped where it is.
        void Reverse(std::uint32_t stopMs)
        {
            _stepLeftMs = 0;
            _direction = -_direction;
            _holdLeftMs = stopMs;
            ++_reversals;
        }

        void SetSpeed(float degPerSec) { _degPerSec = std::max(0.f, degPerSec); }

        // A step turn (F14, Olaf's Guard): once the hold has run down, light 0 turns the shortest way to `bearing`
        // over `ms` (0: at once), the others with it; then the continuous rate resumes (0: they stand). A new TurnTo
        // replaces a running one from where the lights are now. Returns the signed turn in radians (+ is
        // counter-clockwise).
        float TurnTo(float bearing, std::uint32_t ms)
        {
            float const target = BeamClock::Wrap(bearing);
            float const delta = ShortestTurn(_bearing, target);
            if (ms == 0)
            {
                _bearing = target;
                _turnedDeg += std::fabs(delta) * 180.f / kPi;
                _stepLeftMs = 0;
                return delta;
            }
            _stepTarget = target;
            _stepLeftMs = ms;
            _stepRadPerMs = delta / static_cast<float>(ms);
            return delta;
        }

        // The signed shortest turn from `from` to `to`, radians in (-pi, pi].
        static float ShortestTurn(float from, float to)
        {
            float d = std::fmod(to - from, kTwoPi);
            if (d <= -kPi)
                d += kTwoPi;
            else if (d > kPi)
                d -= kTwoPi;
            return d;
        }

        // The arc light `i`'s middle sweeps over the next `horizonMs`: the hold first, then the step turn, then the
        // turn in the current direction (a Reverse has already flipped it, so the arc after a reversal runs the new
        // way). With no step, `from` is the light's bearing now and `sweep` signed; a step and a turn the other way
        // give the arc covering both (from its clockwise end, sweep >= 0).
        LightArc Ahead(std::uint8_t i, std::uint32_t horizonMs) const
        {
            LightArc arc;
            arc.from = BearingOf(i);
            std::uint32_t turning = horizonMs > _holdLeftMs ? horizonMs - _holdLeftMs : 0;
            float step = 0.f;
            if (_stepLeftMs)
            {
                std::uint32_t const stepped = std::min(turning, _stepLeftMs);
                step = _stepRadPerMs * static_cast<float>(stepped);
                turning -= stepped;
            }
            float const deg = _degPerSec * static_cast<float>(turning) / 1000.f;
            float const rest = static_cast<float>(_direction) * deg * kPi / 180.f;
            if (step == 0.f || rest == 0.f || (step > 0.f) == (rest > 0.f))
            {
                arc.sweep = step + rest;
                return arc;
            }
            float const lo = std::min({ 0.f, step, step + rest });
            float const hi = std::max({ 0.f, step, step + rest });
            arc.from = BeamClock::Wrap(arc.from + lo);
            arc.sweep = hi - lo;
            return arc;
        }

    private:
        float _bearing = 0.f;
        float _degPerSec = 0.f;
        std::uint8_t _count = 1;
        int _direction = 1;
        std::uint32_t _holdLeftMs = 0;
        std::uint32_t _reversals = 0;
        float _turnedDeg = 0.f;
        std::uint32_t _stepLeftMs = 0;
        float _stepRadPerMs = 0.f;
        float _stepTarget = 0.f;
    };

    // A bot look-ahead window: the sweep of the next aheadMs, registered every stepMs.
    struct LookAheadWindow
    {
        std::uint32_t aheadMs = 0;
        std::uint32_t stepMs = 0;
    };

    // A late (long) look-ahead window at a faster turn (GN2-7 RF9, the Alert System heroic after light Spotteds):
    // the window shrinks so its swept angle stays the base rate's (aheadMs x base / now), the step with it so the bots
    // keep the late window's reaction time (aheadMs - stepMs), and never below the early window (which it becomes
    // once the turn is fast enough). At the base rate or slower: `late` unchanged.
    inline LookAheadWindow ScaledLookAhead(LookAheadWindow late, LookAheadWindow early, float baseDegPerSec,
        float degPerSec)
    {
        if (baseDegPerSec <= 0.f || degPerSec <= baseDegPerSec)
            return late;
        std::uint32_t const react = late.aheadMs > late.stepMs ? late.aheadMs - late.stepMs : 0;
        float const scaled = static_cast<float>(late.aheadMs) * baseDegPerSec / degPerSec;
        LookAheadWindow w;
        w.aheadMs = std::max(early.aheadMs, static_cast<std::uint32_t>(scaled));
        w.stepMs = std::max(early.stepMs, w.aheadMs > react ? w.aheadMs - react : 0u);
        return w;
    }

    // How long the bots' look-ahead sectors are: `lookAheadLengthYd` when set (above 0), else the light's own
    // `lengthYd`. A look-ahead longer than the light keeps its far tip off the floor the bots stand on, so the nearest
    // way out of a fresh sector is its side, never past the tip (STAGE-HEROIC-11 fix A, the Alert System heroic).
    inline float LookAheadReachYd(float lengthYd, float lookAheadLengthYd)
    {
        return lookAheadLengthYd > 0.f ? lookAheadLengthYd : lengthYd;
    }

    // The cone of `coneDeg` swept along `arc`: its middle halfway along the arc, its opening the cone plus the arc
    // (360 or more: the whole circle).
    inline LightSector SweptSector(LightArc const& arc, float coneDeg)
    {
        LightSector s;
        float const sweepDeg = std::fabs(arc.sweep) * 180.f / kPi;
        s.angleDeg = std::min(360.f, std::max(0.f, coneDeg) + sweepDeg);
        s.bearing = BeamClock::Wrap(arc.from + arc.sweep * 0.5f);
        return s;
    }

    // Is `p` inside a light from `apex` along `bearing`, `angleDeg` wide and `lengthYd` long, and at least `innerYd`
    // from the apex? 2D (the caller checks the height band), edges count as inside (InFrontalCone).
    inline bool InLight(Vec2 apex, float bearing, float angleDeg, float lengthYd, Vec2 p, float innerYd = 0.f)
    {
        if (innerYd > 0.f && Distance(apex, p) < innerYd)
            return false;
        if (angleDeg >= 360.f)
            return Distance(apex, p) <= lengthYd;
        return InFrontalCone(apex, bearing, p, angleDeg, lengthYd);
    }

    // Where to turn a cone of `angleDeg` and `lengthYd` on `apex` so it covers the most `points` (Olaf's Guard turns
    // toward the most players). Candidates: each point's bearing, and the bearings that put a point on either edge.
    // Ties go to the smallest turn from `current`; with no point in reach the bearing stays `current` (count 0).
    struct CoverPick
    {
        float bearing = 0.f;
        std::uint32_t count = 0;
    };

    inline CoverPick BestCover(Vec2 apex, std::span<Vec2 const> points, float angleDeg, float lengthYd, float current)
    {
        CoverPick best{ BeamClock::Wrap(current), 0 };
        float bestTurn = 0.f;
        float const half = std::max(0.f, angleDeg) * 0.5f * kPi / 180.f * 0.999f;   // just inside the edge
        auto consider = [&](float bearing)
        {
            bearing = BeamClock::Wrap(bearing);
            std::uint32_t n = 0;
            for (Vec2 const& p : points)
                if (InLight(apex, bearing, angleDeg, lengthYd, p))
                    ++n;
            float const turn = std::fabs(LightClock::ShortestTurn(current, bearing));
            if (n > best.count || (n == best.count && n > 0 && turn < bestTurn))
            {
                best = { bearing, n };
                bestTurn = turn;
            }
        };
        for (Vec2 const& p : points)
        {
            if (Distance(apex, p) > lengthYd || Distance(apex, p) < 0.01f)
                continue;
            float const b = BearingTo(apex, p);
            consider(b);
            consider(b + half);
            consider(b - half);
        }
        return best;
    }

    // One touch per key per latch: Try answers true (and starts the latch) when `key` has not touched within the
    // last `latchMs`. Times are one clock's milliseconds (the owner's fight time).
    class TouchLatch
    {
    public:
        bool Try(std::uint64_t key, std::uint32_t nowMs, std::uint32_t latchMs)
        {
            auto it = _last.find(key);
            if (it != _last.end() && nowMs - it->second < latchMs)
                return false;
            _last[key] = nowMs;
            return true;
        }

        // Milliseconds until `key` may touch again (0: now).
        std::uint32_t LeftMs(std::uint64_t key, std::uint32_t nowMs, std::uint32_t latchMs) const
        {
            auto it = _last.find(key);
            if (it == _last.end() || nowMs - it->second >= latchMs)
                return 0;
            return latchMs - (nowMs - it->second);
        }

        void Clear() { _last.clear(); }
        std::size_t Size() const { return _last.size(); }

    private:
        std::unordered_map<std::uint64_t, std::uint32_t> _last;
    };

    // ---- line lights (Blackfathom Deeps KT-BFD, F24) ----------------------------------------------------------------

    // Is `p` on a line light from `apex` along `bearing`, `lengthYd` long and `widthYd` wide (the registry's Line from
    // its source: 0 <= along <= length, |across| <= width / 2)? 2D, edges inside.
    inline bool InLineLight(Vec2 apex, float bearing, float lengthYd, float widthYd, Vec2 p)
    {
        float const dx = p.x - apex.x;
        float const dy = p.y - apex.y;
        float const along = dx * std::cos(bearing) + dy * std::sin(bearing);
        float const across = -dx * std::sin(bearing) + dy * std::cos(bearing);
        float constexpr kEdge = 1e-3f;
        return along >= -kEdge && along <= lengthYd + kEdge && std::fabs(across) <= widthYd * 0.5f + kEdge;
    }

    // The floor a line light covers while its middle sweeps `arc`: the sector of the arc (opening = the sweep,
    // reaching the line's far corners) and the line at the arc's two ends (its width beyond the sector's edges). A
    // still arc (sweep 0) is the line alone (the sector's opening 0: no sector).
    struct LineSweep
    {
        LightSector sector;         // angleDeg 0: none
        float reachYd = 0.f;        // the sector's length
        float startBearing = 0.f;   // the line at the arc's start
        float endBearing = 0.f;     // the line at the arc's end
    };

    inline LineSweep LineSweptZones(LightArc const& arc, float lengthYd, float widthYd)
    {
        LineSweep w;
        w.sector = SweptSector(arc, 0.f);
        w.reachYd = std::hypot(std::max(0.f, lengthYd), std::max(0.f, widthYd) * 0.5f);
        w.startBearing = BeamClock::Wrap(arc.from);
        w.endBearing = BeamClock::Wrap(arc.from + arc.sweep);
        return w;
    }

    // Is `p` in a LineSweep's zones (the sector or either end line)? The look ahead's own rule, for the host test.
    inline bool InLineSweep(Vec2 apex, LineSweep const& w, float lengthYd, float widthYd, Vec2 p)
    {
        if (w.sector.angleDeg > 0.f && InLight(apex, w.sector.bearing, w.sector.angleDeg, w.reachYd, p))
            return true;
        return InLineLight(apex, w.startBearing, lengthYd, widthYd, p)
            || InLineLight(apex, w.endBearing, lengthYd, widthYd, p);
    }
}

#endif
