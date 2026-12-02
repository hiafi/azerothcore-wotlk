/*
 * mod-dungeon-bosses, the shared dungeon kit: a swap rotation with a threat handover (DungeonKitSwap.h, Uldaman
 * WP-KT-U). The rise and fade shape follows Blackrock Depths' the Seven (boss_the_seven_rework.cpp, Rise and
 * BecomeShade); the threat handover is new (the Seven wipe a fading ghost's threat and the rising one picks its
 * own top threat).
 */

#include "DungeonKitSwap.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "StringFormat.h"
#include "ThreatManager.h"
#include "Unit.h"
#include <algorithm>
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

        void Say(SwapRotationSpec const& spec, char const* what, std::string const& detail)
        {
            LogMechanic(spec.dungeon, spec.boss, (std::string(spec.name) + "-" + what).c_str(), detail);
        }

        bool InFight(Player* p)
        {
            return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster();
        }

        std::string NameOf(Creature const* c)
        {
            return c ? c->GetName() : std::string("none");
        }

        // The highest available entry on `who`'s list (nullptr: none).
        Unit* TopThreat(Creature* who)
        {
            Unit* best = nullptr;
            float bestThreat = -1.f;
            for (ThreatReference const* ref : who->GetThreatMgr().GetUnsortedThreatList())
            {
                Unit* victim = ref->GetVictim();
                if (!victim || !victim->IsAlive() || !ref->IsAvailable())
                    continue;
                if (ref->GetThreat() > bestThreat)
                {
                    best = victim;
                    bestThreat = ref->GetThreat();
                }
            }
            return best;
        }
    }

    // -----------------------------------------------------------------------------------------------------------------
    // Threat
    // -----------------------------------------------------------------------------------------------------------------

    uint32 AddFightPlayersAtZero(Creature* who, Creature* fight)
    {
        if (!who || !who->IsAlive() || !who->IsInWorld() || !who->CanHaveThreatList())
            return 0;
        uint32 added = 0;
        for (auto const& ref : who->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!InFight(p))
                continue;
            bool const fighting = who->IsInCombatWith(p) || who->GetThreatMgr().IsThreatenedBy(p, true)
                || (fight && fight->IsInWorld() && fight->GetMap() == who->GetMap()
                    && (fight->IsInCombatWith(p) || fight->GetThreatMgr().IsThreatenedBy(p, true)));
            if (!fighting || who->GetThreatMgr().IsThreatenedBy(p, true))
                continue;
            who->GetThreatMgr().AddThreat(p, 0.f, nullptr, true, true);
            ++added;
        }
        return added;
    }

    uint32 HandOverThreat(Creature* from, Creature* to, HandOverOptions const& options)
    {
        if (!from || !to || from == to || !from->IsInWorld() || !to->IsInWorld() || from->GetMap() != to->GetMap()
            || !to->IsAlive() || !to->CanHaveThreatList())
            return 0;

        // The outgoing list, read before anything changes (pets and guardians too: they hold threat like players).
        std::vector<std::pair<ObjectGuid, float>> list;
        for (ThreatReference const* ref : from->GetThreatMgr().GetUnsortedThreatList())
            if (Unit* victim = ref->GetVictim())
                list.emplace_back(victim->GetGUID(), ref->GetThreat());

        // Every fight player at 0 first (never one entry), then the newcomer's own values cleared and the copy.
        AddFightPlayersAtZero(to, from);
        ThreatManager& mgr = to->GetThreatMgr();
        mgr.ResetAllThreat();
        uint32 copied = 0;
        for (auto const& [guid, threat] : list)
        {
            Unit* victim = ObjectAccessor::GetUnit(*to, guid);
            if (!victim || !victim->IsAlive() || !victim->IsInWorld() || victim->GetMap() != to->GetMap())
                continue;
            mgr.AddThreat(victim, threat, nullptr, true, true);
            ++copied;
        }

        if (options.resetFrom && from->IsAlive())
        {
            AddFightPlayersAtZero(from, to);
            from->GetThreatMgr().ResetAllThreat();
        }
        if (options.attack && to->IsAIEnabled)
            if (Unit* top = TopThreat(to))
                to->AI()->AttackStart(top);
        return copied;
    }

    // -----------------------------------------------------------------------------------------------------------------
    // Rotation
    // -----------------------------------------------------------------------------------------------------------------

    int SwapRotation::IndexOf(ObjectGuid member) const
    {
        for (std::size_t i = 0; i < _spec.members.size(); ++i)
            if (_spec.members[i] == member)
                return static_cast<int>(i);
        return -1;
    }

    Creature* SwapRotation::Member(Creature* owner, uint8 i) const
    {
        if (!owner || i >= _spec.members.size() || !owner->IsInWorld())
            return nullptr;
        Creature* c = owner->GetMap()->GetCreature(_spec.members[i]);
        return c && c->IsInWorld() ? c : nullptr;
    }

    ObjectGuid SwapRotation::ActiveMember() const
    {
        return _active && _clock.Active() < _spec.members.size() ? _spec.members[_clock.Active()] : ObjectGuid::Empty;
    }

    ObjectGuid SwapRotation::NextMember() const
    {
        return _active && _clock.Next() < _spec.members.size() ? _spec.members[_clock.Next()] : ObjectGuid::Empty;
    }

    uint8 SwapRotation::SpotOf(ObjectGuid member) const
    {
        int const i = IndexOf(member);
        return _active && i >= 0 ? _clock.SpotOf(static_cast<uint8>(i)) : SwapClock::kNoSpot;
    }

    uint8 SwapRotation::PickIncoming(Creature* owner) const
    {
        uint8 const n = _clock.Count();
        for (uint8 k = 1; k < n; ++k)
        {
            uint8 const i = static_cast<uint8>((_clock.Active() + k) % n);
            if (Creature* c = Member(owner, i))
                if (c->IsAlive())
                    return i;
        }
        return SwapClock::kNoSpot;
    }

    void SwapRotation::SendOutBack(Creature* owner, Creature* member, uint8 index)
    {
        if (!member || !member->IsAlive())
            return;
        if (_spec.passiveOutBack)
        {
            if (member->HasUnitState(UNIT_STATE_CASTING))
                member->InterruptNonMeleeSpells(false);
            member->AttackStop();
            member->SetReactState(REACT_PASSIVE);
        }
        AddFightPlayersAtZero(member, owner);
        uint8 const spot = _clock.SpotOf(index);
        std::optional<Position> at;
        if (_spec.spotOf)
            at = _spec.spotOf(member, spot);
        else if (spot < _spec.outBack.size())
            at = _spec.outBack[spot];
        if (at)
        {
            member->GetMotionMaster()->Clear(false);
            member->GetMotionMaster()->MovePoint(kPointOutBack, *at);
        }
    }

    void SwapRotation::BringIn(Creature* member)
    {
        if (!member || !member->IsAlive())
            return;
        member->SetReactState(REACT_AGGRESSIVE);
        if (member->GetMotionMaster()->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE)
            member->GetMotionMaster()->Clear(false);
        if (member->IsAIEnabled)
            if (Unit* top = TopThreat(member))
                member->AI()->AttackStart(top);
    }

    bool SwapRotation::Start(Creature* owner, SwapRotationSpec spec)
    {
        Stop(owner);
        if (!owner || !owner->IsInWorld() || spec.members.size() < 2 || spec.members.size() > 0xFE)
            return false;
        _spec = std::move(spec);
        uint32 alive = 0;
        for (uint8 i = 0; i < _spec.members.size(); ++i)
            if (Creature* c = Member(owner, i))
                if (c->IsAlive())
                    ++alive;
        if (alive < 2)
            return false;
        _clock = SwapClock(static_cast<uint8>(_spec.members.size()), MsOf(_spec.period), MsOf(_spec.first),
            MsOf(_spec.callAhead));
        _active = true;
        _keepLeftMs = kKeepInFightMs;

        Creature* first = Member(owner, 0);
        for (uint8 i = 1; i < _spec.members.size(); ++i)
        {
            Creature* m = Member(owner, i);
            if (first && m && _spec.handOverThreat)
                AddFightPlayersAtZero(first, m);
            SendOutBack(owner, m, i);
        }
        if (first)
        {
            AddFightPlayersAtZero(first, owner);
            BringIn(first);
        }
        Say(_spec, "start", Acore::StringFormat("members={} active={} period={}ms first={}ms", _spec.members.size(),
            NameOf(first), _clock.PeriodMs(), _clock.LeftMs()));
        return true;
    }

    void SwapRotation::Update(Creature* owner, uint32 diff)
    {
        if (!_active || !owner || !owner->IsInWorld())
            return;
        uint8 const events = _clock.Advance(diff);
        if (events & SwapClock::kCall)
        {
            Creature* outgoing = Member(owner, _clock.Active());
            Creature* incoming = Member(owner, _clock.Next());
            Say(_spec, "call", Acore::StringFormat("out={} in={} in={}ms", NameOf(outgoing), NameOf(incoming),
                _clock.LeftMs()));
            if (_spec.onCall)
                _spec.onCall(owner, outgoing, incoming);
            if (!_active)
                return;     // the callback stopped the rotation
        }
        if (_clock.SwapDue())
        {
            uint8 const incoming = PickIncoming(owner);
            Creature* out = Member(owner, _clock.Active());
            Creature* in = incoming == SwapClock::kNoSpot ? nullptr : Member(owner, incoming);
            bool const held = _spec.canSwap && in && !_spec.canSwap(out, in);
            if (!_active)
                return;
            if (incoming == SwapClock::kNoSpot)
                _clock.Delay(_clock.PeriodMs());    // nobody to bring in: the active one keeps the turn
            else if (!held || _clock.OverdueMs() >= MsOf(_spec.maxHold))
                DoSwap(owner, incoming, held ? "forced" : "timer");
            if (!_active)
                return;
        }
        if (diff >= _keepLeftMs)
        {
            _keepLeftMs = kKeepInFightMs;
            KeepInFight(owner);
        }
        else
            _keepLeftMs -= diff;
    }

    bool SwapRotation::DoSwap(Creature* owner, uint8 incoming, char const* why)
    {
        Creature* out = Member(owner, _clock.Active());
        Creature* in = Member(owner, incoming);
        if (!in || !in->IsAlive())
            return false;
        uint32 const overdue = _clock.OverdueMs();
        uint32 copied = 0;
        if (_spec.handOverThreat && out && out->IsAlive())
            copied = HandOverThreat(out, in, { .resetFrom = true, .attack = false });
        uint8 const outIndex = _clock.Commit(incoming);
        SendOutBack(owner, out, outIndex);
        BringIn(in);
        Say(_spec, "swap", Acore::StringFormat("n={} out={} in={} threat={} spot={} why={} late={}ms", _clock.Swaps(),
            NameOf(out), NameOf(in), copied, int32(_clock.SpotOf(outIndex) == SwapClock::kNoSpot ? -1
            : _clock.SpotOf(outIndex)), why, overdue));
        if (_spec.onSwap)
            _spec.onSwap(owner, in, out, _clock.Swaps());
        return true;
    }

    bool SwapRotation::SwapNow(Creature* owner, ObjectGuid incoming)
    {
        if (!_active || !owner || !owner->IsInWorld())
            return false;
        uint8 index = SwapClock::kNoSpot;
        if (incoming.IsEmpty())
            index = PickIncoming(owner);
        else if (int const i = IndexOf(incoming); i >= 0 && static_cast<uint8>(i) != _clock.Active())
            index = static_cast<uint8>(i);
        if (index == SwapClock::kNoSpot)
            return false;
        return DoSwap(owner, index, "now");
    }

    void SwapRotation::SetPeriod(Milliseconds period)
    {
        _clock.SetPeriod(MsOf(period));
    }

    void SwapRotation::Delay(Milliseconds delay)
    {
        if (_active)
            _clock.Delay(MsOf(delay));
    }

    void SwapRotation::KeepInFight(Creature* owner)
    {
        Creature* active = Member(owner, _clock.Active());
        for (uint8 i = 0; i < _spec.members.size(); ++i)
            if (Creature* m = Member(owner, i))
                if (m->IsAlive())
                    AddFightPlayersAtZero(m, active ? active : owner);
    }

    void SwapRotation::Stop(Creature* /*owner*/)
    {
        if (_active)
            Say(_spec, "stop", Acore::StringFormat("swaps={}", _clock.Swaps()));
        _active = false;
        _keepLeftMs = 0;
    }
}
