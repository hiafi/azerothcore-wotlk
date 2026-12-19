/*
 * mod-dungeon-bosses, the shared dungeon kit: DungeonKitDreamWake.h's engine half (DreamStandIns; Sunken Temple KT-ST,
 * F50). Mirrored stock code (AGENTS.md credit rule): none; the touch is the kit's MovingTouch (Blackfathom Deeps
 * KT-BFD), the wake the kit's DreamWorld (Wailing Caverns KT-WC).
 */

#include "DungeonKitDreamWake.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitDream.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WorldSession.h"
#include <string>

namespace DungeonKit
{
    namespace
    {
        // A bot (no session, or its socket closed): the kit's ObjectJobs and DreamPortal rule.
        bool IsBot(Player const* p)
        {
            WorldSession* session = p ? p->GetSession() : nullptr;
            return !session || session->IsSocketClosed();
        }

        void Say(StandInSpec const& spec, char const* what, std::string const& detail)
        {
            LogMechanic(spec.dungeon, spec.boss, (std::string("stand-in-") + what).c_str(), detail);
        }
    }

    void DreamStandIns::Start(Creature* owner, StandInSpec spec)
    {
        Clear(owner);
        _spec = std::move(spec);
        MovingTouchSpec touch;
        touch.radius = _spec.radius;
        touch.zBand = _spec.zBand;
        touch.pollMs = _spec.pollMs;
        touch.consume = true;
        touch.onePerPlayer = true;
        bool const humansOnly = _spec.humansOnly;
        auto const base = _spec.eligible;
        touch.eligible = [humansOnly, base](Player* who)
        {
            StandInToucher t;
            t.dreaming = IsDreaming(who);
            t.bot = IsBot(who);
            return StandInMayTouch(t, humansOnly) && (!base || base(who));
        };
        // Queued only: the wake runs after the touch poll (Update), never inside MovingTouch's callback.
        touch.onTouch = [this](Creature* /*owner*/, Creature* unit, Player* who)
        {
            _touched.emplace_back(unit->GetGUID(), who->GetGUID());
        };
        touch.dungeon = _spec.dungeon;
        touch.boss = _spec.boss;
        touch.name = "stand-in";
        _touch.Start(std::move(touch));
        _pollLeftMs = _spec.pollMs;
        _wakes = 0;
        _active = true;
    }

    Creature* DreamStandIns::Add(Creature* owner, Player* dreamer)
    {
        if (!_active || !_spec.entry || !owner || !owner->IsInWorld() || !IsPresent(owner, dreamer)
            || _byDreamer.count(dreamer->GetGUID()))
            return nullptr;
        TempSummon* standIn = owner->SummonCreature(_spec.entry, dreamer->GetPosition(), TEMPSUMMON_MANUAL_DESPAWN);
        if (!standIn)
        {
            Say(_spec, "failed", Acore::StringFormat("entry={} dreamer={}", _spec.entry, dreamer->GetName()));
            return nullptr;
        }
        // JustSummoned-safe (rule 146, RB-155): never a target, never in a fight, never walks.
        standIn->SetPhaseMask(_spec.awakePhase ? _spec.awakePhase : kAwakePhase, true);
        standIn->SetReactState(REACT_PASSIVE);
        standIn->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        standIn->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        standIn->SetImmuneToAll(true);
        standIn->SetControlled(true, UNIT_STATE_ROOT);
        // A BossAI owner's JustSummoned (inside SummonCreature, before the flags above) may have zoned it in: undo it.
        standIn->AttackStop();
        standIn->CombatStop(true);
        standIn->GetMotionMaster()->Clear();
        standIn->GetMotionMaster()->MoveIdle();
        if (_spec.mirrorLook)
            standIn->SetDisplayId(dreamer->GetDisplayId());
        if (_spec.sleep)
            standIn->SetStandState(UNIT_STAND_STATE_SLEEP);
        if (_spec.look && sSpellMgr->GetSpellInfo(_spec.look))
            standIn->CastSpell(standIn, _spec.look, true);
        _byDreamer[dreamer->GetGUID()] = standIn->GetGUID();
        _touch.Add(standIn, _spec.radius);
        Say(_spec, "add", Acore::StringFormat("dreamer={} count={}", dreamer->GetName(), _byDreamer.size()));
        return standIn;
    }

    bool DreamStandIns::Remove(Creature* owner, ObjectGuid dreamer)
    {
        if (!_byDreamer.count(dreamer))
            return false;
        Drop(owner, dreamer, "remove");
        return true;
    }

    void DreamStandIns::Drop(Creature* owner, ObjectGuid dreamer, char const* why)
    {
        auto const it = _byDreamer.find(dreamer);
        if (it == _byDreamer.end())
            return;
        ObjectGuid const standInGuid = it->second;
        _byDreamer.erase(it);
        _touch.Remove(standInGuid);
        if (owner && owner->IsInWorld())
            if (Creature* standIn = ObjectAccessor::GetCreature(*owner, standInGuid))
                standIn->DespawnOrUnsummon();
        Say(_spec, "drop", Acore::StringFormat("dreamer={} why={} count={}", dreamer.ToString(), why,
            _byDreamer.size()));
    }

    void DreamStandIns::Update(Creature* owner, DreamWorld& world, uint32 diff)
    {
        if (!_active || !owner || !owner->IsInWorld())
            return;
        if (_pollLeftMs > diff)
            _pollLeftMs -= diff;
        else
        {
            _pollLeftMs = _spec.pollMs;
            std::vector<std::pair<ObjectGuid, char const*>> drops;
            for (auto const& [dreamerGuid, standInGuid] : _byDreamer)
            {
                Player* dreamer = ObjectAccessor::GetPlayer(*owner, dreamerGuid);
                Creature* standIn = ObjectAccessor::GetCreature(*owner, standInGuid);
                if (!standIn || !standIn->IsInWorld())
                {
                    drops.emplace_back(dreamerGuid, "gone");
                    continue;
                }
                bool const present = IsPresent(owner, dreamer);
                if (!StandInKeeps(present, present && world.IsDreaming(dreamer)))
                {
                    drops.emplace_back(dreamerGuid, present ? "woke" : "absent");
                    continue;
                }
                if (StandInShouldSnap(standIn->GetExactDist2d(dreamer),
                    dreamer->GetPositionZ() - standIn->GetPositionZ(), _spec.snapYd))
                    standIn->NearTeleportTo(dreamer->GetPositionX(), dreamer->GetPositionY(),
                        dreamer->GetPositionZ(), dreamer->GetOrientation());
            }
            for (auto const& [dreamerGuid, why] : drops)
                Drop(owner, dreamerGuid, why);
        }

        _touch.Update(owner, diff);
        if (_touched.empty())
            return;
        std::vector<std::pair<ObjectGuid, ObjectGuid>> touched;
        touched.swap(_touched);
        for (auto const& [standInGuid, wakerGuid] : touched)
        {
            ObjectGuid const dreamerGuid = DreamerOf(standInGuid);
            if (dreamerGuid.IsEmpty())
                continue;       // dropped meanwhile
            Player* dreamer = ObjectAccessor::GetPlayer(*owner, dreamerGuid);
            Player* waker = ObjectAccessor::GetPlayer(*owner, wakerGuid);
            bool const woke = dreamer && world.Wake(owner, dreamer, _spec.wakeAs);
            Drop(owner, dreamerGuid, "touch");
            if (!woke)
                continue;
            ++_wakes;
            Say(_spec, "wake", Acore::StringFormat("dreamer={} waker={} wakes={}", dreamer->GetName(),
                waker ? waker->GetName() : std::string("-"), _wakes));
            if (_spec.onWake)
                _spec.onWake(owner, waker, dreamerGuid);
            if (!_active)
                return;         // onWake cleared the set
        }
    }

    void DreamStandIns::Clear(Creature* owner)
    {
        if (owner && owner->IsInWorld())
            for (auto const& [dreamerGuid, standInGuid] : _byDreamer)
                if (Creature* standIn = ObjectAccessor::GetCreature(*owner, standInGuid))
                    standIn->DespawnOrUnsummon();
        _byDreamer.clear();
        _touched.clear();
        _touch.Clear();
        _active = false;
    }

    ObjectGuid DreamStandIns::StandInOf(ObjectGuid dreamer) const
    {
        auto const it = _byDreamer.find(dreamer);
        return it == _byDreamer.end() ? ObjectGuid::Empty : it->second;
    }

    ObjectGuid DreamStandIns::DreamerOf(ObjectGuid standIn) const
    {
        for (auto const& [dreamerGuid, standInGuid] : _byDreamer)
            if (standInGuid == standIn)
                return dreamerGuid;
        return ObjectGuid::Empty;
    }
}
