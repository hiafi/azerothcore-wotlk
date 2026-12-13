/*
 * Razorfen Downs, the climb's engine half (RazorfenDownsClimb.h; KT-RFD, F66 and F67). Mirrored stock code (AGENTS.md
 * credit rule): none.
 */

#include "RazorfenDownsClimb.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Unit.h"
#include <utility>

namespace RazorfenDownsKit
{
    using DungeonKit::kLogCategory;

    namespace
    {
        bool Counts(Player const* p, Creature const* owner, bool includeGameMasters)
        {
            return p && p->IsInWorld() && p->IsAlive() && p->GetMap() == owner->GetMap()
                && (includeGameMasters || !p->IsGameMaster());
        }
    }

    bool Climb::Begin(Creature* owner, ClimbSpec spec)
    {
        if (!owner || !owner->IsInWorld() || _tracker.Active())
            return false;
        _spec = std::move(spec);
        if (!_tracker.Begin(_spec.tuning))
            return false;
        LOG_INFO(kLogCategory, "{} warn ms={} landing=({:.1f}, {:.1f}, {:.1f})", _spec.logPrefix,
            _spec.tuning.warnMs, _spec.landing.GetPositionX(), _spec.landing.GetPositionY(),
            _spec.landing.GetPositionZ());
        if (_spec.onWarn)
            _spec.onWarn(owner);
        return true;
    }

    void Climb::CastDown(Creature* owner)
    {
        std::vector<uint64> landed;
        std::vector<ObjectGuid> players;
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!Counts(p, owner, _spec.includeGameMasters))
                continue;
            players.push_back(p->GetGUID());
        }
        for (ObjectGuid const& g : players)
        {
            Player* p = ObjectAccessor::GetPlayer(*owner, g);
            if (!p)
                continue;
            if (_spec.castDownSpell)
                owner->CastSpell(p, _spec.castDownSpell, true);
            p->NearTeleportTo(_spec.landing.GetPositionX(), _spec.landing.GetPositionY(),
                _spec.landing.GetPositionZ(), _spec.landing.GetOrientation());
            landed.push_back(g.GetRawValue());
        }
        _tracker.Land(landed);
        if (_spec.guard && !_paused)
        {
            _spec.guard->Pause(owner, _spec.guardPauseReason, "pause climb");
            _paused = true;
        }
        SetOut(owner, true);
        LOG_INFO(kLogCategory, "{} cast-down players={}", _spec.logPrefix, landed.size());
        for (ObjectGuid const& g : players)
            if (Player* p = ObjectAccessor::GetPlayer(*owner, g))
                if (_spec.onLand)
                    _spec.onLand(owner, p);
    }

    void Climb::Update(Creature* owner, uint32 diff)
    {
        if (!owner || !_tracker.Active())
            return;

        std::vector<ClimberView> view;
        bool anyoneInReach = false;
        if (_tracker.Phase() == ClimbPhase::Climbing)
        {
            for (uint64 raw : _tracker.Climbing())
            {
                ClimberView v;
                v.guid = raw;
                Player* p = ObjectAccessor::GetPlayer(*owner, ObjectGuid(raw));
                v.present = p && p->IsInWorld() && p->IsAlive() && p->GetMap() == owner->GetMap();
                v.arrived = v.present && _spec.arrival.Contains(DungeonKit::PlaneOf(p), p->GetPositionZ());
                view.push_back(v);
            }
            for (auto const& ref : owner->GetMap()->GetPlayers())
            {
                Player* p = ref.GetSource();
                if (Counts(p, owner, _spec.includeGameMasters) && owner->GetDistance(p) <= _spec.tuning.reachYd)
                {
                    anyoneInReach = true;
                    break;
                }
            }
        }

        ClimbReport const r = _tracker.Update(diff, view, anyoneInReach);
        if (r.castDown)
        {
            CastDown(owner);
            return;
        }

        if (_spec.stackSpell)
            for (uint64 raw : r.stack)
                if (Player* p = ObjectAccessor::GetPlayer(*owner, ObjectGuid(raw)))
                    DungeonKit::AddStacks(p, _spec.stackSpell, 1, owner);
        for (uint64 raw : r.arrived)
        {
            ObjectGuid const g(raw);
            ClearStacks(owner, g);
            LOG_INFO(kLogCategory, "{} arrive player={} ms={}", _spec.logPrefix, g.ToString(), _tracker.ClimbMs());
            if (Player* p = ObjectAccessor::GetPlayer(*owner, g))
                if (_spec.onArrive)
                    _spec.onArrive(owner, p);
        }
        for (uint64 raw : r.dropped)
        {
            ClearStacks(owner, ObjectGuid(raw));
            LOG_INFO(kLogCategory, "{} drop player={}", _spec.logPrefix, ObjectGuid(raw).ToString());
        }
        if (r.resumed)
        {
            SetOut(owner, false);
            Player* first = nullptr;
            if (!r.timedOut || anyoneInReach)
                for (auto const& ref : owner->GetMap()->GetPlayers())
                {
                    Player* p = ref.GetSource();
                    if (Counts(p, owner, _spec.includeGameMasters) && owner->GetDistance(p) <= _spec.tuning.reachYd)
                    {
                        first = p;
                        break;
                    }
                }
            LOG_INFO(kLogCategory, "{} resume first={} ms={}", _spec.logPrefix, first ? first->GetName() : "none",
                _tracker.ClimbMs());
            if (_spec.onResume)
                _spec.onResume(owner, first);
        }
        if (r.ended)
        {
            uint32 const landed = static_cast<uint32>(_tracker.Landed().size());
            uint32 const arrived = _tracker.ArrivedCount();
            // Stacks on whoever the safety left on the ramp go with the climb.
            if (r.timedOut)
                for (uint64 raw : _tracker.Landed())
                    ClearStacks(owner, ObjectGuid(raw));
            Finish(owner);
            LOG_INFO(kLogCategory, "{} end landed={} arrived={} timed-out={}", _spec.logPrefix, landed, arrived,
                r.timedOut ? 1 : 0);
            if (_spec.onEnd)
                _spec.onEnd(owner, landed, arrived, r.timedOut);
        }
    }

    void Climb::ClearStacks(Creature* owner, ObjectGuid player)
    {
        if (!_spec.stackSpell || !owner)
            return;
        if (Player* p = ObjectAccessor::GetPlayer(*owner, player))
            p->RemoveAurasDueToSpell(_spec.stackSpell);
    }

    void Climb::SetOut(Creature* owner, bool out)
    {
        if (!_spec.untargetableWhileOut || !owner)
            return;
        if (out && !owner->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
        {
            owner->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
            _setUnselectable = true;
        }
        else if (!out && _setUnselectable)
        {
            owner->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
            _setUnselectable = false;
        }
    }

    void Climb::Finish(Creature* owner)
    {
        if (_paused && _spec.guard)
            _spec.guard->Resume(owner, _spec.guardPauseReason, "resume climb");
        _paused = false;
        SetOut(owner, false);
    }

    void Climb::Stop(Creature* owner)
    {
        bool const was = _tracker.Active() || _paused || _setUnselectable;
        if (owner)
            for (uint64 raw : _tracker.Landed())
                ClearStacks(owner, ObjectGuid(raw));
        _tracker.Reset();
        Finish(owner);
        if (was && owner)
            LOG_INFO(kLogCategory, "{} stop", _spec.logPrefix);
    }
}
