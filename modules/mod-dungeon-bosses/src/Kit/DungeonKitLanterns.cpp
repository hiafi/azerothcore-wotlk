/*
 * mod-dungeon-bosses, the shared dungeon kit: LanternAssigner (Stormwind Stockade WP KT-S). See DungeonKitLanterns.h.
 */

#include "DungeonKitLanterns.h"
#include "Creature.h"
#include "Map.h"
#include "MechanicProviders.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Unit.h"
#include <algorithm>

namespace DungeonKit
{
    namespace
    {
        uint32 Ms(Milliseconds d)
        {
            return static_cast<uint32>(std::max<int64>(0, d.count()));
        }

        Unit* LanternUnit(Map* map, LanternKey key)
        {
            if (!map || !key)
                return nullptr;
            ObjectGuid const guid(key);
            if (guid.IsPlayer())
                return ObjectAccessor::GetPlayer(map, guid);
            return map->GetCreature(guid);
        }

        bool Live(Unit const* u)
        {
            return u && u->IsInWorld() && u->IsAlive();
        }
    }

    LanternAssigner::LanternAssigner() : _cell(std::make_shared<Cell>())
    {
    }

    void LanternAssigner::Arm(Creature* owner, LanternAssignerSpec spec)
    {
        Disarm(owner);
        _spec = std::move(spec);
        _armed = true;
    }

    bool LanternAssigner::AddLantern(Creature* owner, Unit* unit, float radius)
    {
        if (!_armed || !owner || !owner->IsInWorld() || !Live(unit))
            return false;
        LanternKey const key = unit->GetGUID().GetRawValue();
        if (_book.Find(key))
            return false;
        _book.Upsert(key, PlaneOf(unit), radius > 0.f ? radius : _spec.radius);
        SyncGlow(owner);
        Publish();
        _dirty = true;      // assigned at the next Update call (twelve AddLanterns in a row assign once)
        return true;
    }

    void LanternAssigner::RemoveLantern(Creature* owner, ObjectGuid lantern)
    {
        LanternKey const key = lantern.GetRawValue();
        if (!_book.Find(key))
            return;
        if (_spec.litAura && owner && owner->IsInWorld())
            if (Unit* u = LanternUnit(owner->GetMap(), key))
                u->RemoveAurasDueToSpell(_spec.litAura);
        _book.Remove(key);
        Publish();
        _dirty = true;
    }

    bool LanternAssigner::Darken(Creature* owner, ObjectGuid lantern, Milliseconds ms)
    {
        if (!_armed || !_book.Darken(lantern.GetRawValue(), _clockMs, Ms(ms)))
            return false;
        if (owner && owner->IsInWorld())
            SyncGlow(owner);
        Publish();
        _dirty = true;
        return true;
    }

    bool LanternAssigner::Usable(ObjectGuid lantern) const
    {
        return _cell->usable.count(lantern.GetRawValue()) > 0;
    }

    ObjectGuid LanternAssigner::LightAt(Position const& at) const
    {
        LanternKey const key = _book.LightAt({ at.GetPositionX(), at.GetPositionY() }, _clockMs);
        return key ? ObjectGuid(key) : ObjectGuid::Empty;
    }

    ObjectGuid LanternAssigner::LanternOf(ObjectGuid player) const
    {
        auto const it = _assign.find(player.GetRawValue());
        return it == _assign.end() ? ObjectGuid::Empty : ObjectGuid(it->second);
    }

    std::vector<ObjectGuid> LanternAssigner::Lanterns() const
    {
        std::vector<ObjectGuid> out;
        for (Lantern const& l : _book.All())
            out.push_back(ObjectGuid(l.key));
        return out;
    }

    BossMechanics::Condition LanternAssigner::LitCondition() const
    {
        std::shared_ptr<Cell const> cell = _cell;
        return BossMechanics::Condition::Custom([cell](Unit const* unit)
        {
            return unit && cell->usable.count(unit->GetGUID().GetRawValue()) > 0;
        });
    }

    std::vector<BossMechanics::FrontalProtectEntry> LanternAssigner::ProtectEntries(float weight) const
    {
        std::vector<BossMechanics::FrontalProtectEntry> out;
        for (Lantern const& l : _book.All())
            out.push_back(BossMechanics::FrontalProtectEntry::ForUnit(l.key, weight, LitCondition()));
        return out;
    }

    void LanternAssigner::Update(Creature* owner, uint32 diff)
    {
        if (!_armed || !owner || !owner->IsInWorld())
            return;
        _clockMs += diff;
        _pollMs += diff;
        if (_pollMs < kPollMs && !_dirty)
            return;
        _pollMs = 0;
        Poll(owner);
    }

    void LanternAssigner::Poll(Creature* owner)
    {
        Map* map = owner->GetMap();
        // The lanterns walk with their guards and die with them.
        for (Lantern const& l : std::vector<Lantern>(_book.All()))
        {
            Unit* u = LanternUnit(map, l.key);
            if (!Live(u))
            {
                _book.SetAlive(l.key, false);
                continue;
            }
            _book.Upsert(l.key, PlaneOf(u), l.radius);
        }
        SyncGlow(owner);
        Publish();
        Reassign(owner);
        _dirty = false;
    }

    void LanternAssigner::Reassign(Creature* owner)
    {
        Map* map = owner->GetMap();
        std::vector<LanternSeeker> seekers;
        std::map<LanternKey, Player*> players;
        for (auto const& ref : map->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->IsGameMaster())
                continue;
            BossMechanics::Role const role = BossMechanics::GetRoleProvider().Get(owner, p);
            LanternRole kind = LanternRole::Other;
            if (static_cast<uint8>(role) & static_cast<uint8>(BossMechanics::Role::Tank))
                kind = LanternRole::Tank;
            else if (BossMechanics::IsMeleeDamageDealer(p))
                kind = LanternRole::Melee;
            LanternKey const key = p->GetGUID().GetRawValue();
            seekers.push_back({ key, PlaneOf(p), kind });
            players[key] = p;
        }
        std::vector<Lantern> const usable = _book.UsableNow(_clockMs);
        LanternMap const next = AssignLanterns(seekers, usable, PlaneOf(owner), _assign, _spec.rules);
        std::vector<LanternKey> const changed = ChangedPlayers(_assign, next);
        _assign = next;

        // The Stacks: one per lantern with carriers; re-registered only when its carriers changed.
        std::map<LanternKey, std::vector<LanternKey>> const byLantern = CarriersByLantern(_assign);
        std::vector<LanternKey> stale;
        for (auto const& [lantern, entry] : _stacks)
            if (!byLantern.count(lantern))
                stale.push_back(lantern);
        for (LanternKey const lantern : stale)
            Unregister(owner, lantern);
        for (auto const& [lantern, carriers] : byLantern)
        {
            auto const it = _stacks.find(lantern);
            if (it != _stacks.end() && it->second.carriers == carriers)
                continue;
            Register(owner, lantern, carriers);
        }

        if (_spec.onAssign)
            for (LanternKey const key : changed)
                if (auto const it = players.find(key); it != players.end())
                    _spec.onAssign(it->second, LanternOf(it->second->GetGUID()));
    }

    void LanternAssigner::Register(Creature* owner, LanternKey lantern, std::vector<LanternKey> const& carriers)
    {
        Unregister(owner, lantern);
        Unit* unit = LanternUnit(owner->GetMap(), lantern);
        Lantern const* l = _book.Find(lantern);
        if (!Live(unit) || !l || carriers.empty())
            return;
        BossMechanics::Eligibility who;
        who.playersOnly = true;
        for (LanternKey const p : carriers)
            who.carriers.insert(ObjectGuid(p));
        BossMechanics::MechanicRef ref = Mechanic::Stack(owner, BossMechanics::Anchor(static_cast<Unit const*>(unit)),
            l->radius, _spec.stackWarn);
        if (!ref.IsValid())
            return;
        ref.Persistent(kWholeFight, _spec.stackTick).Eligible(who).NoFillTimer();
        if (_spec.zTolerance > 0.f)
            ref.ZTolerance(_spec.zTolerance);
        if (_spec.color)
            ref.Color(*_spec.color);
        if (_spec.tag)
            ref.Tag(_spec.tag);
        if (_spec.configure)
            _spec.configure(ref);
        _stacks[lantern] = { ref.Handle(), carriers };
    }

    void LanternAssigner::Unregister(Creature* owner, LanternKey lantern)
    {
        auto const it = _stacks.find(lantern);
        if (it == _stacks.end())
            return;
        BossMechanics::MechanicHandle const h = it->second.handle;
        _stacks.erase(it);
        if (owner && owner->IsInWorld())
            Mechanic::Cancel(owner, h);
    }

    void LanternAssigner::SyncGlow(Creature* owner)
    {
        if (!_spec.litAura)
            return;
        Map* map = owner->GetMap();
        for (Lantern const& l : _book.All())
        {
            Unit* u = LanternUnit(map, l.key);
            if (!Live(u))
                continue;
            bool const lit = LanternBook::Usable(l, _clockMs);
            bool const has = u->HasAura(_spec.litAura);
            if (lit && !has)
                u->AddAura(_spec.litAura, u);
            else if (!lit && has)
                u->RemoveAurasDueToSpell(_spec.litAura);
        }
    }

    void LanternAssigner::Publish()
    {
        _cell->usable.clear();
        for (Lantern const& l : _book.UsableNow(_clockMs))
            _cell->usable.insert(l.key);
    }

    void LanternAssigner::Disarm(Creature* owner)
    {
        bool const live = owner && owner->IsInWorld();
        if (live)
        {
            for (auto const& [lantern, entry] : _stacks)
                Mechanic::Cancel(owner, entry.handle);
            if (_spec.litAura)
                for (Lantern const& l : _book.All())
                    if (Unit* u = LanternUnit(owner->GetMap(), l.key))
                        u->RemoveAurasDueToSpell(_spec.litAura);
        }
        _stacks.clear();
        _book.Clear();
        _assign.clear();
        _clockMs = 0;
        _pollMs = 0;
        _armed = false;
        _dirty = false;
        Publish();
    }
}
