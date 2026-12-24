/*
 * mod-dungeon-bosses, Molten Core: a Living Meteor's run and, for a hunted bot, its lead in front of a trap (HANDOFF
 * section 7 #29 A; the rule is MeteorLead in RagnarosLogic.h). One code for boss_ragnaros_rework.cpp and for its drill
 * (DrillMoltenCoreBosses.cpp).
 *
 * A bot that is led has a Spot of its own instead of the run from the meteor: the run is started again without its Flee
 * circle, on the same player, and again with it when the lead ends. A person is never led: the run is what it was.
 *
 * Also one code for the two: AimedThrow, the place of a Wrath aimed at a meteor, named again as that one moves (ruling
 * R3), and HeldPlaces, the bots' places from stage 2 on (ruling R2). Bots only, both.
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
#include "StringFormat.h"
#include <algorithm>
#include <functional>
#include <optional>
#include <string>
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

    // The floor at `at` (of the map), known to lie about at `nearZ`. `on` searches downward from 2 yd over the height
    // it is given, and what BM takes for a floor is at most 3 yd higher than asked: uphill both see nothing. So the
    // search starts higher.
    inline std::optional<Position> FloorAt(WorldObject const* on, Vec2 at, float nearZ)
    {
        float const z = on->GetMapHeight(at.x, at.y, nearZ + Floor::kGroundUpYd);
        return z > INVALID_HEIGHT ? std::optional<Position>(Position(at.x, at.y, z, 0.f)) : std::nullopt;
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
                Position const spot = FloorAt(prey, at, prey->GetPositionZ())
                    .value_or(Position(at.x, at.y, prey->GetPositionZ(), 0.f));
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
            float z = walker->GetPositionZ();
            for (float at = std::min(yd, 3.f); ; at = std::min(yd, at + 3.f))
            {
                Vec2 const p = DungeonKit::Advance(from, bearing, at);
                if (laid && !laid(p))
                    return false;
                std::optional<Position> const spot = FloorAt(walker, p, z);
                std::optional<Position> const dry = spot ? Mechanic::DryFloorNear(walker, *spot, 2.f, 0.f)
                    : std::nullopt;
                if (!dry)
                    return false;
                z = dry->GetPositionZ();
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

    // AimUsable for `carrier` at `spot` (of the map), with every trap that lies there. `laid`: the drill's lava; unset:
    // the map's own ground says it all.
    inline bool AimFits(Player* carrier, Vec2 spot, bool hunted, std::vector<Player*> const& raid,
        std::vector<TrapSpot> const& traps, std::function<bool(Vec2)> const& laid = {})
    {
        std::vector<Vec2> others;
        for (Player const* p : raid)
            if (p != carrier && p->IsAlive())
                others.push_back(DungeonKit::PlaneOf(p));
        // The map last: it is the dear one.
        if (!AimUsable(spot, DungeonKit::PlaneOf(carrier), hunted, true, others, traps) || (laid && !laid(spot)))
            return false;
        std::optional<Position> const floor = FloorAt(carrier, spot, carrier->GetPositionZ());
        return floor && Mechanic::DryFloorNear(carrier, *floor, 1.f, 0.f);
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

        void Begin(std::uint32_t circle, ObjectGuid carrier, ObjectGuid meteor, Vec2 spot, std::uint32_t nowMs)
        {
            _circle = circle;
            _carrier = carrier;
            _meteor = meteor;
            _spot = spot;
            _namedAt = nowMs;
            _landsAt = nowMs + Tune::kWrathMs;
            _again = 0;
        }

        void End() { _circle = 0; }
        bool Active() const { return _circle != 0; }
        ObjectGuid Carrier() const { return _carrier; }
        ObjectGuid Meteor() const { return _meteor; }
        Vec2 Spot() const { return _spot; }
        std::uint32_t Again() const { return _again; }

        // The place named again? `body` is its meteor, `fits` whether its carrier may be sent there. One that no longer
        // has a trap on its flight, or whose next place is not fit, keeps the last.
        bool Update(Creature* him, std::uint32_t nowMs, Creature* body, std::optional<Vec2> prey,
            std::vector<TrapSpot> const& traps, BossMechanics::SpotBounds const& bounds,
            std::function<bool(Vec2)> const& fits)
        {
            if (!Active() || !AimAgain(nowMs, _landsAt, nowMs - _namedAt))
                return false;
            _namedAt = nowMs;
            // On the side it has: the last place, not the carrier on his way, says which.
            std::optional<Vec2> const spot = AimSpot(DungeonKit::PlaneOf(him), DungeonKit::PlaneOf(body), prey, _spot,
                _landsAt - nowMs, traps);
            if (!spot || !fits(*spot))
                return false;
            Position const at = FloorAt(body, *spot, body->GetPositionZ())
                .value_or(Position(spot->x, spot->y, body->GetPositionZ(), 0.f));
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
        ObjectGuid _carrier;
        ObjectGuid _meteor;
        Vec2 _spot;
        std::uint32_t _namedAt = 0;
        std::uint32_t _landsAt = 0;
        std::uint32_t _again = 0;
    };

    // One group's places, each bot's its own: the melee's at the ledge's mouth (RagnarosFloor.h MeleePlace), the ranged
    // bots' and the healers' on the ground outside from which his throws end dry (StripPlace), some healers' among the
    // ranged (PostsFor). Kept while no trap lies on it (outside: nor where the throw ends) and named anew before it
    // falls due. A place is a hard one to a bot, so nobody has one while anything else calls him. With many bots or
    // traps the places can run out: whoever gets none fights as playerbots does, on his own spot, and is asked again
    // with the next renewal.
    class HeldPlaces
    {
    public:
        // The list of places is made here, not in the fight.
        explicit HeldPlaces(Floor::Job job) : _job(job)
        {
            if (job != Floor::Job::Melee)
                Floor::StripPlaces(job);
        }

        struct Scene
        {
            bool allowed = false;                       // he is up, and nothing calls the group as a whole
            bool atMouth = true;                        // his victim is there (VictimAtMouth): for the healers
            std::function<bool(Player*)> called;        // something calls this one
            std::vector<Vec2> circles;                  // the Wrath's carriers, for whoever stands beside one
            std::vector<TrapSpot> traps;                // every one that lies there, armed or not
            std::vector<Vec2> taken;                    // the other groups' places
            std::vector<Vec2> healers;                  // the healers' among them, for the ranged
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
            std::vector<Player*> all;                   // the whole group, called or not
            std::vector<Player*> group;
            BossMechanics::RoleProvider const& roles = BossMechanics::GetRoleProvider();
            for (Player* p : raid)
                if (scene.allowed && p->IsAlive() && MoltenCoreKit::IsBotPlayer(p) && !p->HasTankSpec()
                    && Mine(p, roles.Get(him, p)))
                {
                    all.push_back(p);
                    if (!scene.called(p) && !BesideWrath(scene.circles, p))
                        group.push_back(p);
                }

            auto const gone = [him](ObjectGuid const& guid)
            {
                Player const* const p = ObjectAccessor::GetPlayer(*him, guid);
                return !p || !p->IsAlive();
            };
            // The posts first, also while his victim is away from the mouth: the other healers have no place then.
            bool const posted = _job == Floor::Job::Healer && !all.empty() && Posts(scene, all, group, gone);
            if (_job == Floor::Job::Healer && !scene.atMouth)
                std::erase_if(group, [this](Player const* p) { return !_posts.count(p->GetGUID()); });
            for (Player const* p : group)
                who.insert(p->GetGUID());
            bool const other = posted || who != _who;
            bool const trapped = std::any_of(_places.begin(), _places.end(), [this, &scene](auto const& kv)
                { return Trapped(scene, kv.second); });
            if (!other && !trapped && (who.empty() || _spotMs < Tune::kMeleeSpotRenewMs))
                return false;

            Mechanic::Cancel(him, _spots);
            _spots = {};
            _spotMs = 0;
            _who = who;
            _given.clear();
            _why = {};
            GuidSet const before = std::exchange(_without, {});
            if (who.empty())
                return other;

            std::erase_if(_places, [&](auto const& kv) { return gone(kv.first) || Trapped(scene, kv.second); });
            // Outside, the first place is the nearest to the healers' middle: for whoever is nearest to it himself.
            if (_job != Floor::Job::Melee)
                Nearest(group, scene.world(Floor::StripMiddle()));

            Floor::StripWish wish;
            wish.job = _job;
            wish.never = _never;
            for (TrapSpot t : scene.traps)
            {
                t.at = scene.room(t.at);
                wish.traps.push_back(t);
            }
            for (Vec2 const at : scene.healers)
                wish.healers.push_back(scene.room(at));
            bool full = false;              // the search that failed for one fails for the next
            for (Player* p : group)
            {
                auto had = _places.find(p->GetGUID());
                if (had == _places.end())
                {
                    auto const post = _posts.find(p->GetGUID());
                    wish.post = post != _posts.end() ? std::optional<std::size_t>(post->second) : std::nullopt;
                    std::optional<Position> const at = full && !wish.post ? std::nullopt
                        : PlaceFor(him, p, scene, wish);
                    if (!at)
                    {
                        full = full || (!wish.post && _why.full);
                        _without.insert(p->GetGUID());
                        continue;
                    }
                    had = _places.emplace(p->GetGUID(), *at).first;
                }
                _given.emplace(p->GetGUID(), had->second);
            }
            // What the map refused outside it refuses for good. At the mouth a place may have been a trap's fault.
            if (_job != Floor::Job::Melee)
                _never = wish.never;
            if (!_given.empty())
                _spots = Mechanic::Spot(him, _given, Milliseconds(Tune::kMeleeSpotMs), _job == Floor::Job::Melee
                    ? Tune::kMeleeSpotYd : Tune::kStripSpotYd).NoTelegraph().Within(scene.bounds).Handle();
            return other || trapped || before != _without;
        }

        std::unordered_map<ObjectGuid, Position> const& Given() const { return _given; }
        GuidSet const& Without() const { return _without; }     // who should have one, and none is free
        std::size_t Asked() const { return _who.size(); }

        // For the log: how many should have a place, how many have none and why, and what the map refused.
        std::string Line() const
        {
            std::string line = Acore::StringFormat("given={} asked={} refused={}", _given.size(), _who.size(),
                _without.size());
            if (!_without.empty())
                line += _why.full ? " reason=no-free-place" : " reason=map-refused-60";
            if (_why.noFloor || _why.noEnd || _why.trapped)
                line += Acore::StringFormat(" now_no_floor={} now_no_throw_end={} now_trapped={}", _why.noFloor,
                    _why.noEnd, _why.trapped);
            if (_job != Floor::Job::Melee)
                line += Acore::StringFormat(" map_refused={}/{}", _never.size(), Floor::StripPlaces(_job).size());
            if (_job == Floor::Job::Healer)
                line += Acore::StringFormat(" posts={}", _posts.size());
            return line;
        }

        // Every one that is somebody's, given now or kept for him.
        void AddTo(std::vector<Vec2>& taken) const
        {
            for (auto const& kv : _places)
                taken.push_back(PlaneOf(kv.second));
        }

        void Drop(Creature* him)
        {
            Mechanic::Cancel(him, _spots);
            _spots = {};
            _who.clear();
            _given.clear();
            _without.clear();
            _places.clear();
            _posts.clear();
            _never.clear();
            _why = {};
        }

    private:
        static Vec2 PlaneOf(Position const& at) { return { at.GetPositionX(), at.GetPositionY() }; }

        static void Nearest(std::vector<Player*>& group, Vec2 to)
        {
            std::stable_sort(group.begin(), group.end(), [to](Player* a, Player* b)
            {
                return DungeonKit::Distance(DungeonKit::PlaneOf(a), to)
                    < DungeonKit::Distance(DungeonKit::PlaneOf(b), to);
            });
        }

        bool Mine(Player* p, BossMechanics::Role role) const
        {
            if (_job == Floor::Job::Healer)
                return role == BossMechanics::Role::Healer;
            return role == BossMechanics::Role::Damage
                && BossMechanics::IsMeleeDamageDealer(p) == (_job == Floor::Job::Melee);
        }

        // Does he stand in or right beside the circle of one of the Wrath's carriers, or would his place? By the place
        // too, or he stepped out, was sent back into the circle, and so on.
        bool BesideWrath(std::vector<Vec2> const& circles, Player const* p) const
        {
            auto const place = _places.find(p->GetGUID());
            return std::any_of(circles.begin(), circles.end(), [&](Vec2 c)
            {
                return DungeonKit::Distance(c, DungeonKit::PlaneOf(p)) <= Tune::kWrathYd + 0.5f
                    || (place != _places.end() && DungeonKit::Distance(c, PlaneOf(place->second))
                    <= Tune::kWrathYd + 0.5f);
            });
        }

        // Who stands among the ranged: as many as the living healers allow, each for as long as he lives. A new one is
        // the nearest to the post, and gives up the place he had. Did a post change hands?
        template <typename Gone>
        bool Posts(Scene const& scene, std::vector<Player*> const& all, std::vector<Player*> const& group,
            Gone const& gone)
        {
            std::size_t const want = Floor::PostsFor(all.size());
            bool changed = false;
            std::erase_if(_posts, [&](auto const& kv)
            {
                bool const over = kv.second >= want;
                if (over)
                    _places.erase(kv.first);
                bool const ends = over || gone(kv.first);
                changed = changed || ends;
                return ends;
            });
            for (std::size_t post = 0; post < want; ++post)
            {
                if (std::any_of(_posts.begin(), _posts.end(), [post](auto const& kv) { return kv.second == post; }))
                    continue;
                std::vector<Player*> free;
                for (Player* p : group)
                    if (!_posts.count(p->GetGUID()))
                        free.push_back(p);
                if (free.empty())
                    return changed;
                Nearest(free, scene.world(Floor::PostSpot(post)));
                _posts.emplace(free.front()->GetGUID(), post);
                _places.erase(free.front()->GetGUID());
                changed = true;
            }
            return changed;
        }

        // The first free one that the map's own ground agrees with.
        std::optional<Position> PlaceFor(Creature* him, Player* p, Scene const& scene, Floor::StripWish& wish)
        {
            wish.taken.clear();
            for (auto const& kv : _places)
                wish.taken.push_back(scene.room(PlaneOf(kv.second)));
            for (Vec2 const at : scene.taken)
                wish.taken.push_back(scene.room(at));
            std::optional<Point3> const place = Floor::HeldPlace(wish, scene.nearZ, _why,
                [&](Vec2 at, float fromZ) -> std::optional<float>
                {
                    Vec2 const to = scene.world(at);
                    float const z = him->GetMapHeight(to.x, to.y, fromZ);
                    return z > INVALID_HEIGHT ? std::optional<float>(z) : std::nullopt;
                },
                [&](Point3 const& at, float clearYd, float mostYd) -> std::optional<Point3>
                {
                    Vec2 const to = scene.world(at.XY());
                    std::optional<Position> const dry = Mechanic::DryFloorNear(p, Position(to.x, to.y, at.z, 0.f),
                        clearYd, mostYd);
                    if (!dry)
                        return std::nullopt;
                    Vec2 const back = scene.room(PlaneOf(*dry));
                    return Point3{ back.x, back.y, dry->GetPositionZ(), 0.f };
                });
            if (!place)
                return std::nullopt;
            Vec2 const to = scene.world(place->XY());
            return Position(to.x, to.y, place->z, 0.f);
        }

        bool Trapped(Scene const& scene, Position const& place) const
        {
            if (_job != Floor::Job::Melee)
            {
                std::vector<TrapSpot> traps = scene.traps;
                for (TrapSpot& t : traps)
                    t.at = scene.room(t.at);
                return Floor::StripTrapped(scene.room(PlaneOf(place)), traps);
            }
            return std::any_of(scene.traps.begin(), scene.traps.end(), [&place](TrapSpot const& t)
                { return DungeonKit::Distance(t.at, PlaneOf(place)) < Tune::kMeleeTrapClearYd; });
        }

        Floor::Job _job;
        std::uint32_t _lookMs = 0;
        std::uint32_t _spotMs = 0;
        GuidSet _who;                                       // who should have one now
        GuidSet _without;
        std::unordered_map<ObjectGuid, Position> _given;
        std::unordered_map<ObjectGuid, Position> _places;   // of everybody who had one
        std::unordered_map<ObjectGuid, std::size_t> _posts; // the healers among the ranged
        std::vector<Vec2> _never;                           // the map has no dry floor there, or none where one lands
        Floor::Refusals _why;                               // of the last search
        BossMechanics::MechanicHandle _spots;
    };
}

#endif
