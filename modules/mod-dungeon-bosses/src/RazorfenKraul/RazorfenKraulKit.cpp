/*
 * mod-dungeon-bosses, Razorfen Kraul: RazorfenKraulKit.h's engine glue (WP-S0; handoff section 3.2 item 6, section
 * 3.11). Pure rules: RazorfenKraulRework.h and RazorfenKraulKitLogic.h. Mirrored stock code (AGENTS.md credit rule):
 * none; the shapes follow this repo's Wailing Caverns and Stockade kits and the shared kit's Chaser.
 */

#include "RazorfenKraulKit.h"
#include "Creature.h"
#include "CreatureAIImpl.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include "WorldSession.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

using namespace RazorfenKraulRework;

namespace
{
    // The floor under (x, y) near `z`, or nullopt (rule 51: the vmap floor).
    std::optional<float> FloorAt(WorldObject const* ref, float x, float y, float z, float maxDelta)
    {
        float const h = ref->GetMapHeight(x, y, z + 3.f);
        if (h <= INVALID_HEIGHT || std::fabs(h - z) > maxDelta)
            return std::nullopt;
        return h;
    }

    bool TemplateIgnoresPathfinding(Creature const* c)
    {
        return c->HasFlagsExtra(CREATURE_FLAG_EXTRA_IGNORE_PATHFINDING);
    }
}

namespace RazorfenKraulRework
{
    // ----------------------------------------------------------------------------------------------------------------
    // RazorfenKraulKit.h, the instance-side helpers
    // ----------------------------------------------------------------------------------------------------------------
    void NoAssist(Creature* me)
    {
        if (me)
            me->SetAssistanceTimer(0);
    }

    DungeonKit::ArenaGuardOptions LeashOptions(std::string const& boss)
    {
        DungeonKit::LeashSpec spec;
        spec.bossGraceMs = kLeashBossGraceMs;
        spec.noTargetInsideMs = kLeashNoTargetMs;
        spec.switchToInside = kLeashSwitchToInside;
        return DungeonKit::LeashPreset(std::string(kLogDungeon) + " " + boss + " arena", spec);
    }

    void OnBossPull(Creature* boss, char const* bossKey, bool hardMode)
    {
        if (!boss)
            return;
        DungeonKit::LogMechanic(kLogDungeon, bossKey, "pull", Acore::StringFormat("health={} heroic={} hardmode={}",
            boss->GetMaxHealth(), DungeonKit::IsHeroicMap(boss) ? 1 : 0, hardMode ? 1 : 0));
    }

    BossMechanics::SpotBounds BoundsOf(Arena const& arena)
    {
        BossMechanics::SpotBounds bounds;
        for (ArenaRegion const& region : arena.regions)
        {
            switch (region.kind)
            {
                case ArenaRegion::Kind::Polygon:
                {
                    std::vector<Position> points;
                    points.reserve(region.polygon.size());
                    for (Vec2 const& p : region.polygon)
                        points.emplace_back(p.x, p.y, 0.f);
                    bounds.Polygon(std::move(points), region.zMin, region.zMax);
                    break;
                }
                case ArenaRegion::Kind::Circle:
                    bounds.Circle(Position(region.center.x, region.center.y, 0.f), region.radius, region.zMin,
                        region.zMax);
                    break;
                default:
                    break;      // no frame rooms here; a WP's frame box cuts its own bounds
            }
        }
        return bounds;
    }

    BossMechanics::SpotBounds FloorBounds(uint32 slot)
    {
        return BoundsOf(ArenaFor(slot));
    }

    InstanceScript* KraulInstance(WorldObject const* o)
    {
        if (!o || o->GetMapId() != kMapRazorfenKraul || !InstanceHasScript(o, kInstanceScriptName))
            return nullptr;
        return o->GetInstanceScript();
    }

    uint32 SlotState(InstanceScript const* instance, uint32 slot)
    {
        if (!instance || slot >= kBossCount)
            return DungeonKit::State::NotStarted;
        return SettledSlotState(uint32(instance->GetBossState(slot)));
    }

    DungeonKit::PickRule RandomPlayerRule(float maxRange)
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;       // rule 93: the tank is a random player unless the spec says otherwise
        rule.maxRange = maxRange;
        return rule;
    }

    Player* RandomPlayer(Creature* me, float maxRange)
    {
        return me ? DungeonKit::PickPlayer(me, RandomPlayerRule(maxRange)) : nullptr;
    }

    bool IsBotPlayer(Player const* player)
    {
        WorldSession* session = player ? player->GetSession() : nullptr;
        return !session || session->IsSocketClosed();
    }
}

namespace RazorfenKraulKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // H2: LaneCharge
    // ----------------------------------------------------------------------------------------------------------------
    LanePlan LaneCharge::Plan(Creature* mover, Position const& aim, LaneChargeSpec const& spec) const
    {
        if (!mover || !mover->IsInWorld())
            return {};
        Vec2 const from = DungeonKit::PlaneOf(mover);
        Vec2 const to{ aim.GetPositionX(), aim.GetPositionY() };
        float const bearing = DungeonKit::Distance(from, to) < 0.5f ? mover->GetOrientation()
            : DungeonKit::BearingTo(from, to);
        float rayYd = -1.f;
        if (spec.rayYd > 0.f)
        {
            // The relative-angle form (BM-W1): the two-argument overload adds the mover's orientation.
            Position const wall = mover->GetFirstCollisionPosition(spec.rayYd, bearing - mover->GetOrientation());
            rayYd = mover->GetExactDist2d(wall.GetPositionX(), wall.GetPositionY());
            if (rayYd >= spec.rayYd - 0.1f)
                rayYd = -1.f;   // nothing in the way within the ray
        }
        LanePlan plan = LanePlanFrom(from, to, spec.strike.overrun, mover->GetOrientation(), spec.room,
            mover->GetPositionZ(), rayYd, spec.strike.inset);
        // D3, D4: the run ends on the floor at the lane's end, searched from the higher of the mover and the aim and
        // from two origins above it (R-1-A m2); the floor nearest the mover-to-aim slope wins.
        float const moverZ = mover->GetPositionZ();
        std::array<float, kLaneFloorSearches> const origins = LaneFloorSearchZs(moverZ, aim.GetPositionZ());
        std::array<std::optional<float>, kLaneFloorSearches> floors;
        for (std::size_t i = 0; i < kLaneFloorSearches; ++i)
            floors[i] = FloorAt(mover, plan.end.x, plan.end.y, origins[i], 3.f * kLaneFloorMaxStepYd);
        plan.endZ = LaneEndZPick(moverZ, LaneExpectedEndZ(moverZ, aim.GetPositionZ(), plan.aimDist, plan.length),
            floors);
        plan.hasEndZ = true;
        return plan;
    }

    LanePlan LaneCharge::Plan(Creature* mover, Unit const* aim, LaneChargeSpec const& spec) const
    {
        if (!aim)
            return {};
        return Plan(mover, aim->GetPosition(), spec);
    }

    Unit* LaneCharge::PickAim(Creature* mover, std::vector<Unit*> const& candidates, LaneChargeSpec const& spec,
        LanePlan& out, bool* reached) const
    {
        std::vector<LanePlan> plans;
        plans.reserve(candidates.size());
        for (Unit* c : candidates)
            plans.push_back(c ? Plan(mover, c, spec) : LanePlan{});
        std::optional<LaneAim> const aim = FirstReaching(plans);
        if (reached)
            *reached = aim && aim->reached;
        if (!aim)
            return nullptr;
        out = plans[aim->index];
        return candidates[aim->index];
    }

    BossMechanics::MechanicHandle LaneCharge::Mark(Unit* owner, Creature* mover, LanePlan const& plan,
        LaneChargeSpec const& spec)
    {
        _hasPlan = false;
        if (!owner || !mover || !plan.valid)
            return {};
        _plan = plan;
        _spec = spec;
        _z = mover->GetPositionZ();
        _endZ = plan.hasEndZ ? plan.endZ : _z;
        _hasPlan = true;

        DungeonKit::LineStrikeSpec strike = spec.strike;
        strike.overrun = 0.f;       // the plan's end already has it
        strike.clip = nullptr;      // and the room clip
        // R-1-A m2: a lane run up or down a slope hits players on that slope, not only those near the mover's z.
        strike.zTolerance = std::max(strike.zTolerance, LaneZTolerance(_z, _endZ));
        Position const from = DungeonKit::ToPosition(plan.from, _z, plan.bearing);
        Position const to = DungeonKit::ToPosition(plan.end, _z, plan.bearing);
        return DungeonKit::LineStrike(owner, from, to, strike).handle;
    }

    bool LaneCharge::Launch(Creature* mover, LanePlan const& plan, LaneChargeSpec const& spec)
    {
        if (!mover || !plan.valid)
            return false;
        _plan = plan;
        _spec = spec;
        _z = mover->GetPositionZ();
        _endZ = plan.hasEndZ ? plan.endZ : _z;
        _hasPlan = true;
        return Launch(mover);
    }

    bool LaneCharge::Launch(Creature* mover)
    {
        if (!_hasPlan || !mover || !mover->IsInWorld() || !mover->IsAlive())
            return false;
        if (_clock.Running())
            Stop(mover);

        _prevCombatMovement = mover->IsCombatMovementAllowed();
        mover->SetCombatMovement(false);
        // W25, rule 91: a straight line, never the pathfinder; cleared on every exit (Restore).
        _setIgnorePath = !TemplateIgnoresPathfinding(mover) && !mover->HasUnitState(UNIT_STATE_IGNORE_PATHFINDING);
        if (_setIgnorePath)
            mover->AddUnitState(UNIT_STATE_IGNORE_PATHFINDING);
        mover->SetFacingTo(_plan.bearing);
        mover->GetMotionMaster()->MoveCharge(_plan.end.x, _plan.end.y, _endZ, _spec.speed, _spec.pointId);
        _clock.Start(LaneRunMs(_plan.length, _spec.speed), _spec.slackMs);
        return true;
    }

    ChargeStep LaneCharge::Update(Creature* mover, uint32 diff)
    {
        ChargeStep const step = _clock.Update(diff);
        switch (step)
        {
            case ChargeStep::Arrived:
                Restore(mover);
                break;
            case ChargeStep::TimedOut:
                if (mover && mover->IsInWorld() && mover->IsAlive())
                    mover->NearTeleportTo(_plan.end.x, _plan.end.y, _endZ, _plan.bearing);
                Restore(mover);
                break;
            default:
                break;
        }
        return step;
    }

    void LaneCharge::MovementInform(uint32 /*type*/, uint32 id)
    {
        if (id == _spec.pointId)
            _clock.Arrive();
    }

    void LaneCharge::Stop(Creature* mover)
    {
        bool const wasRunning = _clock.Running();
        _clock.Stop();
        if (wasRunning && mover && mover->IsInWorld())
            mover->GetMotionMaster()->MovementExpired();
        Restore(mover);
        _hasPlan = false;
    }

    void LaneCharge::Restore(Creature* mover)
    {
        if (!mover || !mover->IsInWorld())
        {
            _setIgnorePath = false;
            return;
        }
        if (_setIgnorePath)
            mover->ClearUnitState(UNIT_STATE_IGNORE_PATHFINDING);
        _setIgnorePath = false;
        mover->SetCombatMovement(_prevCombatMovement);
        _prevCombatMovement = true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // H3: Walker
    // ----------------------------------------------------------------------------------------------------------------
    bool Walker::Start(Creature* walker, WorldObject const* target, WalkSpec spec)
    {
        if (!walker || !walker->IsInWorld() || !walker->IsAlive() || !target || !target->IsInWorld()
            || target->GetMap() != walker->GetMap())
            return false;
        if (_clock.Active())
            Stop(walker);
        _spec = std::move(spec);
        _target = target->GetGUID();
        _toPoint = false;
        _point = target->GetPosition();
        WalkTuning tuning;
        tuning.reach = _spec.reach;
        tuning.stuckMs = _spec.stuckMs;
        _clock.Start(tuning, walker->GetExactDist2d(target));

        _prevCombatMovement = walker->IsCombatMovementAllowed();
        if (_spec.combatMovementOff)
            walker->SetCombatMovement(false);
        _setIgnorePath = _spec.ignorePathfinding && !TemplateIgnoresPathfinding(walker)
            && !walker->HasUnitState(UNIT_STATE_IGNORE_PATHFINDING);
        if (_setIgnorePath)
            walker->AddUnitState(UNIT_STATE_IGNORE_PATHFINDING);
        Aim(walker, _point);
        return true;
    }

    bool Walker::StartAt(Creature* walker, Position const& at, WalkSpec spec)
    {
        if (!walker || !walker->IsInWorld() || !walker->IsAlive())
            return false;
        if (_clock.Active())
            Stop(walker);
        _spec = std::move(spec);
        _target.Clear();
        _toPoint = true;
        _point = at;
        WalkTuning tuning;
        tuning.reach = _spec.reach;
        tuning.stuckMs = _spec.stuckMs;
        _clock.Start(tuning, walker->GetExactDist2d(at.GetPositionX(), at.GetPositionY()));

        _prevCombatMovement = walker->IsCombatMovementAllowed();
        if (_spec.combatMovementOff)
            walker->SetCombatMovement(false);
        _setIgnorePath = _spec.ignorePathfinding && !TemplateIgnoresPathfinding(walker)
            && !walker->HasUnitState(UNIT_STATE_IGNORE_PATHFINDING);
        if (_setIgnorePath)
            walker->AddUnitState(UNIT_STATE_IGNORE_PATHFINDING);
        Aim(walker, _point);
        return true;
    }

    void Walker::Update(Creature* walker, uint32 diff)
    {
        if (!_clock.Active())
            return;
        if (!walker || !walker->IsInWorld() || !walker->IsAlive())
        {
            Stop(walker);
            return;
        }

        WorldObject* target = nullptr;
        bool valid = true;
        if (!_toPoint)
        {
            target = ObjectAccessor::GetWorldObject(*walker, _target);
            valid = target && target->IsInWorld() && target->GetMap() == walker->GetMap();
            if (valid)
                if (Unit* unit = target->ToUnit())
                    valid = unit->IsAlive();
            if (valid)
                _point = target->GetPosition();
        }
        float const dist = valid ? walker->GetExactDist2d(_point.GetPositionX(), _point.GetPositionY()) : 0.f;

        switch (_clock.Update(diff, valid, dist))
        {
            case WalkStep::Arrived:
            {
                auto const onArrive = _spec.onArrive;     // a copy: the callback may start another walk
                Restore(walker);
                if (onArrive)
                    onArrive(walker, target);
                return;
            }
            case WalkStep::TargetGone:
            {
                auto const onGone = _spec.onTargetGone;
                Restore(walker);
                if (onGone)
                    onGone(walker);
                return;
            }
            case WalkStep::Stuck:
            {
                auto const onStuck = _spec.onStuck;
                Restore(walker);
                if (onStuck)
                    onStuck(walker);
                return;
            }
            default:
                break;
        }

        if (_repathLeftMs > diff)
        {
            _repathLeftMs -= diff;
            return;
        }
        Aim(walker, _point);
    }

    void Walker::Stop(Creature* walker)
    {
        if (!_clock.Active() && !_setIgnorePath)
            return;
        _clock.Stop();
        Restore(walker);
    }

    void Walker::Aim(Creature* walker, Position const& at)
    {
        _repathLeftMs = _spec.repathMs;
        ApplySpeed(walker);
        walker->GetMotionMaster()->MovePoint(kWalkPointId, at);
    }

    void Walker::ApplySpeed(Creature* walker) const
    {
        if (_spec.speed <= 0.f)
            return;
        int32 const slow = walker->GetMaxNegativeAuraModifier(SPELL_AURA_MOD_DECREASE_SPEED);
        walker->SetSpeed(MOVE_RUN, WalkRate(_spec.speed, slow, _spec.honorSlows));
    }

    void Walker::Restore(Creature* walker)
    {
        _clock.Stop();
        if (!walker || !walker->IsInWorld())
        {
            _setIgnorePath = false;
            return;
        }
        if (_setIgnorePath)
            walker->ClearUnitState(UNIT_STATE_IGNORE_PATHFINDING);
        _setIgnorePath = false;
        if (walker->IsAlive())
        {
            if (_spec.speed > 0.f)
                walker->UpdateSpeed(MOVE_RUN, false);   // the template's run speed and its auras again
            if (walker->GetMotionMaster()->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE)
                walker->GetMotionMaster()->MovementExpired();
            walker->SetCombatMovement(_prevCombatMovement);
            if (walker->IsCombatMovementAllowed())
                if (Unit* victim = walker->GetVictim())
                    walker->GetMotionMaster()->MoveChase(victim);
        }
        _prevCombatMovement = true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // CleanSpot (W23)
    // ----------------------------------------------------------------------------------------------------------------
    CleanSpot::CleanSpot(uint32 slot, float margin) : _filter(margin)
    {
        _filter.SetRoom(ArenaFor(slot));
    }

    void CleanSpot::AddCircle(Position const& center, float radius, uint32 tag)
    {
        _filter.AddCircle({ center.GetPositionX(), center.GetPositionY() }, radius, tag);
    }

    void CleanSpot::AddLane(Position const& from, Position const& to, float width, uint32 tag)
    {
        _filter.AddLane({ from.GetPositionX(), from.GetPositionY() }, { to.GetPositionX(), to.GetPositionY() }, width,
            tag);
    }

    bool CleanSpot::Clean(WorldObject const* ref, Position const& p, float bodyRadius, float floorDeltaYd) const
    {
        if (!_filter.Clean({ p.GetPositionX(), p.GetPositionY() }, p.GetPositionZ(), bodyRadius))
            return false;
        return !ref || FloorAt(ref, p.GetPositionX(), p.GetPositionY(), p.GetPositionZ(), floorDeltaYd).has_value();
    }

    std::optional<Position> CleanSpot::Pick(WorldObject const* ref, Position const& near, float maxRadius, float step,
        uint32 count, float bodyRadius) const
    {
        if (!ref)
            return std::nullopt;
        Vec2 const center{ near.GetPositionX(), near.GetPositionY() };
        float const start = frand(0.f, DungeonKit::kTwoPi);
        for (Vec2 const& c : SpiralCandidates(center, maxRadius, step, count, start))
        {
            if (!_filter.Clean(c, near.GetPositionZ(), bodyRadius))
                continue;
            std::optional<float> const z = FloorAt(ref, c.x, c.y, near.GetPositionZ(), 3.f);
            if (!z || !_filter.Clean(c, *z, bodyRadius))
                continue;
            return Position(c.x, c.y, *z, near.GetOrientation());
        }
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SummonSet (W15)
    // ----------------------------------------------------------------------------------------------------------------
    bool SummonSet::Add(Creature* summon)
    {
        return summon && _core.Add(summon->GetGUID().GetRawValue());
    }

    std::vector<ObjectGuid> SummonSet::Guids() const
    {
        std::vector<ObjectGuid> out;
        out.reserve(_core.Size());
        for (uint64 const raw : _core.Ids())
            out.push_back(ObjectGuid(raw));
        return out;
    }

    std::vector<Creature*> SummonSet::Alive(WorldObject const* ref) const
    {
        std::vector<Creature*> out;
        if (!ref || !ref->IsInWorld())
            return out;
        for (uint64 const raw : _core.Ids())
            if (Creature* c = ObjectAccessor::GetCreature(*ref, ObjectGuid(raw)))
                if (c->IsInWorld() && c->IsAlive())
                    out.push_back(c);
        return out;
    }

    uint32 SummonSet::CountAlive(WorldObject const* ref) const
    {
        return uint32(Alive(ref).size());
    }

    void SummonSet::DespawnAll(WorldObject const* ref, Milliseconds delay)
    {
        std::vector<uint64> const ids = _core.TakeAll();    // W15: the set is empty before the first despawn
        if (!ref || !ref->IsInWorld())
            return;
        for (uint64 const raw : ids)
            if (Creature* c = ObjectAccessor::GetCreature(*ref, ObjectGuid(raw)))
                c->DespawnOrUnsummon(delay);
    }
}
