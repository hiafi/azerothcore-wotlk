/*
 * mod-dungeon-bosses, the shared dungeon kit: DungeonKitKillOrder.h's engine half (Maraudon KT-MAR, F23, F31).
 * Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "DungeonKitKillOrder.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "StringFormat.h"
#include "Unit.h"
#include <algorithm>
#include <utility>

namespace DungeonKit
{
    namespace
    {
        // The centroid of the living players on `owner`'s map (no GMs); nullopt: none.
        std::optional<Position> GroupCentroid(Unit* owner)
        {
            float x = 0.f;
            float y = 0.f;
            float z = 0.f;
            uint32 n = 0;
            for (auto const& ref : owner->GetMap()->GetPlayers())
            {
                Player* player = ref.GetSource();
                if (!player || !player->IsInWorld() || !player->IsAlive() || player->IsGameMaster())
                    continue;
                x += player->GetPositionX();
                y += player->GetPositionY();
                z += player->GetPositionZ();
                ++n;
            }
            if (!n)
                return std::nullopt;
            return Position(x / float(n), y / float(n), z / float(n));
        }
    }

    void KillOrderBook::Configure(KillOrderSpec spec)
    {
        _spec = std::move(spec);
        _due = true;
    }

    void KillOrderBook::Add(ObjectGuid unit)
    {
        if (unit && !Contains(unit))
            _units.push_back(unit);
        _due = true;
    }

    void KillOrderBook::Remove(ObjectGuid unit)
    {
        _units.erase(std::remove(_units.begin(), _units.end(), unit), _units.end());
        _due = true;
    }

    void KillOrderBook::SetUnits(std::vector<ObjectGuid> units)
    {
        _units.clear();
        for (ObjectGuid const& g : units)
            if (g && !Contains(g))
                _units.push_back(g);
        _due = true;
    }

    void KillOrderBook::SetGateCount(std::optional<uint32> count)
    {
        if (_gateCount != count)
            _due = true;
        _gateCount = count;
    }

    bool KillOrderBook::Contains(ObjectGuid unit) const
    {
        return std::find(_units.begin(), _units.end(), unit) != _units.end();
    }

    void KillOrderBook::Update(Unit* owner, uint32 diff)
    {
        _sinceMs += diff;
        if (!_due && _sinceMs < _spec.periodMs)
            return;
        Publish(owner);
    }

    float KillOrderBook::Score(Unit* owner, Creature* unit, std::optional<Position> const& group) const
    {
        switch (_spec.score)
        {
            case KillOrderScore::NearUnit:
                if (Unit* ref = _spec.scoreUnit ? ObjectAccessor::GetUnit(*owner, _spec.scoreUnit) : nullptr)
                    return unit->GetExactDist2d(ref);
                return unit->GetExactDist2d(owner);
            case KillOrderScore::NearPoint:
                return unit->GetExactDist2d(_spec.scorePoint);
            case KillOrderScore::NearGroup:
                return group ? unit->GetExactDist2d(*group) : unit->GetExactDist2d(owner);
            case KillOrderScore::LowestHealth:
                return unit->GetHealthPct();
            case KillOrderScore::Custom:
                return _spec.custom ? _spec.custom(owner, unit) : 0.f;
            case KillOrderScore::NearOwner:
            default:
                return unit->GetExactDist2d(owner);
        }
    }

    void KillOrderBook::Publish(Unit* owner, bool force)
    {
        _sinceMs = 0;
        _due = false;
        if (!owner || !owner->IsInWorld())
            return;

        std::optional<Position> const group = _spec.score == KillOrderScore::NearGroup ? GroupCentroid(owner)
            : std::nullopt;
        std::vector<KillOrderUnit> views;
        std::vector<ObjectGuid> kept;
        views.reserve(_units.size());
        kept.reserve(_units.size());
        for (ObjectGuid const& g : _units)
        {
            Creature* unit = ObjectAccessor::GetCreature(*owner, g);
            if (!unit || !unit->IsInWorld() || !unit->IsAlive() || unit->GetMap() != owner->GetMap())
                continue;   // dead or gone: dropped from the book
            kept.push_back(g);
            KillOrderUnit v;
            v.guid = g.GetRawValue();
            v.valid = !_spec.eligible || _spec.eligible(owner, unit);
            v.score = v.valid ? Score(owner, unit, group) : 0.f;
            views.push_back(v);
        }
        _units = std::move(kept);

        std::vector<KillOrderRank> ranks = RankKillOrder(views, _spec.rule, _gateCount);
        if (!force && SameKillOrder(ranks, _listed))
            return;
        Write(owner, ranks);
        LogMechanic(_spec.logDungeon.c_str(), _spec.logPrefix.c_str(), "kill-order",
            Acore::StringFormat("listed={} units={} gate={} first={}", ranks.size(), _units.size(),
                _gateCount ? int64(*_gateCount) : int64(ValidKillOrderUnits(views)),
                ranks.empty() ? std::string("-") : ObjectGuid(ranks.front().guid).ToString()));
    }

    void KillOrderBook::Write(Unit* owner, std::vector<KillOrderRank> const& ranks)
    {
        std::vector<uint64> old;
        old.reserve(_listed.size());
        for (KillOrderRank const& r : _listed)
            old.push_back(r.guid);
        BossMechanics::Who const who = _spec.who;
        bool const aoeOk = _spec.aoeOk;
        Mechanic::EditDescriptor(owner, [&old, &ranks, who, aoeOk](BossMechanics::Descriptor& d)
        {
            auto const mine = [&old](BossMechanics::TargetEntry const& e)
            {
                return e.guid && !e.entry && std::find(old.begin(), old.end(), e.guid) != old.end();
            };
            d.targets.erase(std::remove_if(d.targets.begin(), d.targets.end(), mine), d.targets.end());
            for (KillOrderRank const& r : ranks)
            {
                BossMechanics::TargetEntry e = BossMechanics::TargetEntry::ForUnit(r.guid, r.priority, who);
                if (aoeOk)
                    e.AoeOk();
                d.targets.push_back(std::move(e));
            }
        });
        _listed = ranks;
    }

    void KillOrderBook::Clear(Unit* owner)
    {
        if (owner && owner->IsInWorld() && !_listed.empty())
            Write(owner, {});
        _listed.clear();
        _units.clear();
        _gateCount.reset();
        _sinceMs = 0;
        _due = true;
    }
}
