/*
 * mod-dungeon-bosses, the shared dungeon kit: the raid frame's unit helpers (DungeonKitRaidUnits.h; Zul'Gurub WP KT-R,
 * HANDOFF section 3.2.1): CarryVehicle, SeenNear, PowerMeter.
 */

#include "DungeonKitRaidUnits.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include <algorithm>

namespace DungeonKit
{
    // -----------------------------------------------------------------------------------------------------------------
    // CarryVehicle
    // -----------------------------------------------------------------------------------------------------------------

    bool CarryVehicle::Seat(Creature* vehicle, Player* player, int8 seat)
    {
        _lastRefusal = SeatInVehicleWhy(player, vehicle, seat, &_lastCast);
        if (_lastRefusal != SeatRefusal::None)
            return false;
        _passenger = player->GetGUID();
        return true;
    }

    void CarryVehicle::Start(Creature* vehicle, std::vector<Position> const& legs, bool run)
    {
        if (!vehicle)
            return;
        std::vector<Raid::Point3> points;
        points.reserve(legs.size());
        for (Position const& p : legs)
            points.push_back({ p.GetPositionX(), p.GetPositionY(), p.GetPositionZ() });
        _path.Set(std::move(points));
        _run = run;
        _pollMs = 0;
        _stallMs = 0;
        SendLeg(vehicle);
    }

    void CarryVehicle::SendLeg(Creature* vehicle)
    {
        std::optional<Raid::Point3> const next = _path.Next();
        if (!next)
            return;
        vehicle->GetMotionMaster()->MovePoint(_path.NextPointId(), Position(next->x, next->y, next->z),
            _run ? FORCED_MOVEMENT_RUN : FORCED_MOVEMENT_WALK);
        _stallMs = 0;
        _lastLeft = RemainingYd(vehicle);
    }

    bool CarryVehicle::OnMovementInform(Creature* vehicle, uint32 type, uint32 id)
    {
        if (!vehicle || type != POINT_MOTION_TYPE || !_path.Arrived(id))
            return false;
        if (_path.Done())
            return true;
        SendLeg(vehicle);
        return false;
    }

    bool CarryVehicle::Update(Creature* vehicle, uint32 diff, bool ownerGone)
    {
        if (!vehicle)
            return false;
        _pollMs += diff;
        if (_pollMs < kPollMs)
            return false;
        uint32 const elapsed = _pollMs;
        _pollMs = 0;

        if (ReleaseOrphanedVehicle(vehicle, ownerGone))
        {
            _path.Clear();
            _passenger.Clear();
            return true;
        }
        if (!Moving() || !vehicle->IsAlive())
            return false;

        // A leg that makes no progress (a root, a stun, a path the mover gave up on) is sent again.
        float const left = RemainingYd(vehicle);
        if (left >= _lastLeft - 0.5f)
        {
            _stallMs += elapsed;
            if (_stallMs >= kStallMs)
            {
                LOG_DEBUG(kLogCategory, "kit carry entry={} leg {} stalled, sent again", vehicle->GetEntry(),
                    _path.NextIndex());
                SendLeg(vehicle);
            }
        }
        else
        {
            _stallMs = 0;
            _lastLeft = left;
        }
        return false;
    }

    void CarryVehicle::Release(Creature* vehicle)
    {
        _path.Clear();
        _passenger.Clear();
        _pollMs = 0;
        _stallMs = 0;
        if (!vehicle)
            return;
        if (vehicle->IsInWorld() && vehicle->IsAlive())
        {
            vehicle->GetMotionMaster()->Clear(false);
            vehicle->StopMoving();
        }
        EjectAll(vehicle);
    }

    float CarryVehicle::RemainingYd(Creature const* vehicle) const
    {
        if (!vehicle)
            return 0.f;
        return _path.RemainingYd({ vehicle->GetPositionX(), vehicle->GetPositionY(), vehicle->GetPositionZ() });
    }

    // -----------------------------------------------------------------------------------------------------------------
    // SeenNear
    // -----------------------------------------------------------------------------------------------------------------

    void SeenNear::Add(Creature* unit, Raid::RevealRule const& rule, Mode mode, ViewerMode viewer)
    {
        if (!unit)
            return;
        Entry& e = _units[unit->GetGUID()];
        e.rule = rule;
        e.mode = mode;
        e.viewer = viewer;
        e.latch.Force(false);
        Apply(unit, e, false);
    }

    void SeenNear::Remove(Creature* unit, bool show)
    {
        if (!unit)
            return;
        auto it = _units.find(unit->GetGUID());
        if (it == _units.end())
            return;
        Entry& e = it->second;
        ClearDetect(unit, e);
        if (show && e.mode == Mode::Flip)
            unit->SetVisible(true);
        else if (show)
        {
            // Viewer mode keeps the unit invisible by type while tracked; showing it takes the type off.
            ViewerMode const& v = e.viewer;
            if (v.invisAura)
                unit->RemoveAurasDueToSpell(v.invisAura);
            else if (unit->m_invisibility.GetFlags() & (1u << v.invisType))
            {
                unit->m_invisibility.AddValue(v.invisType, -v.invisValue);
                if (unit->m_invisibility.GetValue(v.invisType) <= 0)
                    unit->m_invisibility.DelFlag(v.invisType);
                unit->UpdateObjectVisibility();
            }
        }
        _units.erase(it);
    }

    void SeenNear::Clear(WorldObject* owner, bool show)
    {
        std::vector<ObjectGuid> guids;
        for (auto const& [guid, e] : _units)
            guids.push_back(guid);
        for (ObjectGuid const& g : guids)
        {
            Creature* c = owner ? ObjectAccessor::GetCreature(*owner, g) : nullptr;
            if (c)
                Remove(c, show);
            else
            {
                auto it = _units.find(g);
                if (it != _units.end())
                {
                    if (owner)
                        ClearDetect(owner, it->second);
                    _units.erase(it);
                }
            }
        }
        _units.clear();
        _pollMs = 0;
    }

    void SeenNear::Force(Creature* unit, bool shown)
    {
        if (!unit)
            return;
        auto it = _units.find(unit->GetGUID());
        if (it == _units.end())
            return;
        bool const was = it->second.latch.Shown();
        it->second.latch.Force(shown);
        if (it->second.mode == Mode::Flip)
            Apply(unit, it->second, shown);
        if (shown && !was && onShown)
            onShown(unit, nullptr);
        else if (!shown && was && onHidden)
            onHidden(unit);
    }

    bool SeenNear::IsShown(ObjectGuid unit) const
    {
        auto it = _units.find(unit);
        return it != _units.end() && it->second.latch.Shown();
    }

    void SeenNear::Apply(Creature* unit, Entry& e, bool shown)
    {
        if (e.mode == Mode::Flip)
        {
            unit->SetVisible(shown);
            return;
        }
        // Viewer mode: the unit carries the invisibility type while tracked; the viewers' detection decides.
        ViewerMode const& v = e.viewer;
        if (v.invisAura)
        {
            if (!unit->HasAura(v.invisAura))
                unit->AddAura(v.invisAura, unit);
        }
        else if (!(unit->m_invisibility.GetFlags() & (1u << v.invisType)))
        {
            unit->m_invisibility.AddFlag(v.invisType);
            unit->m_invisibility.AddValue(v.invisType, v.invisValue);
            unit->UpdateObjectVisibility();
        }
    }

    void SeenNear::SetDetect(Player* p, ViewerMode const& v, bool on) const
    {
        if (on)
        {
            p->m_invisibilityDetect.AddFlag(v.invisType);
            p->m_invisibilityDetect.AddValue(v.invisType, v.invisValue);
        }
        else
        {
            p->m_invisibilityDetect.AddValue(v.invisType, -v.invisValue);
            if (p->m_invisibilityDetect.GetValue(v.invisType) <= 0 && !p->HasInvisibilityDetectAura())
                p->m_invisibilityDetect.DelFlag(v.invisType);
        }
        p->UpdateObjectVisibility();
    }

    void SeenNear::ClearDetect(WorldObject* owner, Entry& e)
    {
        for (ObjectGuid const& g : e.detecting)
            if (Player* p = ObjectAccessor::GetPlayer(*owner, g))
                SetDetect(p, e.viewer, false);
        e.detecting.clear();
    }

    void SeenNear::Update(WorldObject* owner, uint32 diff)
    {
        if (!owner || _units.empty())
            return;
        _pollMs += diff;
        if (_pollMs < kPollMs)
            return;
        uint32 const elapsed = _pollMs;
        _pollMs = 0;

        std::vector<Player*> candidates;
        if (_viewers.empty())
        {
            for (auto const& ref : owner->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    if (p->IsAlive() && !p->IsGameMaster() && !p->IsSpectator())
                        candidates.push_back(p);
        }
        else
        {
            for (ObjectGuid const& g : _viewers)
                if (Player* p = ObjectAccessor::GetPlayer(*owner, g))
                    if (p->IsAlive() && p->IsInMap(owner))
                        candidates.push_back(p);
        }

        std::vector<ObjectGuid> gone;
        for (auto& [guid, e] : _units)
        {
            Creature* c = ObjectAccessor::GetCreature(*owner, guid);
            if (!c || !c->IsAlive())
            {
                gone.push_back(guid);
                continue;
            }

            Player* nearest = nullptr;
            float best = 0.f;
            std::vector<ObjectGuid> inRange;
            for (Player* p : candidates)
            {
                float const d = c->GetExactDist(p);
                if (d > e.rule.radiusYd)
                    continue;
                inRange.push_back(p->GetGUID());
                if (!nearest || d < best)
                {
                    nearest = p;
                    best = d;
                }
            }

            if (e.mode == Mode::Viewer)
            {
                for (ObjectGuid const& g : inRange)
                    if (std::find(e.detecting.begin(), e.detecting.end(), g) == e.detecting.end())
                        if (Player* p = ObjectAccessor::GetPlayer(*owner, g))
                        {
                            SetDetect(p, e.viewer, true);
                            e.detecting.push_back(g);
                        }
                if (!e.rule.latch)
                {
                    for (auto it = e.detecting.begin(); it != e.detecting.end();)
                    {
                        if (std::find(inRange.begin(), inRange.end(), *it) != inRange.end())
                        {
                            ++it;
                            continue;
                        }
                        if (Player* p = ObjectAccessor::GetPlayer(*owner, *it))
                            SetDetect(p, e.viewer, false);
                        it = e.detecting.erase(it);
                    }
                }
            }

            Raid::RevealLatch::Step const step = e.latch.Update(nearest != nullptr, elapsed, e.rule);
            if (step == Raid::RevealLatch::Step::Shown)
            {
                if (e.mode == Mode::Flip)
                    Apply(c, e, true);
                if (onShown)
                    onShown(c, nearest);
            }
            else if (step == Raid::RevealLatch::Step::Hidden)
            {
                if (e.mode == Mode::Flip)
                    Apply(c, e, false);
                if (onHidden)
                    onHidden(c);
            }
        }

        // A dead or despawned unit leaves the list (a corpse is shown: it can be looted or seen dead).
        for (ObjectGuid const& g : gone)
        {
            auto it = _units.find(g);
            if (it == _units.end())
                continue;
            if (Creature* c = ObjectAccessor::GetCreature(*owner, g))
                Remove(c, true);
            else
            {
                ClearDetect(owner, it->second);
                _units.erase(it);
            }
        }
    }

    // -----------------------------------------------------------------------------------------------------------------
    // PowerMeter
    // -----------------------------------------------------------------------------------------------------------------

    namespace
    {
        // The client shows rage and runic power in tenths: a meter of 100 is written as 1000 there.
        uint32 PowerScale(Powers power)
        {
            return (power == POWER_RAGE || power == POWER_RUNIC_POWER) ? 10 : 1;
        }
    }

    void PowerMeter::Begin(Creature* unit, MeterSpec spec)
    {
        if (!unit)
            return;
        if (!_templatePower)
            _templatePower = unit->getPowerType();
        _spec = std::move(spec);
        _track = Raid::MeterTrack(_spec.max, _spec.wrap, _spec.thresholds);
        _active = true;
        unit->setPowerType(_spec.power);
        // The meter is the only writer: a template with UNIT_FLAG2_REGENERATE_POWER (Mandokir 11382) would add 20
        // energy every 2 s between reasserts and show the bar high (R-W2-A m2). End turns regeneration back on.
        unit->SetRegeneratingPower(false);
        Show(unit);
    }

    Raid::MeterStep PowerMeter::Add(Creature* unit, int32 delta)
    {
        Raid::MeterStep step;
        if (!_active)
            return step;
        step = _track.Add(delta);
        if (unit)
            Show(unit);
        return step;
    }

    void PowerMeter::Set(Creature* unit, uint32 value)
    {
        if (!_active)
            return;
        _track.Set(value);
        if (unit)
            Show(unit);
    }

    void PowerMeter::Reassert(Creature* unit)
    {
        if (!_active || !unit)
            return;
        if (unit->getPowerType() != _spec.power)
            unit->setPowerType(_spec.power);
        unit->SetRegeneratingPower(false);
        Show(unit);
    }

    void PowerMeter::Show(Creature* unit)
    {
        uint32 const scale = PowerScale(_spec.power);
        uint32 const max = _track.Max() * scale;
        if (unit->GetMaxPower(_spec.power) != max)
            unit->SetMaxPower(_spec.power, max);
        uint32 const value = _track.Value() * scale;
        if (unit->GetPower(_spec.power) != value)
            unit->SetPower(_spec.power, value);
        if (!_spec.mirrorAura)
            return;
        uint32 const stacks = std::min<uint32>(_track.Value(), 255);
        if (!stacks)
        {
            unit->RemoveAurasDueToSpell(_spec.mirrorAura);
            return;
        }
        Aura* aura = unit->GetAura(_spec.mirrorAura);
        if (!aura)
            aura = unit->AddAura(_spec.mirrorAura, unit);
        if (aura && aura->GetStackAmount() != stacks)
            aura->SetStackAmount(uint8(stacks));
    }

    void PowerMeter::End(Creature* unit)
    {
        if (!_active)
            return;
        _active = false;
        _track.Reset();
        if (!unit)
            return;
        unit->SetPower(_spec.power, 0);
        if (_spec.mirrorAura)
            unit->RemoveAurasDueToSpell(_spec.mirrorAura);
        if (_templatePower)
            unit->setPowerType(*_templatePower);
        unit->SetRegeneratingPower(true);      // the engine default (no kit boss turns it off on its own)
    }
}
