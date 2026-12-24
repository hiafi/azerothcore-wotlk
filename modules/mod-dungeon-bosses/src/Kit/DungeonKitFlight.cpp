/*
 * mod-dungeon-bosses, the shared dungeon kit: the straight flight's engine part (DungeonKitFlight.h; Molten Core WP
 * KT-MC, F18).
 */

#include "DungeonKitFlight.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "MoveSplineInitArgs.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SpellAuraDefines.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "Unit.h"
#include <algorithm>
#include <utility>

namespace DungeonKit
{
    float LaunchStraight(Unit* runner, float bearing, float yards, float speed)
    {
        if (!runner || !runner->IsInWorld() || !runner->IsAlive())
            return 0.f;
        MotionMaster* motion = runner->GetMotionMaster();
        // The engine's random run goes. Its end clears the fleeing flag and state, which still hold: put both back, or
        // the server would take the client's own movement again.
        if (motion->GetMotionSlotType(MOTION_SLOT_CONTROLLED) == FLEEING_MOTION_TYPE)
            motion->MovementExpiredOnSlot(MOTION_SLOT_CONTROLLED, false);
        runner->StopMoving();
        runner->AddUnitState(UNIT_STATE_FLEEING);
        runner->SetUnitFlag(UNIT_FLAG_FLEEING);

        // The wall: the collision ray (its angle is relative to the facing), then the floor in steps.
        float wall = -1.f;
        Position const hit = runner->GetFirstCollisionPosition(yards, bearing - runner->GetOrientation());
        float const reached = runner->GetExactDist2d(hit.GetPositionX(), hit.GetPositionY());
        if (reached < yards - 0.1f)
            wall = reached;
        float const run = FlightYards(yards, wall);
        if (run <= 0.f)
            return 0.f;
        Vec2 const from = PlaneOf(runner);
        std::vector<FloorPathPoint> const path = FloorPathOnMap(runner, from, Advance(from, bearing, run),
            runner->GetPositionZ());
        if (path.size() < 2)
            return 0.f;
        float const floorRun = Distance(from, Vec2{ path.back().x, path.back().y });
        if (floorRun < kFlightMinYd)
            return 0.f;
        Movement::PointsArray points;
        points.reserve(path.size());
        for (FloorPathPoint const& p : path)
            points.emplace_back(p.x, p.y, p.z);
        // EVENT_CHARGE_PREPATH: a path of its own (used from three points up; a two-point one runs straight at its
        // end), never re-planned on a speed change.
        motion->MoveCharge(path.back().x, path.back().y, path.back().z, speed, EVENT_CHARGE_PREPATH, &points);
        return floorRun;
    }

    void StopStraight(Unit* runner)
    {
        if (!runner)
            return;
        MotionMaster* motion = runner->GetMotionMaster();
        if (motion->GetMotionSlotType(MOTION_SLOT_CONTROLLED) == POINT_MOTION_TYPE)
        {
            motion->MovementExpiredOnSlot(MOTION_SLOT_CONTROLLED, false);
            runner->StopMoving();
        }
        runner->RemoveUnitFlag(UNIT_FLAG_FLEEING);
    }

    bool StraightFlights::Start(Unit* source, Player* target, FlightSpec const& spec, Position const* from)
    {
        if (!source || !target || !spec.fearSpell || !target->IsInWorld() || !target->IsAlive()
            || source->GetMap() != target->GetMap())
            return false;
        source->CastSpell(target, spec.fearSpell, true);
        if (!target->HasAura(spec.fearSpell))
        {
            LogMechanic(spec.dungeon, spec.boss, "flight-immune", Acore::StringFormat("target={}", target->GetName()));
            return false;
        }
        Vec2 const away = from ? Vec2{ from->GetPositionX(), from->GetPositionY() } : PlaneOf(source);
        float const bearing = FlightBearing(away, PlaneOf(target), target->GetOrientation());
        float const run = LaunchStraight(target, bearing, spec.yards, spec.speed);

        ObjectGuid const guid = target->GetGUID();
        std::erase_if(_runs, [&guid](Run const& r) { return r.runner == guid; });
        Run entry;
        entry.runner = guid;
        entry.spec = spec;
        entry.last = PlaneOf(target);
        _runs.push_back(std::move(entry));
        LogMechanic(spec.dungeon, spec.boss, "flight", Acore::StringFormat("target={} yards={:.1f} of {:.0f}",
            target->GetName(), run, spec.yards));
        return true;
    }

    void StraightFlights::Finish(Run& run, FlightEnd why)
    {
        run.running = false;
        if (run.spec.onEnd)
            run.spec.onEnd(run.runner, why);
    }

    void StraightFlights::Update(WorldObject* owner, uint32 diff)
    {
        if (!owner || _runs.empty())
            return;
        _legMs += diff;
        if (_legMs < kLegMs)
            return;
        _legMs = 0;
        // The callbacks may start another flight: work on the runs that are there now.
        std::vector<Run> runs;
        runs.swap(_runs);
        for (Run& run : runs)
        {
            Player* p = ObjectAccessor::GetPlayer(*owner, run.runner);
            if (!p || !p->IsAlive())
            {
                if (run.running)
                    Finish(run, FlightEnd::Gone);
                continue;
            }
            bool const feared = p->HasAura(run.spec.fearSpell);
            if (run.running)
            {
                Vec2 const now = PlaneOf(p);
                if (run.spec.onLeg && Distance(run.last, now) > 0.01f)
                    run.spec.onLeg(p, run.last, now);
                run.last = now;
                bool const moving = p->GetMotionMaster()->GetMotionSlotType(MOTION_SLOT_CONTROLLED)
                    == POINT_MOTION_TYPE;
                if (!feared)
                    Finish(run, FlightEnd::Broken);
                else if (!moving)
                    Finish(run, FlightEnd::Ran);
            }
            bool const again = std::any_of(_runs.begin(), _runs.end(), [&run](Run const& r)
            {
                return r.runner == run.runner;      // a callback sent the same player off anew
            });
            if (feared && !again)
                _runs.push_back(std::move(run));
        }
    }

    void StraightFlights::Clear(WorldObject* owner)
    {
        std::vector<Run> runs;
        runs.swap(_runs);
        _legMs = 0;
        if (!owner)
            return;
        for (Run const& run : runs)
            if (Player* p = ObjectAccessor::GetPlayer(*owner, run.runner))
                p->RemoveAurasDueToSpell(run.spec.fearSpell);
    }

    bool StraightFlights::Flying(ObjectGuid runner) const
    {
        return std::any_of(_runs.begin(), _runs.end(), [&runner](Run const& r)
        {
            return r.runner == runner && r.running;
        });
    }
}

// The fear of a straight flight: the line ends with the aura, before the engine's own handler gives control back.
class spell_dungeon_straight_flight : public AuraScript
{
    PrepareAuraScript(spell_dungeon_straight_flight);

    void Stop(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        DungeonKit::StopStraight(GetTarget());
    }

    void Register() override
    {
        OnEffectRemove += AuraEffectRemoveFn(spell_dungeon_straight_flight::Stop, EFFECT_0, SPELL_AURA_MOD_FEAR,
            AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_dungeon_kit_flight()
{
    RegisterSpellScript(spell_dungeon_straight_flight);
}
