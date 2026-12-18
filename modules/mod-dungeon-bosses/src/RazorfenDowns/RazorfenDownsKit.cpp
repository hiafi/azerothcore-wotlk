/*
 * mod-dungeon-bosses, Razorfen Downs: RazorfenDownsKit.h's engine half for P3 and P8 (WP-S0; handoff section 3.11;
 * P6's Feast moved to the shared kit, src/Kit/DungeonKitFeast.cpp, Maraudon KT-MAR). The pure half is
 * RazorfenDownsKitLogic.h; KT-RFD's climb has its own source. Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "RazorfenDownsKit.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "Unit.h"
#include <algorithm>
#include <utility>

namespace RazorfenDownsKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // P3
    // ----------------------------------------------------------------------------------------------------------------
    void AvoidUnits(CarriedDropSpec& spec, std::vector<Unit*> const& units, float radiusYd)
    {
        for (Unit* unit : units)
            if (unit && unit->IsInWorld() && unit->IsAlive())
                spec.avoid.push_back({ unit->GetPosition(), radiusYd, 0 });
    }

    void AvoidPoints(CarriedDropSpec& spec, std::vector<Position> const& points, float radiusYd)
    {
        for (Position const& p : points)
            spec.avoid.push_back({ p, radiusYd, 0 });
    }

    void PreferPoints(CarriedDropSpec& spec, std::vector<Position> const& points, float radiusYd, uint32 enterable)
    {
        for (Position const& p : points)
            spec.prefer.push_back({ p, radiusYd, enterable });
    }

    BossMechanics::DropSpotRule DropRule(CarriedDropSpec const& spec)
    {
        BossMechanics::DropSpotRule rule;
        if (spec.room && !spec.room->regions.empty())
        {
            DungeonKit::ArenaRegion const& region = spec.room->regions.front();
            if (region.kind == DungeonKit::ArenaRegion::Kind::Circle)
                rule.Room(Position(region.center.x, region.center.y, 0.f), region.radius);
            else
            {
                std::vector<Position> polygon;
                polygon.reserve(region.polygon.size());
                for (DungeonKit::Vec2 const& p : region.polygon)
                    polygon.emplace_back(p.x, p.y, 0.f);
                rule.Room(std::move(polygon));
            }
        }
        if (spec.edge)
            rule.Edge();
        if (spec.away)
            rule.Away();
        if (spec.maxRangeYd > 0.f)
            rule.MaxRange(spec.maxRangeYd);
        rule.avoid = spec.avoid;
        rule.prefer = spec.prefer;
        if (spec.bounds)
            rule.Within(*spec.bounds);
        return rule;
    }

    BossMechanics::MechanicRef CarriedDrop(Unit* owner, Unit* carrier, CarriedDropSpec const& spec)
    {
        if (!owner || !carrier || !carrier->IsInWorld())
            return {};

        BossMechanics::MechanicRef ref = Mechanic::Circle(owner, BossMechanics::Anchor(carrier), spec.radiusYd,
            Milliseconds(spec.carryMs));
        if (!ref.IsValid())
            return ref;

        ref.DropSpot(DropRule(spec)).Color(spec.color);
        if (spec.bounds)
            ref.Within(*spec.bounds);
        if (spec.tag)
            ref.Tag(spec.tag);
        return ref;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // P8
    // ----------------------------------------------------------------------------------------------------------------
    void PreHeal(Unit* owner, uint32 emoteAura, float pct)
    {
        if (!owner || !emoteAura)
            return;

        Mechanic::EditDescriptor(owner, [emoteAura, pct](BossMechanics::Descriptor& d)
        {
            d.healUntil.erase(std::remove_if(d.healUntil.begin(), d.healUntil.end(),
                [emoteAura](BossMechanics::HealUntilEntry const& e) { return e.auraId == emoteAura; }),
                d.healUntil.end());
            d.healUntil.emplace_back(emoteAura, pct);
        });
    }

    void ClearPreHeal(Unit* owner, uint32 emoteAura)
    {
        if (!owner || !emoteAura)
            return;

        Mechanic::EditDescriptor(owner, [emoteAura](BossMechanics::Descriptor& d)
        {
            d.healUntil.erase(std::remove_if(d.healUntil.begin(), d.healUntil.end(),
                [emoteAura](BossMechanics::HealUntilEntry const& e) { return e.auraId == emoteAura; }),
                d.healUntil.end());
        });
    }
}
