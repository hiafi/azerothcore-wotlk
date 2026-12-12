/*
 * mod-dungeon-bosses, the shared dungeon kit: DungeonKitTouch.h's engine half (MovingTouch, DreamTouchSpec, WakeAsAdd,
 * OccupancyTwin; Blackfathom Deeps KT-BFD, F52 and F55). Mirrored stock code (AGENTS.md credit rule): none; the shapes
 * follow the kit's TurningLights judge and DreamWorld's summons.
 */

#include "DungeonKitTouch.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitDream.h"
#include "GameObject.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "StringFormat.h"
#include <cmath>
#include <string>

namespace DungeonKit
{
    namespace
    {
        bool CanTouch(Player* p)
        {
            return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster();
        }

        void Say(char const* dungeon, char const* boss, char const* name, char const* what, std::string const& detail)
        {
            LogMechanic(dungeon, boss, (std::string(name) + "-" + what).c_str(), detail);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MovingTouch
    // ----------------------------------------------------------------------------------------------------------------
    MovingTouchSpec DreamTouchSpec(MovingTouchSpec spec)
    {
        auto const base = spec.eligible;
        spec.eligible = [base](Player* who)
        {
            return IsDreaming(who) && (!base || base(who));
        };
        return spec;
    }

    void MovingTouch::Start(MovingTouchSpec spec)
    {
        _spec = std::move(spec);
        _units.clear();
        _latched.clear();
        _pollLeftMs = _spec.pollMs;
        _clockMs = 0;
        _touches = 0;
        _active = true;
    }

    bool MovingTouch::Add(Creature* unit, float radius)
    {
        if (!_active || !unit)
            return false;
        return _units.emplace(unit->GetGUID(), radius > 0.f ? radius : _spec.radius).second;
    }

    bool MovingTouch::Remove(ObjectGuid unit)
    {
        return _units.erase(unit) != 0;
    }

    void MovingTouch::Clear()
    {
        _units.clear();
        _latched.clear();
        _active = false;
    }

    void MovingTouch::Update(Creature* owner, uint32 diff)
    {
        if (!_active || _running || !owner || !owner->IsInWorld())
            return;
        _clockMs += diff;
        if (_pollLeftMs > diff)
        {
            _pollLeftMs -= diff;
            return;
        }
        _pollLeftMs = _spec.pollMs;

        std::vector<ObjectGuid> unitGuids;
        std::vector<TouchBody> bodies;
        for (auto it = _units.begin(); it != _units.end();)
        {
            Creature* unit = ObjectAccessor::GetCreature(*owner, it->first);
            if (!unit || !unit->IsInWorld() || !unit->IsAlive())
            {
                it = _units.erase(it);      // gone on its own (despawned, killed)
                continue;
            }
            unitGuids.push_back(it->first);
            bodies.push_back({ { unit->GetPositionX(), unit->GetPositionY() }, unit->GetPositionZ(), it->second });
            ++it;
        }
        if (bodies.empty())
            return;

        std::vector<ObjectGuid> playerGuids;
        std::vector<TouchPoint> points;
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!CanTouch(player) || (_spec.eligible && !_spec.eligible(player)))
                continue;
            playerGuids.push_back(player->GetGUID());
            points.push_back({ { player->GetPositionX(), player->GetPositionY() }, player->GetPositionZ(),
                _spec.playerReach });
        }
        if (points.empty())
            return;

        std::vector<std::pair<ObjectGuid, ObjectGuid>> touched;
        for (TouchHit const& hit : PickTouches(bodies, points, _spec.zBand, _spec.onePerPlayer))
        {
            std::pair<ObjectGuid, ObjectGuid> const key{ unitGuids[hit.body], playerGuids[hit.point] };
            if (!_spec.consume)
            {
                auto const last = _latched.find(key);
                if (last != _latched.end() && _clockMs - last->second < _spec.latchMs)
                    continue;
                _latched[key] = _clockMs;
            }
            touched.push_back(key);
        }

        _running = true;
        for (auto const& [unitGuid, playerGuid] : touched)
        {
            if (!_active)
                break;      // a callback cleared the set
            if (_spec.consume && !_units.erase(unitGuid))
                continue;   // a callback removed it meanwhile
            Creature* unit = ObjectAccessor::GetCreature(*owner, unitGuid);
            Player* player = ObjectAccessor::GetPlayer(*owner, playerGuid);
            if (!unit || !player)
                continue;
            ++_touches;
            Say(_spec.dungeon, _spec.boss, _spec.name, "touch", Acore::StringFormat("unit={} player={} count={}",
                unit->GetEntry(), player->GetName(), _touches));
            if (_spec.onTouch)
                _spec.onTouch(owner, unit, player);
        }
        _running = false;
    }

    Creature* WakeAsAdd(Creature* owner, Creature* unit, uint32 entry, uint32 awakePhase, TempSummonType type,
        uint32 despawnMs, char const* dungeon, char const* boss)
    {
        if (!owner || !owner->IsInWorld() || !unit || !unit->IsInWorld() || !entry)
            return nullptr;
        Position const at = unit->GetPosition();
        uint32 const was = unit->GetEntry();
        unit->DespawnOrUnsummon();
        TempSummon* add = owner->SummonCreature(entry, at, type, despawnMs);
        if (!add)
        {
            LogMechanic(dungeon, boss, "wake-add-failed", Acore::StringFormat("entry={} from={}", entry, was));
            return nullptr;
        }
        add->SetPhaseMask(awakePhase ? awakePhase : 1, true);
        LogMechanic(dungeon, boss, "wake-add", Acore::StringFormat("entry={} from={} at={:.1f},{:.1f},{:.1f}", entry,
            was, at.GetPositionX(), at.GetPositionY(), at.GetPositionZ()));
        return add;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // OccupancyTwin
    // ----------------------------------------------------------------------------------------------------------------
    bool OccupancyTwin::Start(Creature* owner, OccupancyTwinSpec spec)
    {
        Stop(owner);
        if (!owner || !owner->IsInWorld() || (!spec.goEntry && !spec.creatureEntry))
            return false;
        _spec = std::move(spec);
        _latch = OccupancyLatch(_spec.litAfterMs, _spec.darkAfterMs);
        _sinceMs = _spec.pollMs;            // the first Update polls
        _active = true;
        return true;
    }

    Player* OccupancyTwin::NearestOccupant(Creature* owner) const
    {
        Player* best = nullptr;
        float bestDist = 0.f;
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!CanTouch(player) || (_spec.awakeOnly && IsDreaming(player))
                || std::fabs(player->GetPositionZ() - _spec.spot.GetPositionZ()) > _spec.zBand)
                continue;
            float const d = player->GetExactDist2d(_spec.spot.GetPositionX(), _spec.spot.GetPositionY());
            if (d > _spec.radius || (_spec.eligible && !_spec.eligible(player)))
                continue;
            if (!best || d < bestDist)
            {
                best = player;
                bestDist = d;
            }
        }
        return best;
    }

    void OccupancyTwin::Update(Creature* owner, uint32 diff)
    {
        if (!_active || !owner || !owner->IsInWorld())
            return;
        _sinceMs += diff;
        if (_sinceMs < _spec.pollMs)
            return;
        uint32 const step = _sinceMs;       // the time since the last poll feeds the debounce
        _sinceMs = 0;
        Player* occupant = NearestOccupant(owner);
        switch (_latch.Update(occupant != nullptr, step))
        {
            case OccupancyChange::Lit:
                Light(owner, occupant);
                break;
            case OccupancyChange::Dark:
                Darken(owner, "dark");
                break;
            default:
                if (occupant)
                    _occupant = occupant->GetGUID();
                break;
        }
    }

    void OccupancyTwin::Light(Creature* owner, Player* occupant)
    {
        _occupant = occupant ? occupant->GetGUID() : ObjectGuid::Empty;
        WorldObject* twin = nullptr;
        Position const& at = _spec.twinAt;
        if (_spec.goEntry)
        {
            float const o = at.GetOrientation();
            if (GameObject* go = owner->SummonGameObject(_spec.goEntry, at.GetPositionX(), at.GetPositionY(),
                at.GetPositionZ(), o, 0.f, 0.f, std::sin(o / 2.f), std::cos(o / 2.f), 3600))
            {
                go->SetPhaseMask(_spec.phaseMask, true);
                twin = go;
            }
        }
        else if (TempSummon* c = owner->SummonCreature(_spec.creatureEntry, at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            c->SetPhaseMask(_spec.phaseMask, true);
            twin = c;
        }
        _twin = twin ? twin->GetGUID() : ObjectGuid::Empty;
        Say(_spec.dungeon, _spec.boss, _spec.name, "lit", Acore::StringFormat("occupant={} twin={} lights={}",
            occupant ? occupant->GetName() : "-", twin ? 1 : 0, _latch.Lights()));
        if (_spec.onLit)
            _spec.onLit(owner, twin, occupant);
    }

    void OccupancyTwin::Darken(Creature* owner, char const* why)
    {
        ObjectGuid const twin = _twin;
        Say(_spec.dungeon, _spec.boss, _spec.name, why, Acore::StringFormat("lights={}", _latch.Lights()));
        if (_spec.onDark)
            _spec.onDark(owner, twin);
        if (owner && !twin.IsEmpty())
        {
            if (twin.IsGameObject())
            {
                if (GameObject* go = owner->GetMap()->GetGameObject(twin))
                    go->Delete();
            }
            else if (Creature* c = ObjectAccessor::GetCreature(*owner, twin))
                c->DespawnOrUnsummon();
        }
        _twin.Clear();
        _occupant.Clear();
    }

    void OccupancyTwin::Stop(Creature* owner)
    {
        if (!_active)
            return;
        if (owner && owner->IsInWorld() && (_latch.Lit() || !_twin.IsEmpty()))
            Darken(owner, "stop");
        _latch.Reset();
        _twin.Clear();
        _occupant.Clear();
        _active = false;
    }
}
