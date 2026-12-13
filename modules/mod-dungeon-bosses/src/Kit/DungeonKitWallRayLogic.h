/*
 * mod-dungeon-bosses, the shared dungeon kit: the pure half of the two-way wall ray (Razorfen Downs KT-RFD, F29:
 * Tuten'kash's strands "wall to wall through a random player's spot", Amnennar's ramp storms drifting wall to wall).
 * The engine half (two navmesh raycasts) is DungeonKit::WallRay in DungeonKitRoamers.h. No engine headers; host-tested
 * by tests/kit_roamers_test.cpp.
 *
 * A chord through a point: from `through`, one reach along `bearing` (the front end, b) and one along `bearing + pi`
 * (the back end, a). Each reach is the least of `maxYd`, the mesh hit on that side and the room's edge on that side
 * (a polygon clip: an Arena region holding `through`), less `inset`. A room that does not hold `through` refuses the
 * chord.
 *
 *   WallChordFrom      one chord from the two reaches
 *   ChordBearings      `count` bearings spread over a half turn from `start` (a chord at b and at b + pi is the same)
 *   PickChord          the first chord at least `wantYd` long, else the longest valid one
 *   ChordsMeet         where two chords cross (both segments), if they do
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_WALL_RAY_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_WALL_RAY_LOGIC_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace DungeonKit
{
    struct WallChord
    {
        bool valid = false;
        Vec2 through;
        float bearing = 0.f;        // a -> b
        Vec2 a;                     // the back end (bearing + pi)
        Vec2 b;                     // the front end (bearing)
        float aZ = 0.f;             // the ends' heights (the engine half fills them from the raycasts; else z)
        float bZ = 0.f;
        float backYd = 0.f;         // through -> a
        float frontYd = 0.f;        // through -> b
        float Length() const { return backYd + frontYd; }
    };

    // One side's reach: the least of maxYd, the mesh hit and the room edge (nullopt: no limit from it), less inset,
    // never below 0.
    inline float WallReach(float maxYd, std::optional<float> meshHitYd, std::optional<float> roomEdgeYd, float inset)
    {
        float reach = std::max(0.f, maxYd);
        if (meshHitYd)
            reach = std::min(reach, std::max(0.f, *meshHitYd));
        if (roomEdgeYd)
            reach = std::min(reach, std::max(0.f, *roomEdgeYd));
        return std::max(0.f, reach - std::max(0.f, inset));
    }

    // The chord through `through` (height `z`) along `bearing`: `frontHitYd` / `backHitYd` are the mesh hits on each
    // side (nullopt: nothing within maxYd). `room` (optional) clips both sides at its edge; it must hold `through`.
    // Valid when the chord is at least `minLengthYd` long (and longer than 0).
    inline WallChord WallChordFrom(Vec2 through, float z, float bearing, std::optional<float> frontHitYd,
        std::optional<float> backHitYd, Arena const* room, float maxYd, float inset = 0.f, float minLengthYd = 0.f)
    {
        WallChord c;
        c.through = through;
        c.bearing = bearing;
        c.aZ = z;
        c.bZ = z;
        std::optional<float> roomFront;
        std::optional<float> roomBack;
        if (room && !room->Empty())
        {
            ArenaRegion const* region = room->RegionAt(through, z);
            if (!region)
                return c;
            roomFront = region->RayToEdge(through, bearing);
            roomBack = region->RayToEdge(through, bearing + kPi);
            // A region that holds `through` always has an edge both ways; a ray that meets none is a degenerate
            // region: treat that side as closed.
            if (!roomFront)
                roomFront = 0.f;
            if (!roomBack)
                roomBack = 0.f;
        }
        c.frontYd = WallReach(maxYd, frontHitYd, roomFront, inset);
        c.backYd = WallReach(maxYd, backHitYd, roomBack, inset);
        c.b = Advance(through, bearing, c.frontYd);
        c.a = Advance(through, bearing + kPi, c.backYd);
        c.valid = c.Length() > 0.f && c.Length() >= minLengthYd;
        return c;
    }

    // `count` bearings over a half turn from `start` (radians): start, start + pi / count, ...
    inline std::vector<float> ChordBearings(float start, std::uint32_t count)
    {
        std::vector<float> out;
        count = std::max<std::uint32_t>(count, 1);
        out.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i)
            out.push_back(start + kPi * static_cast<float>(i) / static_cast<float>(count));
        return out;
    }

    // The first valid chord at least `wantYd` long (the caller's order: a random start bearing first); else the
    // longest valid one; nullopt when none is valid.
    inline std::optional<std::size_t> PickChord(std::vector<WallChord> const& chords, float wantYd)
    {
        std::optional<std::size_t> longest;
        for (std::size_t i = 0; i < chords.size(); ++i)
        {
            if (!chords[i].valid)
                continue;
            if (chords[i].Length() >= wantYd)
                return i;
            if (!longest || chords[i].Length() > chords[*longest].Length())
                longest = i;
        }
        return longest;
    }

    // Where segments a1-b1 and a2-b2 cross; nullopt when they do not (parallel ones never do).
    inline std::optional<Vec2> SegmentsMeet(Vec2 a1, Vec2 b1, Vec2 a2, Vec2 b2)
    {
        float const rx = b1.x - a1.x;
        float const ry = b1.y - a1.y;
        float const sx = b2.x - a2.x;
        float const sy = b2.y - a2.y;
        float const denom = rx * sy - ry * sx;
        if (std::fabs(denom) < 1e-6f)
            return std::nullopt;
        float const qx = a2.x - a1.x;
        float const qy = a2.y - a1.y;
        float const t = (qx * sy - qy * sx) / denom;
        float const u = (qx * ry - qy * rx) / denom;
        if (t < 0.f || t > 1.f || u < 0.f || u > 1.f)
            return std::nullopt;
        return Vec2{ a1.x + t * rx, a1.y + t * ry };
    }

    inline std::optional<Vec2> ChordsMeet(WallChord const& one, WallChord const& two)
    {
        if (!one.valid || !two.valid)
            return std::nullopt;
        return SegmentsMeet(one.a, one.b, two.a, two.b);
    }
}

#endif
