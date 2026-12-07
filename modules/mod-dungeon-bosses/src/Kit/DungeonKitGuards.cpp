/*
 * mod-dungeon-bosses, the shared dungeon kit: GuardRoster (Stormwind Stockade WP KT-S). See DungeonKitGuards.h.
 */

#include "DungeonKitGuards.h"
#include "ArenaGuard.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "Map.h"
#include "MotionMaster.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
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

        Creature* CreatureOn(Map* map, ObjectGuid guid)
        {
            return map && guid ? map->GetCreature(guid) : nullptr;
        }

        bool Live(Creature const* c)
        {
            return c && c->IsInWorld() && c->IsAlive();
        }

        void Attack(Creature* who, Unit* target)
        {
            if (!who || !target)
                return;
            if (CreatureAI* ai = who->AI())
                ai->AttackStart(target);
            else
                who->Attack(target, true);
        }
    }

    GuardRoster::GuardRoster() : _duels(kDuelLengthMs), _cell(std::make_shared<Cell>())
    {
    }

    void GuardRoster::Configure(GuardRosterSpec spec)
    {
        _spec = std::move(spec);
        // A new length applies to duels started from now (the book is rebuilt only when empty).
        if (_duels.Size() == 0)
            _duels = DuelBook(Ms(_spec.duelLength));
    }

    bool GuardRoster::Track(Creature* guard, uint8 trio, GuardState state, uint8 duelCapacity)
    {
        if (!Live(guard) || state == GuardState::Dead)
            return false;
        if (!_book.Add(guard->GetGUID().GetRawValue(), trio, state, duelCapacity))
            return false;
        if (state == GuardState::Free)
        {
            guard->SetFaction(kFactionFree);
            guard->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
            guard->SetImmuneToNPC(false);
            guard->SetReactState(_spec.freeReact);
        }
        else
        {
            guard->SetFaction(kFactionBound);
            guard->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
            guard->SetReactState(REACT_PASSIVE);
        }
        return true;
    }

    Creature* GuardRoster::Summon(Creature* owner, uint32 entry, Position const& at, uint8 trio, GuardState state,
        uint8 duelCapacity)
    {
        if (!owner || !owner->IsInWorld() || !entry)
            return nullptr;
        TempSummon* guard = owner->SummonCreature(entry, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!guard)
            return nullptr;
        guard->SetHomePosition(at);
        if (!Track(guard, trio, state, duelCapacity))
        {
            guard->DespawnOrUnsummon();
            return nullptr;
        }
        return guard;
    }

    void GuardRoster::Forget(Creature* owner, ObjectGuid guard)
    {
        uint64 const key = guard.GetRawValue();
        for (Duel const& d : _duels.EndByGuard(key))
            EndWith(owner, d, DuelEnd::Canceled, false);
        std::erase_if(_pending, [guard](Pending const& p) { return p.guard == guard; });
        _book.Remove(key);
        Publish();
    }

    bool GuardRoster::Bind(Creature* guard)
    {
        if (!Live(guard))
            return false;
        GuardRecord const* g = _book.Find(guard->GetGUID().GetRawValue());
        if (!g || g->state == GuardState::Dead)
            return false;
        _book.SetState(g->key, GuardState::Bound);
        guard->AttackStop();
        guard->CombatStop(true);
        guard->SetFaction(kFactionBound);
        guard->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        guard->SetReactState(REACT_PASSIVE);
        return true;
    }

    bool GuardRoster::Free(Creature* guard)
    {
        if (!Live(guard))
            return false;
        GuardRecord const* g = _book.Find(guard->GetGUID().GetRawValue());
        if (!g || g->state == GuardState::Dead)
            return false;
        _book.SetState(g->key, GuardState::Free);
        guard->SetFaction(kFactionFree);
        guard->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        guard->SetImmuneToNPC(false);
        guard->SetReactState(_spec.freeReact);
        return true;
    }

    void GuardRoster::Place(Creature* guard, Position const& at)
    {
        if (!Live(guard))
            return;
        ObjectGuid const id = guard->GetGUID();
        std::erase_if(_pending, [id](Pending const& p) { return p.guard == id; });
        guard->GetMotionMaster()->Clear(false);
        guard->StopMoving();
        guard->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), at.GetOrientation());
        guard->SetHomePosition(at);
    }

    void GuardRoster::RunTo(Creature* guard, Position const& at, bool run)
    {
        if (!Live(guard))
            return;
        ObjectGuid const id = guard->GetGUID();
        std::erase_if(_pending, [id](Pending const& p) { return p.guard == id; });
        guard->AttackStop();
        guard->SetWalk(!run);
        guard->GetMotionMaster()->MovePoint(kMovePointId, at);
        _pending.push_back({ id, at });
    }

    bool GuardRoster::Arriving(ObjectGuid guard) const
    {
        return std::any_of(_pending.begin(), _pending.end(), [guard](Pending const& p) { return p.guard == guard; });
    }

    void GuardRoster::ShieldFrom(ObjectGuid boss)
    {
        if (boss && !Shields(boss))
            _shielded.push_back(boss);
    }

    void GuardRoster::UnshieldFrom(ObjectGuid boss)
    {
        std::erase(_shielded, boss);
    }

    bool GuardRoster::Shields(ObjectGuid boss) const
    {
        return std::find(_shielded.begin(), _shielded.end(), boss) != _shielded.end();
    }

    void GuardRoster::DropThreat(Creature* boss) const
    {
        if (!Live(boss) || !boss->CanHaveThreatList())
            return;
        Map* map = boss->GetMap();
        ThreatManager& threat = boss->GetThreatMgr();
        for (GuardRecord const& g : _book.All())
        {
            if (g.state == GuardState::Dead)
                continue;
            Creature* guard = CreatureOn(map, ObjectGuid(g.key));
            if (guard && threat.IsThreatenedBy(guard, true) && threat.GetThreat(guard, true) > 0.f)
                threat.ResetThreat(guard);
        }
    }

    bool GuardRoster::Fight(Creature* guard, Unit* target)
    {
        if (!Live(guard) || !target || !target->IsAlive())
            return false;
        GuardRecord const* g = _book.Find(guard->GetGUID().GetRawValue());
        if (!g || g->state != GuardState::Free)
            return false;
        Attack(guard, target);
        return true;
    }

    uint32 GuardRoster::StartDuel(Creature* owner, Creature* guard, Creature* rioter)
    {
        if (!owner || !owner->IsInWorld() || !Live(guard) || !Live(rioter))
            return 0;
        GuardRecord const* g = _book.Find(guard->GetGUID().GetRawValue());
        if (!g || g->state != GuardState::Free)
            return 0;
        bool const first = !_duels.Dueling(g->key);
        uint32 const id = _duels.Start(g->key, rioter->GetGUID().GetRawValue(), _clockMs, g->duelCapacity);
        if (!id)
            return 0;
        if (first)
            Attack(guard, rioter);
        // The rioter holds the guard: a player who wants him off must kill him (ruling 36).
        rioter->GetThreatMgr().AddThreat(guard, 0.f, nullptr, true, true);
        rioter->GetThreatMgr().FixateTarget(guard);
        Attack(rioter, guard);
        if (Duel const* d = _duels.ById(id))
            DrawRing(owner, guard, *d);
        Publish();
        return id;
    }

    bool GuardRoster::EndDuel(Creature* owner, ObjectGuid rioter)
    {
        std::optional<Duel> const d = _duels.EndByRioter(rioter.GetRawValue());
        if (!d)
            return false;
        EndWith(owner, *d, DuelEnd::Canceled, false);
        Publish();
        return true;
    }

    ObjectGuid GuardRoster::PickDuelGuard(Unit const* rioter) const
    {
        if (!rioter || !rioter->IsInWorld())
            return ObjectGuid::Empty;
        Map* map = rioter->GetMap();
        std::vector<DuelCandidate> candidates;
        for (GuardRecord const& g : _book.All())
        {
            if (g.state != GuardState::Free)
                continue;
            Creature* guard = CreatureOn(map, ObjectGuid(g.key));
            if (!Live(guard) || Arriving(guard->GetGUID()))
                continue;
            candidates.push_back({ g.key, g.duelCapacity, guard->GetExactDist2d(rioter) });
        }
        GuardKey const pick = DungeonKit::PickDuelGuard(candidates, _duels);
        return pick ? ObjectGuid(pick) : ObjectGuid::Empty;
    }

    ObjectGuid GuardRoster::OldestDuelRioter() const
    {
        GuardKey const r = _duels.OldestRioter();
        return r ? ObjectGuid(r) : ObjectGuid::Empty;
    }

    BossMechanics::Condition GuardRoster::OldestDuelCondition() const
    {
        std::shared_ptr<Cell const> cell = _cell;
        return BossMechanics::Condition::Custom([cell](Unit const* unit)
        {
            return unit && cell->oldestRioter && unit->GetGUID().GetRawValue() == cell->oldestRioter;
        });
    }

    bool GuardRoster::IsGuard(ObjectGuid guid) const
    {
        return _book.Find(guid.GetRawValue()) != nullptr;
    }

    std::optional<GuardState> GuardRoster::StateOf(ObjectGuid guard) const
    {
        if (GuardRecord const* g = _book.Find(guard.GetRawValue()))
            return g->state;
        return std::nullopt;
    }

    uint8 GuardRoster::TrioOf(ObjectGuid guard) const
    {
        GuardRecord const* g = _book.Find(guard.GetRawValue());
        return g ? g->trio : kNoTrio;
    }

    bool GuardRoster::Dueling(ObjectGuid guard) const
    {
        return _duels.Dueling(guard.GetRawValue());
    }

    uint32 GuardRoster::DuelLeftMs(ObjectGuid guard) const
    {
        std::vector<Duel> const mine = _duels.Of(guard.GetRawValue());
        if (mine.empty())
            return 0;
        uint32 left = _duels.LeftMs(mine.front().id, _clockMs);
        for (Duel const& d : mine)
            left = std::min(left, _duels.LeftMs(d.id, _clockMs));
        return left;
    }

    std::vector<ObjectGuid> GuardRoster::Guards(uint8 trio, std::optional<GuardState> state) const
    {
        std::vector<ObjectGuid> out;
        for (GuardKey const k : _book.Keys(trio, state))
            out.push_back(ObjectGuid(k));
        return out;
    }

    uint32 GuardRoster::Count(uint8 trio, std::optional<GuardState> state) const
    {
        return static_cast<uint32>(_book.Count(trio, state));
    }

    std::vector<ObjectGuid> GuardRoster::IdleFree() const
    {
        std::vector<ObjectGuid> out;
        for (GuardKey const k : _book.Keys(kAnyTrio, GuardState::Free))
            if (!_duels.Dueling(k))
                out.push_back(ObjectGuid(k));
        return out;
    }

    void GuardRoster::Update(Creature* owner, uint32 diff)
    {
        if (!owner || !owner->IsInWorld() || _book.Size() == 0)
            return;
        _clockMs += diff;
        Map* map = owner->GetMap();
        bool const holdOff = HoldingOff(owner);

        // The scripted hit first, then the threat drop, so a hit's threat never survives the tick. None while the
        // group is gone from the owner's fight (R-1-FW M-1).
        if (uint32 const due = _hits.Advance(diff); due && _spec.hitPerSec && !_shielded.empty() && !holdOff)
        {
            for (GuardKey const k : _book.Keys(kAnyTrio, GuardState::Free))
            {
                if (_duels.Dueling(k))
                    continue;
                Creature* guard = CreatureOn(map, ObjectGuid(k));
                if (!Live(guard))
                    continue;
                Unit* victim = guard->GetVictim();
                if (!victim || !victim->IsAlive() || !Shields(victim->GetGUID()))
                    continue;
                float const reach = _spec.hitReach + guard->GetCombatReach() + victim->GetCombatReach();
                if (guard->GetExactDist2d(victim) > reach)
                    continue;
                Unit::DealDamage(guard, victim, _spec.hitPerSec * due, nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NORMAL,
                    nullptr, false);
            }
        }
        // F2: every tick, every named boss.
        for (ObjectGuid const boss : _shielded)
            DropThreat(boss == owner->GetGUID() ? owner : CreatureOn(map, boss));

        _pollMs += diff;
        if (_pollMs < kPollMs)
            return;
        uint32 const elapsed = _pollMs;
        _pollMs = 0;
        Poll(owner, elapsed, holdOff);
    }

    bool GuardRoster::HoldingOff(Creature const* owner) const
    {
        if (!_spec.holdWithoutPlayers || !owner || !Shields(owner->GetGUID()))
            return false;
        return GuardsHoldOff(_spec.holdWithoutPlayers, true, HasPlayerSideInCombat(owner));
    }

    void GuardRoster::Poll(Creature* owner, uint32 /*elapsed*/, bool holdOff)
    {
        Map* map = owner->GetMap();

        // 1. Guards dead or gone: their duels end (the rioters are loose), then onGuardDied.
        for (GuardKey const k : _book.Keys())
        {
            GuardRecord const* g = _book.Find(k);
            if (!g || g->state == GuardState::Dead)
                continue;
            if (Live(CreatureOn(map, ObjectGuid(k))))
                continue;
            uint8 const trio = g->trio;
            _book.SetState(k, GuardState::Dead);
            for (Duel const& d : _duels.EndByGuard(k))
                EndWith(owner, d, DuelEnd::GuardDied, true);
            std::erase_if(_pending, [k](Pending const& p) { return p.guard.GetRawValue() == k; });
            if (_spec.onGuardDied)
                _spec.onGuardDied(ObjectGuid(k), trio);
        }

        // 2. Rioters dead or gone: the guard is free again.
        std::vector<Duel> const live = _duels.All();
        for (Duel const& d : live)
        {
            if (Live(CreatureOn(map, ObjectGuid(d.rioter))))
                continue;
            if (std::optional<Duel> const ended = _duels.EndByRioter(d.rioter))
                EndWith(owner, *ended, DuelEnd::RioterDied, true);
        }

        // 3. Timers run out: the guard dies (ruling 36).
        for (Duel const& d : _duels.Expired(_clockMs))
        {
            EndWith(owner, d, DuelEnd::TimedOut, true);
            if (!_spec.killOnTimeout)
                continue;
            Creature* guard = CreatureOn(map, ObjectGuid(d.guard));
            GuardRecord const* g = _book.Find(d.guard);
            if (!g || g->state == GuardState::Dead)
                continue;
            uint8 const trio = g->trio;
            _book.SetState(d.guard, GuardState::Dead);
            for (Duel const& other : _duels.EndByGuard(d.guard))
                EndWith(owner, other, DuelEnd::GuardDied, true);
            if (Live(guard))
            {
                Creature* rioter = CreatureOn(map, ObjectGuid(d.rioter));
                Unit::Kill(Live(rioter) ? static_cast<Unit*>(rioter) : static_cast<Unit*>(guard), guard);
            }
            if (_spec.onGuardDied)
                _spec.onGuardDied(ObjectGuid(d.guard), trio);
        }

        // 4. RunTo arrivals: the spot becomes home.
        std::vector<Pending> const pending = _pending;
        for (Pending const& p : pending)
        {
            Creature* guard = CreatureOn(map, p.guard);
            if (!Live(guard))
            {
                std::erase_if(_pending, [&p](Pending const& q) { return q.guard == p.guard; });
                continue;
            }
            if (guard->GetExactDist2d(p.at.GetPositionX(), p.at.GetPositionY()) > _spec.arriveYd)
                continue;
            std::erase_if(_pending, [&p](Pending const& q) { return q.guard == p.guard; });
            guard->SetHomePosition(p.at);
            if (_spec.onArrive)
                _spec.onArrive(guard);
        }

        // 5. Re-aim: a dueling guard on his rioter, an idle free guard on the nearest named boss in combat; a rioter
        // that lost its target back on its guard.
        for (GuardKey const k : _book.Keys(kAnyTrio, GuardState::Free))
        {
            Creature* guard = CreatureOn(map, ObjectGuid(k));
            if (!Live(guard) || Arriving(guard->GetGUID()))
                continue;
            Unit* victim = guard->GetVictim();
            std::vector<Duel> const mine = _duels.Of(k);
            if (!mine.empty())
            {
                for (Duel const& d : mine)
                {
                    Creature* rioter = CreatureOn(map, ObjectGuid(d.rioter));
                    if (Live(rioter) && !rioter->GetVictim())
                        Attack(rioter, guard);
                }
                bool onRioter = false;
                for (Duel const& d : mine)
                    if (victim && victim->GetGUID().GetRawValue() == d.rioter)
                        onRioter = true;
                if (!onRioter)
                    if (Creature* first = CreatureOn(map, ObjectGuid(mine.front().rioter)); Live(first))
                        Attack(guard, first);
                continue;
            }
            if (!_spec.autoEngage || holdOff || (victim && victim->IsAlive()))
                continue;
            Creature* best = nullptr;
            float bestDist = 0.f;
            for (ObjectGuid const b : _shielded)
            {
                Creature* boss = b == owner->GetGUID() ? owner : CreatureOn(map, b);
                if (!Live(boss) || !boss->IsInCombat())
                    continue;
                float const d = guard->GetExactDist2d(boss);
                if (!best || d < bestDist)
                {
                    best = boss;
                    bestDist = d;
                }
            }
            if (best)
                Attack(guard, best);
        }

        Publish();
    }

    void GuardRoster::EndWith(Creature* owner, Duel const& d, DuelEnd why, bool notify)
    {
        CancelRing(owner, d.id);
        Map* map = owner && owner->IsInWorld() ? owner->GetMap() : nullptr;
        Creature* guard = CreatureOn(map, ObjectGuid(d.guard));
        Creature* rioter = CreatureOn(map, ObjectGuid(d.rioter));
        if (Live(rioter) && why != DuelEnd::RioterDied)
            rioter->GetThreatMgr().ClearFixate();
        if (notify && _spec.onDuelEnd)
            _spec.onDuelEnd(Live(guard) ? guard : nullptr, Live(rioter) ? rioter : nullptr, why);
    }

    void GuardRoster::DrawRing(Creature* owner, Creature* guard, Duel const& d)
    {
        if (!_spec.duelRing || !guard)
            return;
        uint32 const left = _duels.LeftMs(d.id, _clockMs);
        if (!left)
            return;
        float const step = static_cast<float>(d.slot) * _spec.ringStepYd;
        BossMechanics::MechanicRef ref = Mechanic::Donut(owner, BossMechanics::Anchor(static_cast<Unit const*>(guard)),
            _spec.ringInner + step, _spec.ringOuter + step, Milliseconds(left));
        if (!ref.IsValid())
            return;
        // Decoy (in the registering statement): drawn like a real donut, hits nobody, bots never see it.
        ref.Decoy().Color(_spec.ringColor);
        if (_spec.tag)
            ref.Tag(_spec.tag);
        _rings.emplace_back(d.id, ref.Handle());
    }

    void GuardRoster::CancelRing(Creature* owner, uint32 duelId)
    {
        auto it = std::find_if(_rings.begin(), _rings.end(), [duelId](auto const& r) { return r.first == duelId; });
        if (it == _rings.end())
            return;
        BossMechanics::MechanicHandle const h = it->second;
        _rings.erase(it);
        if (owner && owner->IsInWorld())
            Mechanic::Cancel(owner, h);
    }

    void GuardRoster::Publish()
    {
        _cell->oldestRioter = _duels.OldestRioter();
    }

    void GuardRoster::Clear(Creature* owner, bool despawn)
    {
        for (auto const& [id, h] : _rings)
            if (owner && owner->IsInWorld())
                Mechanic::Cancel(owner, h);
        _rings.clear();
        Map* map = owner && owner->IsInWorld() ? owner->GetMap() : nullptr;
        for (Duel const& d : _duels.All())
            if (Creature* rioter = CreatureOn(map, ObjectGuid(d.rioter)); Live(rioter))
                rioter->GetThreatMgr().ClearFixate();
        if (despawn && map)
            for (GuardRecord const& g : _book.All())
                if (Creature* guard = CreatureOn(map, ObjectGuid(g.key)))
                    guard->DespawnOrUnsummon();
        _duels.Clear();
        _book.Clear();
        _pending.clear();
        _shielded.clear();
        _hits.Reset();
        _clockMs = 0;
        _pollMs = 0;
        Publish();
    }
}
