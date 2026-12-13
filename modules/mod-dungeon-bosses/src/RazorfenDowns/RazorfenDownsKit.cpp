/*
 * mod-dungeon-bosses, Razorfen Downs: RazorfenDownsKit.h's engine half for P3, P6 and P8 (WP-S0; handoff section
 * 3.11). The pure half is RazorfenDownsKitLogic.h; KT-RFD's climb has its own source. Mirrored stock code (AGENTS.md
 * credit rule): none.
 */

#include "RazorfenDownsKit.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "StringFormat.h"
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
    // P6
    // ----------------------------------------------------------------------------------------------------------------
    bool Feast::Begin(Creature* boss, Creature* food, FeastSpec const& spec)
    {
        if (!boss || !food || !food->IsInWorld() || Active())
            return false;

        _spec = spec;
        _stacks.SetCap(spec.tuning.stackCap);
        _food = food->GetGUID();
        _clock.Begin(spec.tuning);
        if (spec.how == FeastHow::BossWalks)
            boss->GetMotionMaster()->MovePoint(kFeastPointId, food->GetPosition());
        else
            food->GetMotionMaster()->MovePoint(kFeastPointId, boss->GetPosition());
        DungeonKit::LogMechanic(RazorfenDownsRework::kLogDungeon, _spec.logPrefix.c_str(), "feast-start",
            Acore::StringFormat("food={} how={} stacks={}", food->GetEntry(),
                spec.how == FeastHow::BossWalks ? "walk" : "pull", _stacks.Stacks()));
        if (_spec.onStart)
            _spec.onStart(boss, food);
        return true;
    }

    void Feast::Update(Creature* boss, uint32 diff)
    {
        if (!boss || !Active())
            return;

        Creature* food = ObjectAccessor::GetCreature(*boss, _food);
        if (!food || !food->IsInWorld())
        {
            Fail(boss, "food-gone");
            return;
        }
        switch (_clock.Update(diff, boss->GetDistance2d(food)))
        {
            case FeastStep::Arrived:
                if (_spec.how == FeastHow::BossWalks)
                    boss->StopMoving();
                else
                    food->StopMoving();
                boss->SetFacingToObject(food);
                if (_spec.onArrive)
                    _spec.onArrive(boss, food);
                break;
            case FeastStep::Meal:
            {
                uint32 const heal = HealAmount(boss->GetMaxHealth(), _spec.tuning.healPct);
                if (heal && boss->IsAlive())
                    boss->ModifyHealth(int32(heal));
                bool const grew = !_stacks.AtCap();
                uint32 const stacks = _stacks.Eat();
                if (grew && _spec.stackSpell)
                    boss->CastSpell(boss, _spec.stackSpell, true);
                DungeonKit::LogMechanic(RazorfenDownsRework::kLogDungeon, _spec.logPrefix.c_str(), "feast-meal",
                    Acore::StringFormat("food={} heal={} stacks={} cap={}", food->GetEntry(), heal, stacks,
                        _stacks.Cap()));
                if (_spec.onMeal)
                    _spec.onMeal(boss, food);
                break;
            }
            case FeastStep::TimedOut:
                Fail(boss, "timeout");
                break;
            default:
                break;
        }
    }

    void Feast::Stop()
    {
        _clock.Stop();
        _food.Clear();
    }

    void Feast::Fail(Creature* boss, char const* why)
    {
        ObjectGuid const food = _food;
        Stop();
        DungeonKit::LogMechanic(RazorfenDownsRework::kLogDungeon, _spec.logPrefix.c_str(), "feast-fail", why);
        if (_spec.onFail)
            _spec.onFail(boss, food);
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
