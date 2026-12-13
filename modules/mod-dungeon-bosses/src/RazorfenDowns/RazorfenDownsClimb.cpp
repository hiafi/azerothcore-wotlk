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
#include <algorithm>
#include <utility>

namespace RazorfenDownsKit
{
    using DungeonKit::kLogCategory;

    namespace
    {
        // Who the climb takes (the cast-down, the reach test): living players on the map in the fight (R-1-C m-2:
        // on his threat list, so a bystander at the entrance is never cast down). A GM with .gm on counts only with
        // includeGameMasters (the `.dbtest` cast-down), and then without the fight test. `includeOffline` (RF-1 M1):
        // the cast-down takes an offline reference too (Feign Death or Vanish on the 2 s yell keeps the reference at
        // 0 threat, offline), so nobody skips the climb; the reach test takes only an online one.
        bool Counts(Player const* p, Creature const* owner, bool includeGameMasters, bool includeOffline)
        {
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->GetMap() != owner->GetMap())
                return false;
            if (p->IsGameMaster())
                return includeGameMasters;
            if (!owner->CanHaveThreatList())
                return owner->IsInCombatWith(p);
            return owner->GetThreatMgr().IsThreatenedBy(p, includeOffline);
        }

        // D6H request 2: falling or jumping (a client jump, a fall, a knockback, a server jump).
        bool Airborne(Player const* p)
        {
            return p->HasUnitMovementFlag(MOVEMENTFLAG_FALLING | MOVEMENTFLAG_FALLING_FAR)
                || p->HasUnitState(UNIT_STATE_JUMPING) || p->IsFalling();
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
        // Every climber lands in the tracker now (its clock starts; the climb cannot end while one waits); a player
        // in the air waits in the queue (D6H request 2) and is teleported by SendDue once it is down.
        std::vector<uint64> landed;
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (Counts(p, owner, _spec.includeGameMasters, /*includeOffline*/ true))
                landed.push_back(p->GetGUID().GetRawValue());
        }
        _tracker.Land(landed);
        _queue.Start(landed, _spec.tuning.airborneRetryMs);
        if (_spec.guard && !_paused)
        {
            _spec.guard->Pause(owner, _spec.guardPauseReason, "pause climb");
            _paused = true;
        }
        SetOut(owner, true);
        uint32 const sent = SendDue(owner, 0);
        LOG_INFO(kLogCategory, "{} cast-down players={} sent={} airborne={}", _spec.logPrefix, landed.size(), sent,
            _queue.List().size());
    }

    uint32 Climb::SendDue(Creature* owner, uint32 diff)
    {
        if (_queue.Empty())
            return 0;
        std::vector<uint64> airborne;
        std::vector<uint64> gone;
        for (uint64 raw : _queue.List())
        {
            Player* p = ObjectAccessor::GetPlayer(*owner, ObjectGuid(raw));
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->GetMap() != owner->GetMap())
                gone.push_back(raw);        // the tracker drops it (absent from the view)
            else if (Airborne(p))
                airborne.push_back(raw);
        }
        for (uint64 raw : gone)
            _queue.Drop(raw);
        uint32 sent = 0;
        for (uint64 raw : _queue.Due(diff, airborne))
        {
            Player* p = ObjectAccessor::GetPlayer(*owner, ObjectGuid(raw));
            if (!p)
                continue;
            if (_spec.castDownSpell)
                owner->CastSpell(p, _spec.castDownSpell, true);
            p->NearTeleportTo(_spec.landing.GetPositionX(), _spec.landing.GetPositionY(),
                _spec.landing.GetPositionZ(), _spec.landing.GetOrientation());
            ++sent;
            if (diff)
                LOG_INFO(kLogCategory, "{} cast-down late player={} airborne={}", _spec.logPrefix, p->GetName(),
                    std::find(airborne.begin(), airborne.end(), raw) != airborne.end() ? 1 : 0);
            if (_spec.onLand)
                _spec.onLand(owner, p);
        }
        return sent;
    }

    void Climb::Update(Creature* owner, uint32 diff)
    {
        if (!owner || !_tracker.Active())
            return;

        std::vector<ClimberView> view;
        bool anyoneInReach = false;
        if (_tracker.Phase() == ClimbPhase::Climbing)
        {
            SendDue(owner, diff);       // D6H request 2: the cast-down of whoever was in the air
            for (uint64 raw : _tracker.Climbing())
            {
                ClimberView v;
                v.guid = raw;
                Player* p = ObjectAccessor::GetPlayer(*owner, ObjectGuid(raw));
                v.present = p && p->IsInWorld() && p->IsAlive() && p->GetMap() == owner->GetMap();
                // Still waiting to be cast down: it stands in the summit, but has not climbed it.
                v.arrived = v.present && !_queue.Waiting(raw)
                    && _spec.arrival.Contains(DungeonKit::PlaneOf(p), p->GetPositionZ());
                view.push_back(v);
            }
            for (auto const& ref : owner->GetMap()->GetPlayers())
            {
                Player* p = ref.GetSource();
                if (InReach(owner, p))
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
            // User #56 C (rule 119; R-1-C m-1): the guard resumes at the first arrival, once, so the switch turns him
            // to that player (the spec's "alone with whoever arrived"). Its nobody-inside evade stays held until the
            // climb ends (Finish): a lone arrival's death while the rest still climb must not reset the fight.
            if (_paused && _spec.guard)
            {
                _spec.guard->HoldNoTargetEvade(owner, _spec.guardPauseReason, "hold evade climb");
                _evadeHeld = true;
                _spec.guard->Resume(owner, _spec.guardPauseReason, "resume climb reach");
                _paused = false;
            }
            SetOut(owner, false);
            Player* first = nullptr;
            if (!r.timedOut || anyoneInReach)
                for (auto const& ref : owner->GetMap()->GetPlayers())
                {
                    Player* p = ref.GetSource();
                    if (InReach(owner, p))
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

    bool Climb::InReach(Creature* owner, Player* p) const
    {
        // A player still waiting to be cast down (in the air at the summit) is not back in reach.
        return Counts(p, owner, _spec.includeGameMasters, /*includeOffline*/ false)
            && !_queue.Waiting(p->GetGUID().GetRawValue())
            && owner->GetDistance(p) <= _spec.tuning.reachYd;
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
        if (_evadeHeld && _spec.guard)
            _spec.guard->ReleaseNoTargetEvade(owner, _spec.guardPauseReason, "release evade climb");
        _evadeHeld = false;
        _queue.Clear();
        SetOut(owner, false);
    }

    void Climb::Stop(Creature* owner)
    {
        bool const was = _tracker.Active() || _paused || _evadeHeld || _setUnselectable;
        if (owner)
            for (uint64 raw : _tracker.Landed())
                ClearStacks(owner, ObjectGuid(raw));
        _tracker.Reset();
        Finish(owner);
        if (was && owner)
            LOG_INFO(kLogCategory, "{} stop", _spec.logPrefix);
    }
}
