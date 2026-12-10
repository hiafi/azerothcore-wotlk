/*
 * mod-dungeon-bosses, the shared dungeon kit (Razorfen Kraul KT-RFK H1, .agents/plans/razorfen-kraul-build/
 * razorfen-kraul-build.HANDOFF.md section 3.11, rule 85): the pure patch-field queries behind PuddleField's
 * Neighbors, Chain, Touching and Grow (no engine headers; host-tested by tests/kit_fields_test.cpp).
 *
 *   PatchShape / PatchPose   a registry shape and its pose without the engine (mod-boss-mechanics' MechanicGeometry.h
 *                            Shape and Geo::Pose, field for field; kit_fields_test checks the parity when the module
 *                            sits beside this one)
 *   ShapeTouchesDisk         does any point of a posed shape fall inside a round patch? (a Belch cone crossing a
 *                            slick, a Purity flare touching a stain)
 *   PuddleNeighbors          the live puddles whose centers sit within `yd` of one puddle's center, same floor (the
 *                            heroic slick chain: touch = centers within 10 yd)
 *   PuddleChain              every puddle linked to one by neighbor steps, the puddle itself first (a lit slick
 *                            lights its whole chain)
 *   PuddlesTouching          the live puddles a posed shape touches
 *   PuddleGrownRadius        a radius after a growth step with an optional cap (Festering Ground: +1 yd per 10 s)
 *
 * "Live" is not expired; `armedOnly` leaves out the puddles still arming (by default they count: they lie on the
 * floor). Same floor: |dz| within the set's z band (neighbors) or the shape's zTolerance (touching). Ids come back in
 * the set's add order (the chain: breadth first from the start). Names: these take kit types, so argument-dependent
 * lookup offers them to any call with kit types; a dungeon helper must not reuse these names with other parameters.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_FIELDS_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_FIELDS_LOGIC_H

#include "DungeonKitFloor.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <vector>

namespace DungeonKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // Shapes without the engine
    // ----------------------------------------------------------------------------------------------------------------

    enum class PatchShapeType : std::uint8_t
    {
        Circle,
        Donut,
        Cone,
        Line
    };

    // MechanicGeometry.h Shape, field for field (sizes in yd, angles in degrees).
    struct PatchShape
    {
        PatchShapeType type = PatchShapeType::Circle;
        float radius = 0.f;                 // Circle: radius; Donut: outer radius
        float inner = 0.f;                  // Donut: inner radius (exclusive)
        float length = 0.f;                 // Cone, Line
        float angleDeg = 0.f;               // Cone: full opening angle
        float width = 0.f;                  // Line: full width
        float excludeStart = 0.f;           // Line: the first excludeStart yd from the source are safe
        float facingOffsetDeg = 0.f;        // Cone, Line: 180 = rear cone / backwards line
        float zTolerance = 6.f;             // |dz| allowed

        static PatchShape Circle(float r)
        {
            PatchShape s;
            s.radius = r;
            return s;
        }

        static PatchShape Donut(float innerRadius, float outerRadius)
        {
            PatchShape s;
            s.type = PatchShapeType::Donut;
            s.inner = innerRadius;
            s.radius = outerRadius;
            return s;
        }

        static PatchShape Cone(float angle, float len)
        {
            PatchShape s;
            s.type = PatchShapeType::Cone;
            s.angleDeg = angle;
            s.length = len;
            return s;
        }

        static PatchShape Line(float len, float w)
        {
            PatchShape s;
            s.type = PatchShapeType::Line;
            s.length = len;
            s.width = w;
            return s;
        }
    };

    // The shape's anchor: position and facing (radians, 0 = +x, counter-clockwise), as Geo::Pose.
    struct PatchPose
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        float o = 0.f;
    };

    namespace FieldsDetail
    {
        float constexpr kEdgeEpsilon = 1e-3f;      // MechanicGeometry.h's inclusive-edge slack

        inline float DegToRad(float deg)
        {
            return deg * kPi / 180.f;
        }
    }

    // Does any point of `shape` posed at `pose` lie inside the disk of `radius` around `center` (z: the disk's floor)?
    // Edges count. A radius of 0 asks whether the shape contains the center, exactly MechanicGeometry.h's Contains.
    inline bool ShapeTouchesDisk(PatchShape const& shape, PatchPose const& pose, Vec2 center, float z, float radius)
    {
        if (std::fabs(z - pose.z) > shape.zTolerance + FieldsDetail::kEdgeEpsilon)
            return false;
        float const r = std::max(0.f, radius) + FieldsDetail::kEdgeEpsilon;
        float const dx = center.x - pose.x;
        float const dy = center.y - pose.y;
        float const d = std::hypot(dx, dy);
        switch (shape.type)
        {
            case PatchShapeType::Circle:
                return d <= shape.radius + r;
            case PatchShapeType::Donut:
                // Inside the outer edge's reach and not wholly inside the hole (the inner edge is exclusive).
                return d <= shape.radius + r && d + std::max(0.f, radius) > shape.inner;
            case PatchShapeType::Cone:
            {
                if (d > shape.length + r)
                    return false;
                if (d <= r || shape.angleDeg >= 360.f)
                    return true;     // the apex is in the disk, or a full circle
                float const facing = pose.o + FieldsDetail::DegToRad(shape.facingOffsetDeg);
                float const half = FieldsDetail::DegToRad(shape.angleDeg) * 0.5f;
                float const delta = std::fabs(std::remainder(std::atan2(dy, dx) - facing, 2.f * kPi));
                if (delta <= half + 1e-4f)
                    return true;     // within the opening: the nearest point is on the ray, at most (d - length) away
                // Outside the opening: the nearest point of the sector is on one of its two edges.
                Vec2 const apex{ pose.x, pose.y };
                for (float const side : { facing - half, facing + half })
                {
                    Vec2 const end{ pose.x + std::cos(side) * shape.length, pose.y + std::sin(side) * shape.length };
                    if (SegmentDistance(apex, end, center) <= r)
                        return true;
                }
                return false;
            }
            case PatchShapeType::Line:
            {
                float const f = pose.o + FieldsDetail::DegToRad(shape.facingOffsetDeg);
                float const ux = std::cos(f);
                float const uy = std::sin(f);
                float const along = dx * ux + dy * uy;
                float const across = -dx * uy + dy * ux;
                float const from = shape.excludeStart;
                if (from > shape.length)
                    return false;
                float const ax = std::clamp(along, from, shape.length);
                float const ay = std::clamp(across, -shape.width * 0.5f, shape.width * 0.5f);
                return std::hypot(along - ax, across - ay) <= r;
            }
        }
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Queries on a PuddleSet
    // ----------------------------------------------------------------------------------------------------------------

    namespace FieldsDetail
    {
        inline bool Counts(Puddle const& p, std::uint64_t now, bool armedOnly)
        {
            return !p.Expired(now) && (!armedOnly || p.Armed(now));
        }
    }

    // The live puddles other than `id` whose centers lie within `yd` of puddle `id`'s center, on its floor (|dz| within
    // the set's z band), in add order. Empty when `id` is gone or expired.
    inline std::vector<std::uint32_t> PuddleNeighbors(PuddleSet const& set, std::uint64_t now, std::uint32_t id,
        float yd, bool armedOnly = false)
    {
        std::vector<std::uint32_t> out;
        Puddle const* from = set.Find(id);
        if (!from || from->Expired(now))
            return out;
        for (Puddle const& p : set.All())
            if (p.id != id && FieldsDetail::Counts(p, now, armedOnly) && std::fabs(p.z - from->z) <= set.ZBand()
                && Distance(p.center, from->center) <= yd + FieldsDetail::kEdgeEpsilon)
                out.push_back(p.id);
        return out;
    }

    // Puddle `id` and every live puddle reached from it by neighbor steps of `yd` (centers), breadth first, `id` first.
    // Empty when `id` is gone or expired. A lone puddle is a chain of one.
    inline std::vector<std::uint32_t> PuddleChain(PuddleSet const& set, std::uint64_t now, std::uint32_t id, float yd,
        bool armedOnly = false)
    {
        std::vector<std::uint32_t> chain;
        Puddle const* from = set.Find(id);
        if (!from || from->Expired(now))
            return chain;
        chain.push_back(id);
        for (std::size_t next = 0; next < chain.size(); ++next)
            for (std::uint32_t const n : PuddleNeighbors(set, now, chain[next], yd, armedOnly))
                if (std::find(chain.begin(), chain.end(), n) == chain.end())
                    chain.push_back(n);
        return chain;
    }

    // The live puddles `shape` posed at `pose` touches (any shared point), in add order.
    inline std::vector<std::uint32_t> PuddlesTouching(PuddleSet const& set, std::uint64_t now, PatchShape const& shape,
        PatchPose const& pose, bool armedOnly = false)
    {
        std::vector<std::uint32_t> out;
        for (Puddle const& p : set.All())
            if (FieldsDetail::Counts(p, now, armedOnly) && ShapeTouchesDisk(shape, pose, p.center, p.z, p.radius))
                out.push_back(p.id);
        return out;
    }

    // `radius` grown by `deltaYd` (a negative delta shrinks), at most `capYd` when growing (0: no cap; a radius already
    // past the cap stays where it is). nullopt: the result is not above 0 (the caller removes the puddle instead).
    inline std::optional<float> PuddleGrownRadius(float radius, float deltaYd, float capYd = 0.f)
    {
        float next = radius + deltaYd;
        if (deltaYd > 0.f && capYd > 0.f)
            next = std::min(next, std::max(capYd, radius));
        if (next <= 0.f)
            return std::nullopt;
        return next;
    }
}

#endif
