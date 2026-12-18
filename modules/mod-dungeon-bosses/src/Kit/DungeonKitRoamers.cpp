/*
 * mod-dungeon-bosses, the shared dungeon kit: DungeonKitRoamers.h's engine half (Roamers, WallRay; Razorfen Downs
 * KT-RFD, F29, F57, F69; the wall-clipped segment, Maraudon KT-MAR, F28). Mirrored stock code (AGENTS.md credit
 * rule): none.
 */

#include "DungeonKitRoamers.h"
#include "Creature.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Random.h"
#include "Unit.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace DungeonKit
{
    namespace
    {
        // The floor under (x, y) within `maxDelta` of `z` (rule 51: the vmap floor), or nullopt.
        std::optional<float> FloorNear(WorldObject const* ref, float x, float y, float z, float maxDelta)
        {
            float const h = ref->GetMapHeight(x, y, z + 3.f);
            if (h <= INVALID_HEIGHT || std::fabs(h - z) > maxDelta)
                return std::nullopt;
            return h;
        }

        // One side of a wall ray: the detour raycast from (from, z) along `bearing` for `maxYd`. nullopt: nothing in
        // the way; `failed`: the raycast could not run (the point is off the mesh).
        std::optional<float> MeshHit(WorldObject const* ref, Vec2 from, float z, float bearing, float maxYd,
            bool& failed)
        {
            failed = false;
            Vec2 const to = Advance(from, bearing, maxYd);
            float dx = to.x;
            float dy = to.y;
            float dz = z;
            if (!ref->GetMap()->CheckCollisionAndGetValidCoords(ref, from.x, from.y, z, dx, dy, dz, false))
            {
                failed = true;
                return std::nullopt;
            }
            float const d = Distance(from, { dx, dy });
            if (d >= maxYd - 0.1f)
                return std::nullopt;
            return d;
        }

        uint32 constexpr kRetryLegMs = 1000;    // no clean leg end: try again this much later
    }

    // ----------------------------------------------------------------------------------------------------------------
    // WallRay
    // ----------------------------------------------------------------------------------------------------------------

    WallChord WallRay(WorldObject const* ref, Position const& through, float bearing, WallRaySpec const& spec)
    {
        Vec2 const p{ through.GetPositionX(), through.GetPositionY() };
        float const z = through.GetPositionZ();
        if (!ref || !ref->IsInWorld() || !ref->GetMap())
            return WallChordFrom(p, z, bearing, 0.f, 0.f, nullptr, spec.maxYd);
        bool frontFailed = false;
        bool backFailed = false;
        std::optional<float> front = MeshHit(ref, p, z, bearing, spec.maxYd, frontFailed);
        std::optional<float> back = MeshHit(ref, p, z, bearing + kPi, spec.maxYd, backFailed);
        // A failed raycast leaves that side to the room clip; with no room it is closed.
        bool const hasRoom = spec.room && !spec.room->Empty();
        if (frontFailed && !hasRoom)
            front = 0.f;
        if (backFailed && !hasRoom)
            back = 0.f;
        if (frontFailed || backFailed)
            LOG_DEBUG(kLogCategory, "dungeon-kit wall-ray raycast failed at=({:.1f}, {:.1f}, {:.1f}) front={} back={}",
                p.x, p.y, z, frontFailed ? 1 : 0, backFailed ? 1 : 0);
        WallChord c = WallChordFrom(p, z, bearing, front, back, spec.room, spec.maxYd, spec.inset, spec.minLengthYd);
        if (c.valid)
        {
            c.aZ = FloorNear(ref, c.a.x, c.a.y, z, 6.f).value_or(z);
            c.bZ = FloorNear(ref, c.b.x, c.b.y, z, 6.f).value_or(z);
        }
        return c;
    }

    WallChord WallRayAcross(WorldObject const* ref, Position const& through, WallRaySpec const& spec)
    {
        std::vector<WallChord> chords;
        for (float bearing : ChordBearings(frand(0.f, kPi), spec.tries))
            chords.push_back(WallRay(ref, through, bearing, spec));
        std::optional<std::size_t> const pick = PickChord(chords, spec.wantYd);
        if (!pick)
        {
            WallChord none;
            none.through = { through.GetPositionX(), through.GetPositionY() };
            return none;
        }
        return chords[*pick];
    }

    Position ChordA(WallChord const& c)
    {
        return Position(c.a.x, c.a.y, c.aZ, c.bearing);
    }

    Position ChordB(WallChord const& c)
    {
        return Position(c.b.x, c.b.y, c.bZ, c.bearing);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The wall-clipped segment (Maraudon KT-MAR, F28)
    // ----------------------------------------------------------------------------------------------------------------

    WallSegment WallSegmentFrom(WorldObject const* ref, Position const& origin, float bearing,
        WallSegmentSpec const& spec, std::vector<WallSegment> const& others)
    {
        WallRaySpec ray = spec.ray;
        ray.maxYd = std::max(ray.maxYd, spec.startYd + spec.lengthYd);
        WallChord const chord = WallRay(ref, origin, bearing, ray);
        WallSegment seg = SegmentOnChord(chord, spec.startYd, spec.lengthYd, spec.minLengthYd, others, spec.gapYd);
        seg.z = origin.GetPositionZ();
        return seg;
    }

    Position SegmentPoint(WorldObject const* ref, WallSegment const& seg, float t)
    {
        Vec2 const p = seg.At(t);
        float z = seg.z;
        if (ref && ref->IsInWorld())
            z = FloorNear(ref, p.x, p.y, seg.z, 6.f).value_or(seg.z);
        return Position(p.x, p.y, z, seg.bearing);
    }

    Position SegmentNear(WorldObject const* ref, WallSegment const& seg)
    {
        return SegmentPoint(ref, seg, seg.lo);
    }

    Position SegmentFar(WorldObject const* ref, WallSegment const& seg)
    {
        return SegmentPoint(ref, seg, seg.hi);
    }

    Position SegmentMid(WorldObject const* ref, WallSegment const& seg)
    {
        return SegmentPoint(ref, seg, (seg.lo + seg.hi) * 0.5f);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Roamers
    // ----------------------------------------------------------------------------------------------------------------

    bool Roamers::Contains(ObjectGuid unit) const
    {
        return std::any_of(_units.begin(), _units.end(), [unit](Member const& m) { return m.guid == unit; });
    }

    bool Roamers::Glowing(ObjectGuid unit) const
    {
        for (Member const& m : _units)
            if (m.guid == unit)
                return m.glow.Glowing();
        return false;
    }

    std::vector<ObjectGuid> Roamers::Guids() const
    {
        std::vector<ObjectGuid> out;
        out.reserve(_units.size());
        for (Member const& m : _units)
            out.push_back(m.guid);
        return out;
    }

    uint32 Roamers::GlowingCount() const
    {
        return static_cast<uint32>(std::count_if(_units.begin(), _units.end(),
            [](Member const& m) { return m.glow.Glowing(); }));
    }

    std::vector<uint32> Roamers::GlowPhases() const
    {
        std::vector<uint32> out;
        for (Member const& m : _units)
            if (m.glow.Active())
                out.push_back(m.glow.NextGlowInMs());
        return out;
    }

    WalkSpec Roamers::LegSpec(Member const& u) const
    {
        WalkSpec w;
        w.speed = u.join.speed > 0.f ? u.join.speed : _spec.speed;
        w.honorSlows = _spec.honorSlows;
        w.reach = _spec.reach;
        w.repathMs = 60000;             // a fixed point: no re-aim needed
        w.stuckMs = _spec.stuckMs;
        w.ignorePathfinding = _spec.ignorePathfinding;
        w.combatMovementOff = true;
        return w;
    }

    bool Roamers::Add(Unit* owner, Creature* unit, RoamJoin join)
    {
        if (!owner || !unit || !unit->IsInWorld() || !unit->IsAlive() || unit->GetMap() != owner->GetMap()
            || Contains(unit->GetGUID()))
            return false;
        if (join.mode == RoamMode::Random && (!_spec.arena || _spec.arena->Empty()))
            return false;
        if (join.mode == RoamMode::PingPong && join.path.size() < 2)
            return false;
        if (join.mode == RoamMode::Path && join.path.empty())
            return false;

        Member m;
        m.guid = unit->GetGUID();
        m.join = std::move(join);
        if (m.join.glow)
        {
            uint32 const first = m.join.firstGlowInMs ? *m.join.firstGlowInMs
                : StaggerPhase(GlowPhases(), _spec.periodMs);
            m.glow.Start(first, _spec.periodMs, _spec.glowMs);
        }
        bool const chase = m.join.chaseMs && !m.join.chase.IsEmpty();
        m.phase.Start(chase ? m.join.chaseMs : 0, m.join.after);
        _units.push_back(std::move(m));
        Member& u = _units.back();
        unit->SetWalk(false);
        if (chase && !StartChase(unit, u))
        {
            // The mark is already gone: the chase is over before it began.
            u.phase.Update(0, true);
            if (u.phase.Phase() == RoamPhase::Ended)
            {
                LOG_INFO(kLogCategory, "{} add refused unit={} mark-gone", _spec.logPrefix, unit->GetName());
                _units.pop_back();
                return false;
            }
        }
        if (u.phase.Phase() == RoamPhase::Roam)
            NextLeg(unit, u);
        LOG_INFO(kLogCategory, "{} add unit={} mode={} glow={} chase-ms={} count={}", _spec.logPrefix,
            unit->GetName(), static_cast<uint32>(u.join.mode), u.join.glow ? 1 : 0, chase ? u.join.chaseMs : 0,
            _units.size());
        return true;
    }

    bool Roamers::StartChase(Creature* c, Member& u)
    {
        Unit* mark = ObjectAccessor::GetUnit(*c, u.join.chase);
        if (!mark || !mark->IsAlive() || !mark->IsInWorld() || mark->GetMap() != c->GetMap())
            return false;
        ChaserSpec cs;
        cs.speed = u.join.chaseSpeed > 0.f ? u.join.chaseSpeed : (u.join.speed > 0.f ? u.join.speed : _spec.speed);
        cs.honorSlows = _spec.honorSlows;
        cs.reach = 0.5f;
        cs.endOnArrive = false;     // it sits on its mark and keeps after it
        cs.tauntImmune = false;
        cs.fixate = false;
        cs.life = Milliseconds(0);  // the phase clock ends it
        return u.chaser.Start(c, mark, std::move(cs));
    }

    void Roamers::NextLeg(Creature* c, Member& u)
    {
        u.holding = false;
        std::optional<Position> to;
        switch (u.join.mode)
        {
            case RoamMode::Random:
            {
                float const z = c->GetPositionZ();
                std::vector<Vec2> const candidates = RoamCandidates(*_spec.arena, z, _spec.candidates,
                    []() { return static_cast<float>(rand_norm()); });
                std::optional<float> legZ;
                std::optional<Vec2> const pick = PickRoamLeg(PlaneOf(c), candidates, _spec.minLegYd, _spec.maxLegYd,
                    [&](Vec2 p)
                    {
                        std::optional<float> const fz = FloorNear(c, p.x, p.y, z, _spec.floorDeltaYd);
                        if (!fz)
                            return false;
                        if (_spec.clean && !_spec.clean->Clean(c, Position(p.x, p.y, *fz), 0.f, _spec.floorDeltaYd))
                            return false;
                        return true;
                    });
                if (pick)
                {
                    legZ = FloorNear(c, pick->x, pick->y, z, _spec.floorDeltaYd);
                    to = Position(pick->x, pick->y, legZ.value_or(z));
                }
                break;
            }
            case RoamMode::PingPong:
            {
                Vec2 const a{ u.join.path[0].GetPositionX(), u.join.path[0].GetPositionY() };
                Vec2 const b{ u.join.path[1].GetPositionX(), u.join.path[1].GetPositionY() };
                PingPongNext(a, b, u.towardB);
                to = u.join.path[u.towardB ? 1 : 0];
                break;
            }
            case RoamMode::Path:
            {
                if (u.pathAt >= u.join.path.size())
                {
                    if (!u.join.loop)
                    {
                        u.holding = true;
                        return;
                    }
                    u.pathAt = 0;
                }
                to = u.join.path[u.pathAt++];
                break;
            }
        }
        if (!to || !u.walker.StartAt(c, *to, LegSpec(u)))
        {
            // No clean leg end this time (or the walk was refused): stand, try again shortly.
            u.retryMs = kRetryLegMs;
            LOG_DEBUG(kLogCategory, "{} leg none unit={} retry-ms={}", _spec.logPrefix, c->GetName(), kRetryLegMs);
        }
    }

    void Roamers::CancelCircle(Unit* owner, Member& u)
    {
        if (u.circle.IsValid() && owner)
            Mechanic::Cancel(owner, u.circle);
        u.circle = BossMechanics::MechanicHandle();
    }

    void Roamers::Remove(Unit* owner, ObjectGuid unit)
    {
        auto it = std::find_if(_units.begin(), _units.end(), [unit](Member const& m) { return m.guid == unit; });
        if (it == _units.end())
            return;
        Member gone = std::move(*it);
        _units.erase(it);
        CancelCircle(owner, gone);
        Creature* c = owner ? ObjectAccessor::GetCreature(*owner, unit) : nullptr;
        gone.walker.Stop(c);
        gone.chaser.Stop(c);
    }

    void Roamers::Update(Unit* owner, uint32 diff)
    {
        if (!owner || _units.empty())
            return;

        enum class Event : uint8 { Glow, Fire, ChaseEnd, Gone };
        std::vector<std::pair<ObjectGuid, Event>> events;

        for (Member& u : _units)
        {
            Creature* c = ObjectAccessor::GetCreature(*owner, u.guid);
            if (!c || !c->IsInWorld() || !c->IsAlive() || c->GetMap() != owner->GetMap())
            {
                events.emplace_back(u.guid, Event::Gone);
                continue;
            }

            switch (u.glow.Update(diff))
            {
                case GlowStep::GlowStart:
                    events.emplace_back(u.guid, Event::Glow);
                    break;
                case GlowStep::Fire:
                    events.emplace_back(u.guid, Event::Fire);
                    break;
                default:
                    break;
            }

            if (u.phase.Phase() == RoamPhase::Chase)
            {
                Unit* mark = ObjectAccessor::GetUnit(*c, u.join.chase);
                bool const markGone = !mark || !mark->IsAlive() || !mark->IsInWorld() || mark->GetMap() != c->GetMap()
                    || !u.chaser.Active();
                RoamPhase const now = u.phase.Update(diff, markGone);
                if (now == RoamPhase::Chase)
                {
                    u.chaser.Update(c, diff);
                    continue;
                }
                u.chaser.Stop(c);
                events.emplace_back(u.guid, Event::ChaseEnd);
                if (now == RoamPhase::Ended)
                    continue;
                NextLeg(c, u);
                continue;
            }
            if (u.phase.Phase() == RoamPhase::Ended)
                continue;

            if (u.walker.Active())
            {
                u.walker.Update(c, diff);
                if (u.walker.Active())
                    continue;
                NextLeg(c, u);       // arrived or stuck: the next leg at once
                continue;
            }
            if (u.holding)
                continue;
            if (u.retryMs > diff)
            {
                u.retryMs -= diff;
                continue;
            }
            u.retryMs = 0;
            NextLeg(c, u);
        }

        // The callbacks run after the sweep (they may add or remove units).
        for (auto const& [guid, event] : events)
        {
            auto it = std::find_if(_units.begin(), _units.end(), [g = guid](Member const& m) { return m.guid == g; });
            if (it == _units.end())
                continue;
            Creature* c = ObjectAccessor::GetCreature(*owner, guid);
            switch (event)
            {
                case Event::Gone:
                    LOG_INFO(kLogCategory, "{} gone guid={} count={}", _spec.logPrefix, guid.ToString(),
                        _units.size() - 1);
                    Remove(owner, guid);
                    break;
                case Event::Glow:
                {
                    if (!c)
                        break;
                    CancelCircle(owner, *it);
                    if (_spec.glowSpell)
                        c->CastSpell(c, _spec.glowSpell, true);
                    BossMechanics::MechanicHandle h;
                    if (_spec.onGlow)
                        h = _spec.onGlow(owner, c);
                    // onGlow may have changed the set: find the unit again.
                    auto again = std::find_if(_units.begin(), _units.end(),
                        [g = guid](Member const& m) { return m.guid == g; });
                    if (again != _units.end())
                        again->circle = h;
                    else if (h.IsValid())
                        Mechanic::Cancel(owner, h);
                    LOG_DEBUG(kLogCategory, "{} glow unit={} circle={}", _spec.logPrefix, c->GetName(), h.id);
                    break;
                }
                case Event::Fire:
                    if (c && _spec.onFire)
                        _spec.onFire(owner, c);
                    break;
                case Event::ChaseEnd:
                {
                    bool const ended = it->phase.Phase() == RoamPhase::Ended;
                    if (c && _spec.onChaseEnd)
                        _spec.onChaseEnd(owner, c);
                    LOG_INFO(kLogCategory, "{} chase-end unit={} then={}", _spec.logPrefix,
                        c ? c->GetName() : guid.ToString(), ended ? "end" : "roam");
                    if (ended)
                    {
                        Remove(owner, guid);
                        if (c)
                            c->DespawnOrUnsummon();
                    }
                    break;
                }
            }
        }
    }

    void Roamers::Stop(Unit* owner)
    {
        std::vector<Member> all;
        all.swap(_units);
        for (Member& u : all)
        {
            CancelCircle(owner, u);
            Creature* c = owner ? ObjectAccessor::GetCreature(*owner, u.guid) : nullptr;
            u.walker.Stop(c);
            u.chaser.Stop(c);
        }
    }

    void Roamers::DespawnAll(Unit* owner)
    {
        std::vector<ObjectGuid> const guids = Guids();
        Stop(owner);
        if (!owner)
            return;
        for (ObjectGuid const& g : guids)
            if (Creature* c = ObjectAccessor::GetCreature(*owner, g))
                c->DespawnOrUnsummon();
    }
}
