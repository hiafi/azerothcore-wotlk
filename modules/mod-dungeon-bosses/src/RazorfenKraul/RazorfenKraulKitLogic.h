/*
 * mod-dungeon-bosses, Razorfen Kraul: the pure half of the build's shared patterns (handoff section 3.11, "Shared
 * patterns"; WC RETRO proposal 4 B), host-tested by tests/razorfen_kraul_kit_test.cpp. The engine half is
 * RazorfenKraulKit.h (LaneCharge, Walker, CleanSpot, SummonSet). Owned by WP-S0 until it reports, then by the
 * orchestrator (a WP asks for a change in its report).
 *
 *   H2 lane charge     LanePlanFrom (the LineStrike path cut at the navmesh raycast, W24), LaneReaches (lane >= dist
 *                      - 1), FirstReaching (the aim pick: the first candidate whose lane reaches, else the fallback),
 *                      LaneRunMs and ChargeClock (a charge that does not arrive is finished by a teleport, logged),
 *                      LaneFloorSearchZ and LaneEndZ (the run ends on the floor at the lane's end; INT, D3 and D4)
 *   H3 walker          WalkClock: Walking, Arrived, TargetGone, Stuck (no progress for a window); WalkRate (yd/s and
 *                      a slow as the engine's MOVE_RUN rate)
 *   CleanSpot (W23)    CleanFilter: one cover filter per boss (circles and lanes, a margin, the room), RingCandidates
 *                      and NearestClean for park, claim and recovery picks
 *   SummonSet (W15)    GuidSetCore: add, remove, TakeAll (a swap into a local first: a despawn callback that removes
 *                      from the set never touches the container being walked)
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_KIT_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_KIT_LOGIC_H

#include "DungeonKitArena.h"
#include "DungeonKitLogic.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace RazorfenKraulKit
{
    using DungeonKit::Arena;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // H2: lane charge and daze (Aggem's boars, Ramtusk's Reclaim charge, Agathelos's Gore lunge; rule 91, W24, W25)
    // ----------------------------------------------------------------------------------------------------------------

    // W24: a lane reaches its aim when it runs at least to 1 yd short of it.
    float constexpr kLaneReachSlackYd = 1.f;
    float constexpr kLaneMinYd = 3.f;           // shorter lanes are refused (nothing to draw or run)

    constexpr bool LaneReaches(float aimDist, float laneLength)
    {
        return laneLength >= aimDist - kLaneReachSlackYd;
    }

    struct LanePlan
    {
        Vec2 from;
        Vec2 end;
        float bearing = 0.f;
        float length = 0.f;     // from -> end, after the room clip and the raycast cut
        float aimDist = 0.f;    // from -> the aim
        bool clipped = false;   // a wall (the room or the navmesh) stopped it short of aim + overrun
        bool reaches = false;   // LaneReaches(aimDist, length)
        bool valid = false;     // length >= kLaneMinYd
        float endZ = 0.f;       // the floor at `end` (LaneEndZ); read only when hasEndZ
        bool hasEndZ = false;   // set by the engine's LaneCharge::Plan; a plan without it runs at the mover's z
    };

    // D3, D4 (INT): the run ends on the floor at the lane's end, not at the mover's height (rooms on a slope: Aggem's
    // spans z 68-76, Ramtusk's east half falls away). The floor is searched from the higher of the mover and the aim
    // (a lane run uphill toward its aim); a floor more than kLaneFloorMaxStepYd off the mover's z (a ledge, a floor
    // above or below the room's) or none found keeps the mover's z.
    float constexpr kLaneFloorMaxStepYd = 10.f;

    constexpr float LaneFloorSearchZ(float moverZ, float aimZ)
    {
        return moverZ > aimZ ? moverZ : aimZ;
    }

    inline float LaneEndZ(float moverZ, std::optional<float> floorZ, float maxStepYd = kLaneFloorMaxStepYd)
    {
        if (!floorZ || std::fabs(*floorZ - moverZ) > maxStepYd)
            return moverZ;
        return *floorZ;
    }

    // R-1-A m2: one downward search from the higher of the mover and the aim (the map height query looks only a few
    // yd above its origin) misses ground more than about 5 yd above both, the end of a 40 yd overrun up a slope. The
    // engine searches from each of these origins, lowest first: that z, then kLaneFloorMaxStepYd / 2 and
    // kLaneFloorMaxStepYd above it.
    std::size_t constexpr kLaneFloorSearches = 3;

    inline std::array<float, kLaneFloorSearches> LaneFloorSearchZs(float moverZ, float aimZ)
    {
        float const base = LaneFloorSearchZ(moverZ, aimZ);
        return { base, base + kLaneFloorMaxStepYd / 2.f, base + kLaneFloorMaxStepYd };
    }

    // The z the slope from the mover to the aim gives at the lane's end (`length` from the mover; the aim at
    // `aimDist`), held within kLaneFloorMaxStepYd of the mover. A flat or very short aim: the aim's z.
    inline float LaneExpectedEndZ(float moverZ, float aimZ, float aimDist, float length)
    {
        float const z = aimDist < 0.5f ? aimZ : moverZ + (aimZ - moverZ) * (length / aimDist);
        return std::clamp(z, moverZ - kLaneFloorMaxStepYd, moverZ + kLaneFloorMaxStepYd);
    }

    // Of the floors the searches found, the one nearest `expectedZ` within the mover's step band (LaneEndZ's rule);
    // none: the mover's z.
    inline float LaneEndZPick(float moverZ, float expectedZ,
        std::array<std::optional<float>, kLaneFloorSearches> const& floors, float maxStepYd = kLaneFloorMaxStepYd)
    {
        std::optional<float> best;
        for (std::optional<float> const& f : floors)
        {
            if (!f || std::fabs(*f - moverZ) > maxStepYd)
                continue;
            if (!best || std::fabs(*f - expectedZ) < std::fabs(*best - expectedZ))
                best = f;
        }
        return LaneEndZ(moverZ, best, maxStepYd);
    }

    // R-1-A m2: the drawn lane sits at the mover's z, and the registry's default band (6 yd) misses a player on the
    // slope above or below it. The band covers the run's rise or fall plus kLaneZSlackYd, never under the default.
    float constexpr kLaneDefaultZBandYd = 6.f;     // BossMechanics::kDefaultZToleranceYd (MechanicSearch.h)
    float constexpr kLaneZSlackYd = 3.f;

    inline float LaneZTolerance(float z, float endZ)
    {
        return std::max(kLaneDefaultZBandYd, std::fabs(endZ - z) + kLaneZSlackYd);
    }

    // The lane from `from` through `aim`, `overrun` past it, clipped to `room` (nullptr: none) with `inset`, then cut
    // at `rayYd` (the navmesh raycast's free distance along the bearing, Unit::GetFirstCollisionPosition; a negative
    // value: no raycast) less `inset`.
    inline LanePlan LanePlanFrom(Vec2 from, Vec2 aim, float overrun, float fallbackFacing, Arena const* room, float z,
        float rayYd, float inset = 0.5f)
    {
        DungeonKit::LinePath const path = DungeonKit::LineStrikePath(from, aim, overrun, fallbackFacing, room, z,
            inset);
        LanePlan plan;
        plan.from = path.from;
        plan.bearing = path.facing;
        plan.length = path.length;
        plan.clipped = path.clipped;
        plan.aimDist = DungeonKit::Distance(from, aim);
        if (rayYd >= 0.f)
        {
            float const free = std::max(0.f, rayYd - inset);
            if (free < plan.length)
            {
                plan.length = free;
                plan.clipped = true;
            }
        }
        plan.end = DungeonKit::Advance(plan.from, plan.bearing, plan.length);
        plan.reaches = LaneReaches(plan.aimDist, plan.length);
        plan.valid = plan.length >= kLaneMinYd;
        return plan;
    }

    // The aim pick (W24): the first candidate (in the caller's order: shuffled for a random pick, farthest first for
    // a far pick) whose lane is valid and reaches; else the first valid one (`reached` false: the fallback, logged by
    // the caller); nullopt when no lane is valid.
    struct LaneAim
    {
        std::size_t index = 0;
        bool reached = false;
    };

    inline std::optional<LaneAim> FirstReaching(std::vector<LanePlan> const& plans)
    {
        std::optional<LaneAim> fallback;
        for (std::size_t i = 0; i < plans.size(); ++i)
        {
            if (!plans[i].valid)
                continue;
            if (plans[i].reaches)
                return LaneAim{ i, true };
            if (!fallback)
                fallback = LaneAim{ i, false };
        }
        return fallback;
    }

    // The run's time at `speed` yd/s (MoveCharge), rounded up.
    inline std::uint32_t LaneRunMs(float length, float speed)
    {
        if (speed <= 0.f || length <= 0.f)
            return 0;
        return static_cast<std::uint32_t>(std::ceil(length / speed * 1000.f));
    }

    enum class ChargeStep : std::uint8_t
    {
        Idle,       // no charge
        Running,
        Arrived,    // the point move ended (MovementInform)
        TimedOut,   // no arrival within run + slack: finish by a teleport to the lane's end (LESSONS A.2 #11)
    };

    // The charge's clock: Start at the launch, Arrive from MovementInform, Update every tick. Arrived and TimedOut are
    // returned once, then Idle.
    class ChargeClock
    {
    public:
        void Start(std::uint32_t runMs, std::uint32_t slackMs)
        {
            _running = true;
            _arrived = false;
            _leftMs = runMs + slackMs;
        }

        void Arrive()
        {
            if (_running)
                _arrived = true;
        }

        void Stop()
        {
            _running = false;
            _arrived = false;
            _leftMs = 0;
        }

        bool Running() const { return _running; }

        ChargeStep Update(std::uint32_t diff)
        {
            if (!_running)
                return ChargeStep::Idle;
            if (_arrived)
            {
                Stop();
                return ChargeStep::Arrived;
            }
            if (_leftMs > diff)
            {
                _leftMs -= diff;
                return ChargeStep::Running;
            }
            Stop();
            return ChargeStep::TimedOut;
        }

    private:
        bool _running = false;
        bool _arrived = false;
        std::uint32_t _leftMs = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // H3: walker to a ground object (Charlga to her pools, the hard mode's Risen, the Clots)
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kPlayerRunYdPerSec = 7.f;

    // The MOVE_RUN rate for `ydPerSec` (a player runs 7), with a slow aura's modifier (negative percent, as
    // Unit::GetMaxNegativeAuraModifier(SPELL_AURA_MOD_DECREASE_SPEED) returns it) when slows count.
    inline float WalkRate(float ydPerSec, std::int32_t slowPct, bool honorSlows)
    {
        float rate = ydPerSec / kPlayerRunYdPerSec;
        if (honorSlows && slowPct < 0)
            rate *= std::max(0.f, 100.f + static_cast<float>(slowPct)) / 100.f;
        return rate;
    }

    enum class WalkStep : std::uint8_t
    {
        Idle,
        Walking,
        Arrived,        // within reach (2D)
        TargetGone,     // the object went (despawned, dead, off the map)
        Stuck,          // no progress of `minProgressYd` for `stuckMs`
    };

    struct WalkTuning
    {
        float reach = 2.f;
        std::uint32_t stuckMs = 4000;
        float minProgressYd = 1.f;
    };

    // Arrived, TargetGone and Stuck are returned once, then Idle until the next Start.
    class WalkClock
    {
    public:
        void Start(WalkTuning tuning, float dist)
        {
            _tuning = tuning;
            _active = true;
            _best = dist;
            _sinceProgressMs = 0;
        }

        void Stop() { _active = false; }
        bool Active() const { return _active; }

        WalkStep Update(std::uint32_t diff, bool targetValid, float dist)
        {
            if (!_active)
                return WalkStep::Idle;
            if (!targetValid)
            {
                _active = false;
                return WalkStep::TargetGone;
            }
            if (dist <= _tuning.reach)
            {
                _active = false;
                return WalkStep::Arrived;
            }
            if (dist <= _best - _tuning.minProgressYd)
            {
                _best = dist;
                _sinceProgressMs = 0;
                return WalkStep::Walking;
            }
            _sinceProgressMs += diff;
            if (_tuning.stuckMs && _sinceProgressMs >= _tuning.stuckMs)
            {
                _active = false;
                return WalkStep::Stuck;
            }
            return WalkStep::Walking;
        }

    private:
        WalkTuning _tuning;
        bool _active = false;
        float _best = 0.f;
        std::uint32_t _sinceProgressMs = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // CleanSpot (W23): one cover filter per boss, used by its park, claim and recovery picks
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kCleanMarginYd = 3.f;       // W23: +3 yd on each side of every hazard

    struct Hazard
    {
        enum class Kind : std::uint8_t
        {
            Circle,
            Lane,
        };

        Kind kind = Kind::Circle;
        Vec2 a;                 // the circle's center, the lane's start
        Vec2 b;                 // the lane's end
        float radius = 0.f;     // the circle's radius, the lane's half width
        std::uint32_t tag = 0;  // the owner's id (a pool, a lane), for Remove
    };

    class CleanFilter
    {
    public:
        explicit CleanFilter(float margin = kCleanMarginYd) : _margin(margin) { }

        void SetRoom(Arena room) { _room = std::move(room); _hasRoom = !_room.regions.empty(); }
        void ClearRoom() { _hasRoom = false; }
        void SetMargin(float margin) { _margin = margin; }
        float Margin() const { return _margin; }

        void AddCircle(Vec2 center, float radius, std::uint32_t tag = 0)
        {
            Hazard h;
            h.kind = Hazard::Kind::Circle;
            h.a = center;
            h.radius = radius;
            h.tag = tag;
            _hazards.push_back(h);
        }

        void AddLane(Vec2 from, Vec2 to, float width, std::uint32_t tag = 0)
        {
            Hazard h;
            h.kind = Hazard::Kind::Lane;
            h.a = from;
            h.b = to;
            h.radius = width / 2.f;
            h.tag = tag;
            _hazards.push_back(h);
        }

        // Removes every hazard with `tag` (0 never matches: untagged hazards go with Clear).
        std::size_t Remove(std::uint32_t tag)
        {
            if (!tag)
                return 0;
            std::size_t const before = _hazards.size();
            _hazards.erase(std::remove_if(_hazards.begin(), _hazards.end(),
                [tag](Hazard const& h) { return h.tag == tag; }), _hazards.end());
            return before - _hazards.size();
        }

        void Clear() { _hazards.clear(); }
        std::size_t Count() const { return _hazards.size(); }
        std::vector<Hazard> const& Hazards() const { return _hazards; }

        // Clear of every hazard by the margin (plus `bodyRadius`), and inside the room when one is set.
        bool Clean(Vec2 p, float z, float bodyRadius = 0.f) const
        {
            if (_hasRoom && !_room.Contains(p, z))
                return false;
            for (Hazard const& h : _hazards)
            {
                float const keep = h.radius + _margin + bodyRadius;
                float const d = h.kind == Hazard::Kind::Circle ? DungeonKit::Distance(p, h.a)
                    : DungeonKit::SegmentDistance(h.a, h.b, p);
                if (d < keep)
                    return false;
            }
            return true;
        }

    private:
        std::vector<Hazard> _hazards;
        Arena _room;
        bool _hasRoom = false;
        float _margin;
    };

    // `count` points on a circle of `radius` around `center`, the first at `startAngle` (radians; pass a random one
    // for a uniform pick), evenly spaced.
    inline std::vector<Vec2> RingCandidates(Vec2 center, float radius, std::uint32_t count, float startAngle)
    {
        std::vector<Vec2> out;
        if (!count)
            return out;
        out.reserve(count);
        float const step = DungeonKit::kTwoPi / static_cast<float>(count);
        for (std::uint32_t i = 0; i < count; ++i)
            out.push_back(DungeonKit::Advance(center, startAngle + step * static_cast<float>(i), radius));
        return out;
    }

    // Rings of `count` points at `step`, 2 x `step` ... up to `maxRadius` around `center` (the center first): the
    // candidate order of a "nearest clean spot" search.
    inline std::vector<Vec2> SpiralCandidates(Vec2 center, float maxRadius, float step, std::uint32_t count,
        float startAngle)
    {
        std::vector<Vec2> out{ center };
        if (step <= 0.f)
            return out;
        for (float r = step; r <= maxRadius + 0.001f; r += step)
        {
            std::vector<Vec2> ring = RingCandidates(center, r, count, startAngle);
            out.insert(out.end(), ring.begin(), ring.end());
        }
        return out;
    }

    // The clean candidate nearest to `from` (ties: the earlier one), or nullopt.
    inline std::optional<Vec2> NearestClean(CleanFilter const& filter, Vec2 from, std::vector<Vec2> const& candidates,
        float z, float bodyRadius = 0.f)
    {
        std::optional<Vec2> best;
        float bestDist = 0.f;
        for (Vec2 const& c : candidates)
        {
            if (!filter.Clean(c, z, bodyRadius))
                continue;
            float const d = DungeonKit::Distance(from, c);
            if (!best || d < bestDist)
            {
                best = c;
                bestDist = d;
            }
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SummonSet (W15): the raw ids of a boss's tracked summons
    // ----------------------------------------------------------------------------------------------------------------
    class GuidSetCore
    {
    public:
        bool Add(std::uint64_t id)
        {
            if (!id || Contains(id))
                return false;
            _ids.push_back(id);
            return true;
        }

        bool Remove(std::uint64_t id)
        {
            auto const it = std::find(_ids.begin(), _ids.end(), id);
            if (it == _ids.end())
                return false;
            _ids.erase(it);
            return true;
        }

        bool Contains(std::uint64_t id) const
        {
            return std::find(_ids.begin(), _ids.end(), id) != _ids.end();
        }

        std::size_t Size() const { return _ids.size(); }
        bool Empty() const { return _ids.empty(); }
        std::vector<std::uint64_t> const& Ids() const { return _ids; }

        // W15: the ids move into the returned local; the set is empty before any despawn runs.
        std::vector<std::uint64_t> TakeAll()
        {
            std::vector<std::uint64_t> out;
            out.swap(_ids);
            return out;
        }

    private:
        std::vector<std::uint64_t> _ids;    // in add order
    };
}

#endif
