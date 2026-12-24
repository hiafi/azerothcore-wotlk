/*
 * mod-dungeon-bosses, Molten Core: a Living Meteor's run and, for a hunted bot, its lead in front of a trap (HANDOFF
 * section 7 #29 A; the rule is MeteorLead in RagnarosLogic.h). One code for boss_ragnaros_rework.cpp and for its drill
 * (DrillMoltenCoreBosses.cpp).
 *
 * A bot that is led has a Spot of its own instead of the run from the meteor: the run is started again without its Flee
 * circle, on the same player, and again with it when the lead ends. A person is never led: the run is what it was.
 *
 * Also one code for the two: AimedThrow, the place of a Wrath aimed at a meteor, named again as that one moves (ruling
 * R3), and MeleeAtMouth, the melee bots' places from stage 2 on (ruling R2). Bots only, both.
 * Mirrored stock code (AGENTS.md credit rule): none.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_RAGNAROS_LEAD_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_RAGNAROS_LEAD_H

#include "BossMechanics.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "MoltenCoreKit.h"
#include "MechanicProviders.h"
#include "MoltenCoreShared.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RagnarosFloor.h"
#include "RagnarosLogic.h"
#include <algorithm>
#include <functional>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace McRagnaros
{
    using MeteorTouched = std::function<void(Creature* chaser, Unit* target)>;

    // `fleeYd` 0: its bot is led.
    inline MoltenCoreKit::RunnerSpec MeteorRun(float fleeYd, std::uint32_t markAura, MeteorTouched touched)
    {
        MoltenCoreKit::RunnerSpec spec;
        spec.chase.speed = Tune::kMeteorSpeed;
        spec.chase.honorSlows = false;
        spec.chase.reach = Tune::kMeteorReachYd;
        spec.chase.pauseOnControl = Milliseconds(0);
        spec.chase.endOnArrive = true;
        spec.chase.fixate = false;
        spec.fleeYd = fleeYd;
        spec.markAura = markAura;
        spec.tag = TAG_METEOR;
        spec.onArrive = std::move(touched);
        return spec;
    }

    // One meteor's. Update after the run's own, while it hunts; Drop when the meteor is gone, resting or thrown.
    class LedMeteor
    {
    public:
        struct Scene
        {
            bool allowed = false;               // nothing is about to burn, and the hunted one is free to walk
            std::uint32_t landsInMs = kNever;   // the next Wrath's throws
            std::vector<TrapSpot> traps;        // the armed ones
            std::uint32_t barred = 0;           // the one no meteor may be led to
            std::uint32_t markAura = 0;
            BossMechanics::SpotBounds bounds;
            MeteorTouched touched;
            std::function<bool(Vec2)> dry;      // the drill's laid lava; unset: the map's own ground says it all
        };

        bool Active() const { return _lead.Active(); }
        std::uint32_t Trap() const { return _lead.Active() ? _lead.Plan().trap : 0; }

        // What it did, for the log.
        MeteorLead::Step Update(Creature* him, Creature* body, MoltenCoreKit::FixatedRunner& run, Scene const& scene,
            std::vector<Player*> const& raid)
        {
            Player* const prey = run.Active() ? ObjectAccessor::GetPlayer(*him, run.Target()) : nullptr;
            std::optional<LeadView> view;
            if (scene.allowed && prey && prey->IsAlive() && MoltenCoreKit::IsBotPlayer(prey))
            {
                view.emplace();
                view->boss = DungeonKit::PlaneOf(him);
                view->meteor = DungeonKit::PlaneOf(body);
                view->prey = DungeonKit::PlaneOf(prey);
                view->landsInMs = scene.landsInMs;
                view->traps = scene.traps;
                view->barred = scene.barred;
                for (Player* p : raid)
                    if (p != prey)
                        view->others.push_back(DungeonKit::PlaneOf(p));
            }
            bool const led = _lead.Active();
            MeteorLead::Step const step = _lead.Update(view, [prey, &scene](Vec2 from, Vec2 to)
            {
                return DryAllTheWay(prey, from, to, scene.dry);
            });
            if (step == MeteorLead::Step::Go)
            {
                Mechanic::Cancel(him, _spot);
                // The meteor stays on its player; only the circle the bot runs from goes.
                if (!led && !run.Start(him, body, prey, MeteorRun(0.f, scene.markAura, scene.touched)))
                {
                    _lead.Reset();
                    return MeteorLead::Step::None;
                }
                Vec2 const at = _lead.Plan().wait;
                Position spot(at.x, at.y, prey->GetPositionZ(), 0.f);
                prey->UpdateGroundPositionZ(at.x, at.y, spot.m_positionZ);
                std::unordered_map<ObjectGuid, Position> const spots{ { prey->GetGUID(), spot } };
                _spot = Mechanic::Spot(him, spots, Milliseconds(scene.landsInMs), Tune::kLeadSpotYd).NoTelegraph()
                    .Within(scene.bounds).Handle();
            }
            else if (step == MeteorLead::Step::Stop)
            {
                Mechanic::Cancel(him, _spot);
                _spot = {};
                if (prey && prey->IsAlive())
                    run.Start(him, body, prey, MeteorRun(Tune::kMeteorFleeYd, scene.markAura, scene.touched));
            }
            return step;
        }

        void Drop(Creature* him)
        {
            _lead.Reset();
            Mechanic::Cancel(him, _spot);
            _spot = {};
        }

    private:
        static bool DryAllTheWay(Player* walker, Vec2 from, Vec2 to, std::function<bool(Vec2)> const& laid)
        {
            float const yd = DungeonKit::Distance(from, to);
            float const bearing = DungeonKit::BearingTo(from, to);
            for (float at = std::min(yd, 3.f); ; at = std::min(yd, at + 3.f))
            {
                Vec2 const p = DungeonKit::Advance(from, bearing, at);
                if (laid && !laid(p))
                    return false;
                Position const spot(p.x, p.y, walker->GetPositionZ(), 0.f);
                std::optional<Position> const dry = Mechanic::DryFloorNear(walker, spot, 2.f, 0.f);
                if (!dry)
                    return false;
                if (at >= yd)
                    return true;
            }
        }

        MeteorLead _lead;
        BossMechanics::MechanicHandle _spot;
    };

    // A meteor's prey, if it hunts one.
    inline std::optional<Vec2> PreyAt(WorldObject const* him, MoltenCoreKit::FixatedRunner const& run)
    {
        Player const* const prey = run.Active() ? ObjectAccessor::GetPlayer(*him, run.Target()) : nullptr;
        return prey ? std::optional<Vec2>(DungeonKit::PlaneOf(prey)) : std::nullopt;
    }

    // One Wrath's aimed circle. Its carrier's bot looks for its place once a circle, unless the place is one that
    // opens ("enterable"): then it looks again every 250 ms until it stands there. This one opens with the circle; the
    // id is the circle's own, so no zone is lifted for it.
    class AimedThrow
    {
    public:
        static BossMechanics::DropSpotRule Rule(std::uint32_t circle, Position const& at,
            BossMechanics::SpotBounds const& bounds)
        {
            return BossMechanics::DropSpotRule().Prefer(at, Tune::kAimSpotYd, circle)
                .MaxDwell(Milliseconds(Tune::kWrathMs)).Within(bounds);
        }

        void Begin(std::uint32_t circle, ObjectGuid meteor, Vec2 spot, std::uint32_t nowMs)
        {
            _circle = circle;
            _meteor = meteor;
            _spot = spot;
            _namedAt = nowMs;
            _landsAt = nowMs + Tune::kWrathMs;
            _again = 0;
        }

        void End() { _circle = 0; }
        bool Active() const { return _circle != 0; }
        ObjectGuid Meteor() const { return _meteor; }
        Vec2 Spot() const { return _spot; }
        std::uint32_t Again() const { return _again; }

        // The place named again? `body` is its meteor. One that no longer has a trap on its flight keeps the last.
        bool Update(Creature* him, std::uint32_t nowMs, Creature* body, std::optional<Vec2> prey,
            std::vector<TrapSpot> const& traps, BossMechanics::SpotBounds const& bounds)
        {
            if (!Active() || !AimAgain(nowMs, _landsAt, nowMs - _namedAt))
                return false;
            _namedAt = nowMs;
            // On the side it has: the last place, not the carrier on his way, says which.
            std::optional<Vec2> const spot = AimSpot(DungeonKit::PlaneOf(him), DungeonKit::PlaneOf(body), prey, _spot,
                _landsAt - nowMs, traps);
            if (!spot)
                return false;
            Position at(spot->x, spot->y, body->GetPositionZ(), 0.f);
            body->UpdateGroundPositionZ(at.m_positionX, at.m_positionY, at.m_positionZ);
            BossMechanics::MechanicRef circle(him->GetMap(), _circle, false);
            if (!circle.IsValid())
                return false;
            circle.DropSpot(Rule(_circle, at, bounds));
            _spot = *spot;
            ++_again;
            return true;
        }

    private:
        std::uint32_t _circle = 0;
        ObjectGuid _meteor;
        Vec2 _spot;
        std::uint32_t _namedAt = 0;
        std::uint32_t _landsAt = 0;
        std::uint32_t _again = 0;
    };

    // Each melee bot's place of its own at the ledge's mouth (RagnarosFloor.h MeleePlace), kept while no trap lies on
    // it and named anew before it falls due. A place is a hard one to a bot, so nobody has one while anything else
    // calls him. With many traps at the mouth the places can run out: whoever gets none fights as playerbots does, on
    // his own spot near him, and is asked again with the next renewal.
    class MeleeAtMouth
    {
    public:
        struct Scene
        {
            bool allowed = false;                       // he is up, and nothing calls the melee as a whole
            std::function<bool(Player*)> called;        // something calls this one
            std::vector<TrapSpot> traps;                // every one that lies there, armed or not
            std::function<Vec2(Vec2)> room;             // from the map to the yards of RagnarosFloor.h
            std::function<Vec2(Vec2)> world;            // ... and back
            float nearZ = 0.f;
            BossMechanics::SpotBounds bounds;
        };

        // Is it time to look? The scene is made only then.
        bool Look(std::uint32_t diff)
        {
            _lookMs += diff;
            _spotMs += diff;
            if (_lookMs < Tune::kMeleeLookMs)
                return false;
            _lookMs = 0;
            return true;
        }

        // Did it change who should have a place, or who has none?
        bool Update(Creature* him, Scene const& scene, std::vector<Player*> const& raid)
        {
            GuidSet who;
            std::vector<Player*> melee;
            BossMechanics::RoleProvider const& roles = BossMechanics::GetRoleProvider();
            for (Player* p : raid)
                if (scene.allowed && p->IsAlive() && MoltenCoreKit::IsBotPlayer(p) && !p->HasTankSpec()
                    && roles.Get(him, p) == BossMechanics::Role::Damage && BossMechanics::IsMeleeDamageDealer(p)
                    && !scene.called(p))
                {
                    who.insert(p->GetGUID());
                    melee.push_back(p);
                }
            bool const other = who != _who;
            bool const trapped = std::any_of(_places.begin(), _places.end(), [&scene](auto const& kv)
                { return OnTrap(scene, kv.second); });
            if (!other && !trapped && (who.empty() || _spotMs < Tune::kMeleeSpotRenewMs))
                return false;

            Mechanic::Cancel(him, _spots);
            _spots = {};
            _spotMs = 0;
            _who = who;
            _given.clear();
            GuidSet const before = std::exchange(_without, {});
            if (who.empty())
                return other;

            std::erase_if(_places, [&](auto const& kv)
            {
                Player const* const p = ObjectAccessor::GetPlayer(*him, kv.first);
                return !p || !p->IsAlive() || OnTrap(scene, kv.second);
            });
            std::vector<TrapSpot> traps = scene.traps;
            for (TrapSpot& t : traps)
                t.at = scene.room(t.at);
            bool full = false;              // the search that failed for one fails for the next
            for (Player* p : melee)
            {
                auto had = _places.find(p->GetGUID());
                if (had == _places.end())
                {
                    std::optional<Position> const at = full ? std::nullopt : PlaceFor(him, p, scene, traps);
                    if (!at)
                    {
                        full = true;
                        _without.insert(p->GetGUID());
                        continue;
                    }
                    had = _places.emplace(p->GetGUID(), *at).first;
                }
                _given.emplace(p->GetGUID(), had->second);
            }
            if (!_given.empty())
                _spots = Mechanic::Spot(him, _given, Milliseconds(Tune::kMeleeSpotMs), Tune::kMeleeSpotYd)
                    .NoTelegraph().Within(scene.bounds).Handle();
            return other || trapped || before != _without;
        }

        std::unordered_map<ObjectGuid, Position> const& Given() const { return _given; }
        GuidSet const& Without() const { return _without; }     // who should have one, and none is free

        void Drop(Creature* him)
        {
            Mechanic::Cancel(him, _spots);
            _spots = {};
            _who.clear();
            _given.clear();
            _without.clear();
            _places.clear();
        }

    private:
        static Vec2 PlaneOf(Position const& at) { return { at.GetPositionX(), at.GetPositionY() }; }

        // The first free one that the map's own ground agrees with.
        std::optional<Position> PlaceFor(Creature* him, Player* p, Scene const& scene,
            std::vector<TrapSpot> const& traps) const
        {
            constexpr int kTries = 4;
            std::vector<Vec2> taken;
            for (auto const& kv : _places)
                taken.push_back(scene.room(PlaneOf(kv.second)));
            for (int i = 0; i < kTries; ++i)
            {
                std::optional<Vec2> const place = Floor::MeleePlace(taken, traps);
                if (!place)
                    return std::nullopt;
                Vec2 const to = scene.world(*place);
                Position at(to.x, to.y, scene.nearZ, 0.f);
                him->UpdateGroundPositionZ(at.m_positionX, at.m_positionY, at.m_positionZ);
                // Moved onto dry ground it may lie by a trap: no place then, or it is given up at the next look.
                if (std::optional<Position> const dry = Mechanic::DryFloorNear(p, at, 1.f, 2.f);
                    dry && !OnTrap(scene, *dry))
                    return dry;
                taken.push_back(*place);
            }
            return std::nullopt;
        }

        static bool OnTrap(Scene const& scene, Position const& place)
        {
            return std::any_of(scene.traps.begin(), scene.traps.end(), [&place](TrapSpot const& t)
                { return DungeonKit::Distance(t.at, PlaneOf(place)) < Tune::kMeleeTrapClearYd; });
        }

        std::uint32_t _lookMs = 0;
        std::uint32_t _spotMs = 0;
        GuidSet _who;                                       // who should have one now
        GuidSet _without;
        std::unordered_map<ObjectGuid, Position> _given;
        std::unordered_map<ObjectGuid, Position> _places;   // of everybody who had one
        BossMechanics::MechanicHandle _spots;
    };
}

#endif
