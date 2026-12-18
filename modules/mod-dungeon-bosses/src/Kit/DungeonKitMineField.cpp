/*
 * mod-dungeon-bosses, the shared dungeon kit: a mine field with no cap (DungeonKitMineField.h, Maraudon KT-MAR, F80,
 * section 7 #8 A). Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "DungeonKitMineField.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "StringFormat.h"
#include "Unit.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace DungeonKit
{
    namespace
    {
        uint32 MsOf(Milliseconds d)
        {
            return static_cast<uint32>(std::max<int64>(0, d.count()));
        }

        void Say(MineFieldSpec const& spec, char const* what, std::string const& detail)
        {
            LogMechanic(spec.dungeon, spec.boss, (std::string(spec.name) + "-" + what).c_str(), detail);
        }

        Vec2 PlaneOfPos(Position const& p)
        {
            return { p.GetPositionX(), p.GetPositionY() };
        }
    }

    void MineField::Configure(MineFieldSpec spec)
    {
        _spec = std::move(spec);
    }

    MineField::Entry* MineField::Find(uint32 id)
    {
        auto it = std::find_if(_mines.begin(), _mines.end(), [id](Entry const& e) { return e.id == id; });
        return it == _mines.end() ? nullptr : &*it;
    }

    bool MineField::EnsureSet(Creature* owner)
    {
        if (_set)
            return true;
        BossMechanics::ZoneSets::Spec setSpec;
        setSpec.ZTolerance(_spec.zBand);
        if (!_spec.rings)
            setSpec.NoRings();
        BossMechanics::MechanicRef set = Mechanic::ZoneSet(owner, setSpec);
        if (!set.IsValid())
            return false;
        if (_spec.color)
            set.Color(*_spec.color);
        if (_spec.tag)
            set.Tag(_spec.tag);
        if (_spec.configureSet)
            _spec.configureSet(set);
        _set = set.Handle();
        return true;
    }

    void MineField::PlaceCircle(Creature* owner, Entry& e)
    {
        if (e.circle && _set)
            Mechanic::ZoneSetRemove(owner, _set, e.circle);
        e.circle = 0;
        if (!_set)
            return;
        std::optional<uint32> const armAt = _book.ArmAt(e.id);
        uint32 const warn = armAt && *armAt > _nowMs ? *armAt - _nowMs : 0;
        float const radius = _spec.hazardYd > 0.f ? _spec.hazardYd : _spec.blastYd;
        e.circle = Mechanic::ZoneSetAdd(owner, _set, e.at, radius, Milliseconds(warn), Milliseconds(0));
    }

    uint32 MineField::Add(Creature* owner, Position const& at)
    {
        if (!owner || !owner->IsInWorld() || !MineRings{ _spec.triggerYd, _spec.blastYd }.Valid())
            return 0;
        if (!EnsureSet(owner))
            return 0;
        uint32 const id = _nextId++;
        _book.Add(id, _nowMs, MsOf(_spec.arm), MsOf(_spec.life));
        Entry e;
        e.id = id;
        e.at = at;
        PlaceCircle(owner, e);
        _mines.push_back(e);
        Say(_spec, "add", Acore::StringFormat("id={} at=({:.1f}, {:.1f}) trigger={:.1f}yd blast={:.1f}yd arm={}ms "
            "live={} field", id, at.GetPositionX(), at.GetPositionY(), _spec.triggerYd, _spec.blastYd,
            MsOf(_spec.arm), _mines.size()));
        return id;
    }

    std::vector<MineSpot> MineField::Spots() const
    {
        std::vector<MineSpot> out;
        out.reserve(_mines.size());
        for (Entry const& e : _mines)
            out.push_back({ e.id, PlaneOfPos(e.at), e.at.GetPositionZ(), _book.Armed(e.id, _nowMs) });
        return out;
    }

    std::optional<Position> MineField::PositionOf(uint32 id) const
    {
        for (Entry const& e : _mines)
            if (e.id == id)
                return e.at;
        return std::nullopt;
    }

    void MineField::Update(Creature* owner, uint32 diff)
    {
        _nowMs += diff;
        if (!owner || !owner->IsInWorld())
            return;

        // The last update's chain: one ring of the reaction per update.
        if (!_chain.empty())
        {
            std::vector<uint32> chain;
            chain.swap(_chain);
            for (uint32 const id : chain)
                if (_book.Has(id))
                    Blast(owner, id, false);
        }
        for (uint32 const id : _book.Expired(_nowMs))
        {
            Say(_spec, "fizzle", Acore::StringFormat("id={} after life", id));
            Drop(owner, id);
        }
        _pollMs += diff;
        if (_pollMs >= MsOf(_spec.poll))
        {
            _pollMs = 0;
            Poll(owner);
        }
        StepDig(owner, diff);
    }

    void MineField::Poll(Creature* owner)
    {
        if (_mines.empty())
            return;
        std::vector<std::pair<Vec2, float>> players;
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!player || !player->IsInWorld() || !player->IsAlive() || player->IsGameMaster())
                continue;
            players.emplace_back(Vec2{ player->GetPositionX(), player->GetPositionY() }, player->GetPositionZ());
        }
        uint32 const graceMs = MsOf(_spec.grace);
        uint32 const pollMs = MsOf(_spec.poll);
        std::vector<uint32> tripped;
        for (Entry const& e : _mines)
        {
            bool inside = false;
            if (_book.Armed(e.id, _nowMs))
                for (auto const& [p, z] : players)
                    if (InBlast(PlaneOfPos(e.at), e.at.GetPositionZ(), p, z, _spec.triggerYd, _spec.zBand))
                    {
                        inside = true;
                        break;
                    }
            if (_dwell.Step(e.id, inside, pollMs, graceMs))
                tripped.push_back(e.id);
        }
        for (uint32 const id : tripped)
            if (_book.Has(id))
                Blast(owner, id, true);
    }

    void MineField::Blast(Creature* owner, uint32 id, bool tripped)
    {
        Entry* found = Find(id);
        if (!found)
            return;
        Entry const e = *found;
        Drop(owner, id);

        GuidSet hit;
        Vec2 const center = PlaneOfPos(e.at);
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!player || !player->IsInWorld() || !player->IsAlive() || player->IsGameMaster())
                continue;
            if (InBlast(center, e.at.GetPositionZ(), { player->GetPositionX(), player->GetPositionY() },
                    player->GetPositionZ(), _spec.blastYd, _spec.zBand))
                hit.insert(player->GetGUID());
        }
        if (!hit.empty())
        {
            RegistryHitSpec h;
            h.pct = _spec.pct;
            h.tankPct = _spec.tankPct;
            h.school = _spec.school;
            h.spellId = _spec.spellId;
            h.weakened = _spec.weakened;
            h.rider = _spec.rider;
            h.tag = _spec.tag;
            h.onHit = _spec.onHit;
            RegistryHit(owner, hit, h);
        }
        // Chain Reaction: the next update sets these off (the queue drops a mine that blew meanwhile).
        uint32 chained = 0;
        if (_spec.chainYd > 0.f)
            for (uint32 const other : ChainTargets(Spots(), center, e.at.GetPositionZ(), _spec.chainYd, _spec.zBand,
                     _spec.chainArmedOnly, id))
                if (std::find(_chain.begin(), _chain.end(), other) == _chain.end())
                {
                    _chain.push_back(other);
                    ++chained;
                }
        std::string names;
        for (ObjectGuid const& guid : hit)
        {
            Player const* player = ObjectAccessor::GetPlayer(*owner, guid);
            names += Acore::StringFormat("{}{}", names.empty() ? "" : ",",
                player ? player->GetName() : guid.ToString());
        }
        Say(_spec, "blast", Acore::StringFormat("id={} by={} hits={} chained={} live={} at=({:.1f}, {:.1f}) names={}",
            id, tripped ? "trigger" : "chain-or-detonate", hit.size(), chained, _mines.size(), center.x, center.y,
            names.empty() ? "-" : names));
        if (_spec.onBlast)
            _spec.onBlast(owner, id, e.at, hit, tripped);
    }

    void MineField::Drop(Creature* owner, uint32 id)
    {
        _book.Remove(id);
        _dwell.Forget(id);
        _dig.Drop(id);
        auto it = std::find_if(_mines.begin(), _mines.end(), [id](Entry const& e) { return e.id == id; });
        if (it == _mines.end())
            return;
        if (owner && _set && it->circle)
            Mechanic::ZoneSetRemove(owner, _set, it->circle);
        _mines.erase(it);
    }

    bool MineField::Detonate(Creature* owner, uint32 id)
    {
        if (!owner || !owner->IsInWorld() || !_book.Has(id))
            return false;
        Blast(owner, id, false);
        return true;
    }

    uint32 MineField::DetonateWhere(Creature* owner, std::function<bool(uint32 id, Position const& at)> const& pred,
        bool armedOnly)
    {
        if (!owner || !owner->IsInWorld() || !pred)
            return 0;
        std::vector<uint32> ids;
        for (Entry const& e : _mines)
            if ((!armedOnly || _book.Armed(e.id, _nowMs)) && pred(e.id, e.at))
                ids.push_back(e.id);
        uint32 n = 0;
        for (uint32 const id : ids)
            if (Detonate(owner, id))
                ++n;
        return n;
    }

    bool MineField::Move(Creature* owner, uint32 id, Position const& to)
    {
        Entry* e = Find(id);
        if (!owner || !owner->IsInWorld() || !e)
            return false;
        e->at = to;
        PlaceCircle(owner, *e);
        return true;
    }

    void MineField::Remove(Creature* owner, uint32 id)
    {
        if (_book.Has(id))
            Say(_spec, "fizzle", Acore::StringFormat("id={} removed", id));
        Drop(owner, id);
    }

    void MineField::Clear(Creature* owner)
    {
        EndDig(owner, "clear");
        if (owner && _set)
            Mechanic::Cancel(owner, _set);
        _set = {};
        _book.Clear();
        _dwell.Clear();
        _mines.clear();
        _chain.clear();
        _nowMs = 0;
        _pollMs = 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The dig (F80)
    // ----------------------------------------------------------------------------------------------------------------

    uint32 MineField::Dig(Creature* owner, Unit* goal, MineDigSpec spec)
    {
        if (!owner || !owner->IsInWorld() || !goal || !goal->IsInWorld() || !goal->IsAlive()
            || goal->GetMap() != owner->GetMap())
            return 0;
        if (DigActive())
            EndDig(owner, "replaced");
        std::vector<uint32> ids = DiggersWithin(Spots(), { goal->GetPositionX(), goal->GetPositionY() },
            goal->GetPositionZ(), spec.withinYd, spec.zBand, spec.armedOnly);
        uint32 const n = uint32(ids.size());
        Say(_spec, "dig", Acore::StringFormat("goal={} diggers={} live={} within={:.1f}yd speed={:.1f}",
            goal->GetName(), n, _mines.size(), spec.withinYd, spec.speed));
        if (!n)
            return 0;
        _digSpec = std::move(spec);
        _digGoal = goal->GetGUID();
        _digStepMs = 0;
        _dig.Begin(std::move(ids), _nowMs, MsOf(_digSpec.duration), _digSpec.speed, _digSpec.stopYd);
        return n;
    }

    void MineField::StopDig(Creature* owner)
    {
        EndDig(owner, "stop");
    }

    void MineField::EndDig(Creature* owner, char const* why)
    {
        FinishDig(owner, why, _dig.Ids());
    }

    void MineField::FinishDig(Creature* owner, char const* why, std::vector<uint32> const& diggers)
    {
        if (!DigActive())
            return;
        // The bots' circles catch up with where the mines stopped.
        if (owner && owner->IsInWorld())
            for (uint32 const id : diggers)
                if (Entry* e = Find(id))
                    PlaceCircle(owner, *e);
        _dig.Stop();
        _digGoal.Clear();
        _digStepMs = 0;
        Say(_spec, "dig-end", why);
        auto const onEnd = _digSpec.onEnd;     // a copy: the callback may start a new dig
        if (onEnd && owner)
            onEnd(owner);
    }

    void MineField::StepDig(Creature* owner, uint32 diff)
    {
        if (!DigActive())
            return;
        std::vector<uint32> const diggers = _dig.Ids();     // MineDig::Live forgets them when it runs out
        if (!_dig.Live(_nowMs))
        {
            FinishDig(owner, "time", diggers);
            return;
        }
        Unit* goal = ObjectAccessor::GetUnit(*owner, _digGoal);
        if (!goal || !goal->IsInWorld() || !goal->IsAlive() || goal->GetMap() != owner->GetMap())
        {
            EndDig(owner, "goal-gone");
            return;
        }
        Vec2 const target{ goal->GetPositionX(), goal->GetPositionY() };
        _digStepMs += diff;
        bool const placeNow = _digStepMs >= MsOf(_digSpec.step);
        if (placeNow)
            _digStepMs = 0;
        for (uint32 const id : diggers)
        {
            Entry* e = Find(id);
            if (!e)
            {
                _dig.Drop(id);
                continue;
            }
            Vec2 const from = PlaneOfPos(e->at);
            Vec2 const next = DigStep(from, target, _dig.Speed(), diff, _dig.StopYd());
            if (Distance(from, next) > 0.001f)
            {
                float z = e->at.GetPositionZ();
                float const h = owner->GetMapHeight(next.x, next.y, z + 3.f);
                if (h > INVALID_HEIGHT && std::fabs(h - z) <= _spec.zBand)
                    z = h;
                e->at.Relocate(next.x, next.y, z);
            }
            if (placeNow)
            {
                PlaceCircle(owner, *e);
                Position const at = e->at;      // a copy: onMove may lay a mine (the vector grows)
                if (_digSpec.onMove)
                    _digSpec.onMove(owner, id, at);
            }
        }
    }
}
