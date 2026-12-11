/*
 * mod-dungeon-bosses, Blackfathom Deeps: the pure half of the build's own shared patterns (handoff section 3.2 "Shared
 * helpers", section 3.11 P2 and P5), host-tested by tests/blackfathom_deeps_shared_test.cpp. The engine half is
 * BlackfathomDeepsShared.h. Owned by WP-S0 until it reports, then by the orchestrator (a WP asks for a change in its
 * report). (The handoff names this home `BlackfathomDeepsKit`; the S0 brief leaves that name to KT-BFD, so S0's
 * helpers live in BlackfathomDeepsShared*.)
 *
 *   P2 water box and fling   WaterBox: a region (a polygon or a circle) with the water's surface and floor; InWater
 *                            (a body under the surface by `underYd`, above the floor, inside the region). DwellClock:
 *                            the time a body has spent in the water without a break longer than `graceMs` (a bob to
 *                            the surface does not restart it). PickDrySpot: the landing of a fling from a list of
 *                            mesh-validated dry spots (each WP measures its own and lists them in its Logic header):
 *                            the nearest one inside [minYd, maxYd] of the start that keeps `spacingYd` from every
 *                            landing already taken, ties to the lower index; none (std::nullopt) when nothing fits.
 *   P5 age ladder            AgeLadder: a wave's adds in the order they were born (born time, then insertion), so the
 *                            bots kill the oldest first; Priorities gives each its target priority (oldest highest,
 *                            down by `step`, never under `floor`), which the engine half writes into the boss's
 *                            descriptor (TargetEntry::ForUnit) through Mechanic::EditDescriptor.
 *
 * CleanSpot (W23) and SummonSet (W15) are not copied here: they are the shared kit's (src/Kit/DungeonKitLanes.h and
 * DungeonKitLaneLogic.h, promoted by KT-BFD F80); BlackfathomDeepsShared.h adds the slot's room to CleanSpot.
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_SHARED_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_SHARED_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "DungeonKitArena.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace BlackfathomDeepsShared
{
    using BlackfathomDeepsRework::Point3;
    using DungeonKit::ArenaRegion;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // P2: the water box
    // ----------------------------------------------------------------------------------------------------------------
    struct WaterBox
    {
        ArenaRegion region;         // the plane footprint; its z band is not read (surfaceZ and floorZ are)
        float surfaceZ = 0.f;       // the water's surface
        float floorZ = 0.f;         // the floor under the water (a body at or under floorZ - floorSlackYd is out)
        float underYd = 0.5f;       // a body counts once its feet are this far under the surface
        float floorSlackYd = 2.f;

        static WaterBox Polygon(std::vector<Vec2> points, float surfaceZ, float floorZ, float underYd = 0.5f)
        {
            WaterBox w;
            w.region = ArenaRegion::Polygon(std::move(points), floorZ, surfaceZ);
            w.surfaceZ = surfaceZ;
            w.floorZ = floorZ;
            w.underYd = underYd;
            return w;
        }

        static WaterBox Circle(Vec2 center, float radius, float surfaceZ, float floorZ, float underYd = 0.5f)
        {
            WaterBox w;
            w.region = ArenaRegion::Circle(center, radius, floorZ, surfaceZ);
            w.surfaceZ = surfaceZ;
            w.floorZ = floorZ;
            w.underYd = underYd;
            return w;
        }
    };

    inline bool InWater(WaterBox const& box, float x, float y, float z)
    {
        return z <= box.surfaceZ - box.underYd && z > box.floorZ - box.floorSlackYd
            && box.region.ContainsPlane(Vec2{ x, y });
    }

    // The time one body has spent in the water: Tick adds `diffMs` while in the water; out of it the run survives
    // `graceMs` (a bob to the surface, a hop) and then restarts.
    class DwellClock
    {
    public:
        explicit DwellClock(std::uint32_t graceMs = 1000) : _graceMs(graceMs) { }

        std::uint32_t Tick(bool inWater, std::uint32_t diffMs)
        {
            if (inWater)
            {
                _dwellMs += diffMs;
                _outMs = 0;
            }
            else if (_dwellMs)
            {
                _outMs += diffMs;
                if (_outMs > _graceMs)
                    Reset();
            }
            return _dwellMs;
        }

        void Reset()
        {
            _dwellMs = 0;
            _outMs = 0;
        }

        std::uint32_t DwellMs() const { return _dwellMs; }

    private:
        std::uint32_t _graceMs;
        std::uint32_t _dwellMs = 0;
        std::uint32_t _outMs = 0;
    };

    // A dwell clock per body (raw guid): the engine's WaterBoxWatch keeps one of these.
    class DwellLedger
    {
    public:
        explicit DwellLedger(std::uint32_t graceMs = 1000) : _graceMs(graceMs) { }

        std::uint32_t Tick(std::uint64_t guid, bool inWater, std::uint32_t diffMs)
        {
            auto it = _clocks.find(guid);
            if (it == _clocks.end())
            {
                if (!inWater)
                    return 0;
                it = _clocks.emplace(guid, DwellClock(_graceMs)).first;
            }
            std::uint32_t const dwell = it->second.Tick(inWater, diffMs);
            if (!dwell)
                _clocks.erase(it);
            return dwell;
        }

        std::uint32_t DwellMs(std::uint64_t guid) const
        {
            auto const it = _clocks.find(guid);
            return it == _clocks.end() ? 0 : it->second.DwellMs();
        }

        void Reset(std::uint64_t guid) { _clocks.erase(guid); }
        void Clear() { _clocks.clear(); }
        std::size_t Size() const { return _clocks.size(); }

    private:
        std::uint32_t _graceMs;
        std::unordered_map<std::uint64_t, DwellClock> _clocks;
    };

    inline float Dist2D(Point3 const& a, Point3 const& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    // The landing of a fling (see the header). `taken` holds the landings already handed out this throw.
    inline std::optional<std::size_t> PickDrySpotIndex(std::vector<Point3> const& drySpots, Point3 const& from,
        float minYd, float maxYd, std::vector<Point3> const& taken = {}, float spacingYd = 0.f)
    {
        std::optional<std::size_t> best;
        float bestDist = 0.f;
        for (std::size_t i = 0; i < drySpots.size(); ++i)
        {
            Point3 const& spot = drySpots[i];
            float const d = Dist2D(from, spot);
            if (d < minYd || d > maxYd)
                continue;
            bool const crowded = std::any_of(taken.begin(), taken.end(),
                [&spot, spacingYd](Point3 const& t) { return Dist2D(spot, t) < spacingYd; });
            if (crowded)
                continue;
            if (!best || d < bestDist)
            {
                best = i;
                bestDist = d;
            }
        }
        return best;
    }

    inline std::optional<Point3> PickDrySpot(std::vector<Point3> const& drySpots, Point3 const& from, float minYd,
        float maxYd, std::vector<Point3> const& taken = {}, float spacingYd = 0.f)
    {
        std::optional<std::size_t> const i = PickDrySpotIndex(drySpots, from, minYd, maxYd, taken, spacingYd);
        if (!i)
            return std::nullopt;
        return drySpots[*i];
    }

    // The jump's flight for a fling of `distYd` at the horizontal speed `speedXY` (ms, at least 1).
    inline std::uint32_t FlingFlightMs(float distYd, float speedXY)
    {
        if (speedXY <= 0.f)
            return 1;
        return std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::ceil(distYd / speedXY * 1000.f)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // P5: the age ladder
    // ----------------------------------------------------------------------------------------------------------------
    class AgeLadder
    {
    public:
        // False when the guid is already on the ladder (its age is kept).
        bool Add(std::uint64_t guid, std::uint32_t bornMs)
        {
            if (Contains(guid))
                return false;
            _rungs.push_back({ guid, bornMs, _next++ });
            return true;
        }

        bool Remove(std::uint64_t guid)
        {
            auto const it = std::find_if(_rungs.begin(), _rungs.end(),
                [guid](Rung const& r) { return r.guid == guid; });
            if (it == _rungs.end())
                return false;
            _rungs.erase(it);
            return true;
        }

        bool Contains(std::uint64_t guid) const
        {
            return std::any_of(_rungs.begin(), _rungs.end(), [guid](Rung const& r) { return r.guid == guid; });
        }

        void Clear()
        {
            _rungs.clear();
            _next = 0;
        }

        std::size_t Size() const { return _rungs.size(); }
        bool Empty() const { return _rungs.empty(); }

        // Oldest first: the born time, then the order of Add.
        std::vector<std::uint64_t> Order() const
        {
            std::vector<Rung> sorted = _rungs;
            std::sort(sorted.begin(), sorted.end(), [](Rung const& a, Rung const& b)
            {
                return a.bornMs != b.bornMs ? a.bornMs < b.bornMs : a.seq < b.seq;
            });
            std::vector<std::uint64_t> out;
            out.reserve(sorted.size());
            for (Rung const& r : sorted)
                out.push_back(r.guid);
            return out;
        }

        std::optional<std::uint64_t> Oldest() const
        {
            std::vector<std::uint64_t> const order = Order();
            if (order.empty())
                return std::nullopt;
            return order.front();
        }

        // (guid, priority) oldest first: `top` for the oldest, then `step` less a rung, never under `floor`.
        std::vector<std::pair<std::uint64_t, std::int8_t>> Priorities(std::int8_t top, std::int8_t step = 1,
            std::int8_t floor = 1) const
        {
            std::vector<std::pair<std::uint64_t, std::int8_t>> out;
            int priority = top;
            for (std::uint64_t const guid : Order())
            {
                out.emplace_back(guid, static_cast<std::int8_t>(std::max<int>(priority, floor)));
                priority -= step;
            }
            return out;
        }

    private:
        struct Rung
        {
            std::uint64_t guid;
            std::uint32_t bornMs;
            std::uint32_t seq;
        };

        std::vector<Rung> _rungs;
        std::uint32_t _next = 0;
    };
}

#endif
