/*
 * mod-dungeon-bosses, Stormwind Stockade: the GuardToss hostage trick (HostageTricks.h), Hamhock's HH1 (WP-D5), owner
 * parameterized so the hard mode's Brute (D6H, HM5) throws a Rescued Stockade Guard with the same code. Its numbers
 * come from the spec struct the caller passes; its pure rules (the landing grid and pick, the tuning it shares with
 * Hamhock) live in HamhockLogic.h.
 *
 *   Throw      refused while one of this helper's tosses is scooped or in the air, with no victim or no landing even
 *              by the fallback. The owner casts the scoop bar (SPELL_TOSS_SCOOP, 1.5 s, InterruptFlags 0; a second
 *              helper of the same owner started in the same tick shares the bar: Hamhock's heroic pair) and says
 *              `scoopText`; the victim's shackles come off (StockadeRework::ReleaseShackles).
 *   Flight     at the bar's end the landing is picked again on the players' spots then (s7 #19 A: 8 to 18 yd from the
 *              nearest player, else the floor point farthest from everyone if at least 6 yd; never within
 *              kGoldApartYd of another live toss of the same owner); the victim flies there in 3.5 s (MoveJump with a
 *              6 yd arc: HamhockLogic.h Tune::kTossArcHeightYd) under a gold 1-body registry Soak (tag 466, players
 *              only; Hamhock's heroic: Winded players are not eligible). A captured guard yells in the air.
 *   Catch      the Soak resolves at the landing: the eligible player inside nearest its center catches (the catch hit,
 *              Physical, no Weakened, the tank row on the tank; Hamhock's heroic: Winded 20 s and their Static
 *              cleared); the victim lands alive and, with `walkBackToPile`, walks back to where he was scooped (bound
 *              again there when he is one of the instance's hostages; `runBackToPile` runs, Hamhock's heroic: R-1-B Q1
 *              B). Outcome::Saved.
 *   Drop       an empty circle: the victim dies on the stone (the slam and the blood looks; rule 30: DealDamage with
 *              skipCombat, no killer) and every player in the owner's fight takes `missAllPct` (Physical, no
 *              Weakened). Outcome::VictimDied (the owner adds Blood on the Stone, its yell and the lost report).
 *   Stop       only during the scoop (HM4 Shield Bash): Outcome::Stopped; a captured hostage is bound again.
 *   Clear      the Soak canceled, the walks stopped, the landing released; Outcome::Cleared for a running toss. The
 *              guard in the air still lands (his body belongs to the instance: rebuilt at a wipe, rescued at a kill).
 *
 * The registry's resolve callback only records who stood in the circle (RB-19, rule 11: never register inside it); the
 * hits and the death happen on the owner's next Update. Every firing logs "stockade-build <bossKey> toss-...". The
 * live landings of an owner are shared between its helpers through a small locked table (map threads), read by the
 * owner through HostageTricks::LiveTossLandings (Hamhock's bodies keep clear of the gold circles).
 */

#include "HostageTricks.h"
#include "BossMechanics.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "HamhockLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MovementTypedefs.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "SpellAuras.h"
#include "StockadeKit.h"
#include "StockadeRework.h"
#include "StringFormat.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <tuple>
#include <unordered_map>

using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using namespace StockadeHamhock;

namespace HostageTricks
{
    namespace
    {
        using DungeonKit::Vec2;

        Milliseconds Ms(uint32 ms)
        {
            return Milliseconds(ms);
        }

        // The live landings of every owner ((map, instance, guid raw value) -> helper id -> center), for the helpers
        // of one owner to keep apart and for the owner's other circles. Map threads may update two instances at once:
        // locked. Low guids are per map (R-1-B m-4: two Stockades give Hamhock the same guid), so the instance is part
        // of the key.
        using OwnerKey = std::tuple<uint32, uint32, uint64>;
        std::mutex gLandingsLock;
        std::map<OwnerKey, std::unordered_map<uint32, Vec2>> gLandings;
        uint32 gNextHelperId = 1;

        OwnerKey KeyOf(Creature const* owner)
        {
            if (!owner)
                return { 0u, 0u, 0u };
            Map const* map = owner->FindMap();
            return { map ? map->GetId() : 0u, map ? map->GetInstanceId() : 0u, owner->GetGUID().GetRawValue() };
        }

        void Reserve(OwnerKey const& owner, uint32 helper, Vec2 at)
        {
            std::lock_guard<std::mutex> lock(gLandingsLock);
            gLandings[owner][helper] = at;
        }

        void Release(OwnerKey const& owner, uint32 helper)
        {
            std::lock_guard<std::mutex> lock(gLandingsLock);
            auto it = gLandings.find(owner);
            if (it == gLandings.end())
                return;
            it->second.erase(helper);
            if (it->second.empty())
                gLandings.erase(it);
        }

        std::vector<Vec2> OthersOf(OwnerKey const& owner, uint32 helper)
        {
            std::vector<Vec2> out;
            std::lock_guard<std::mutex> lock(gLandingsLock);
            auto it = gLandings.find(owner);
            if (it == gLandings.end())
                return out;
            for (auto const& [id, at] : it->second)
                if (id != helper)
                    out.push_back(at);
            return out;
        }

        uint32 NewHelperId()
        {
            std::lock_guard<std::mutex> lock(gLandingsLock);
            return gNextHelperId++;
        }

        bool CountsAsPlayer(Player const* player)
        {
            return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
        }

        // The registry's resolve, recorded for the owner's next Update (RB-19).
        struct Resolved
        {
            bool done = false;
            std::vector<ObjectGuid> inside;
        };

        class StockadeGuardToss final : public GuardToss
        {
        public:
            StockadeGuardToss(Creature* owner, GuardTossSpec const& spec)
                : _map(owner ? owner->GetMap() : nullptr), _owner(owner ? owner->GetGUID() : ObjectGuid::Empty),
                _key(KeyOf(owner)), _spec(spec), _id(NewHelperId()), _arena(ArenaOf(spec))
            {
            }

            ~StockadeGuardToss() override
            {
                Release(_key, _id);
            }

            bool Throw(Creature* victim) override
            {
                Creature* owner = Owner();
                if (_state != State::Idle || !owner || !owner->IsAlive() || !victim || !victim->IsAlive())
                    return false;
                BuildCandidates(owner);
                std::optional<Position> const landing = PickLandingFor(owner);
                if (!landing)
                {
                    Log("toss-refused", Acore::StringFormat("victim={} why=no-landing candidates={}",
                        victim->GetGUID().GetCounter(), _candidates.size()));
                    return false;
                }
                if (_spec.scoopMs > 0)
                {
                    // A sibling helper of this owner started the bar in this tick: the same scoop throws both.
                    bool const shared = owner->FindCurrentSpellBySpellId(SPELL_TOSS_SCOOP) != nullptr;
                    if (!shared)
                    {
                        if (owner->HasUnitState(UNIT_STATE_CASTING))
                            return false;
                        SpellCastResult const result = owner->CastSpell(owner, SPELL_TOSS_SCOOP, false);
                        if (result != SPELL_CAST_OK)
                        {
                            Log("toss-refused", Acore::StringFormat("victim={} why=bar result={}",
                                victim->GetGUID().GetCounter(), uint32(result)));
                            return false;     // rule 15: the caller retries
                        }
                        if (_spec.scoopText && owner->IsAIEnabled)
                            owner->AI()->Talk(*_spec.scoopText);
                    }
                }
                _victim = victim->GetGUID();
                _from = victim->GetPosition();
                _landing = *landing;
                _state = State::Scooping;
                _elapsed = 0;
                ++_throws;
                Reserve(_key, _id, PlaneOf(_landing));
                StockadeRework::ReleaseShackles(victim);
                victim->StopMoving();
                victim->GetMotionMaster()->Clear();
                Log("toss-scoop", Acore::StringFormat("victim={} entry={} from=({:.1f}, {:.1f}) scoop={}",
                    victim->GetGUID().GetCounter(), victim->GetEntry(), _from.GetPositionX(), _from.GetPositionY(),
                    _spec.scoopMs));
                if (_spec.scoopMs == 0)
                    StartFlight(owner, victim);
                return true;
            }

            bool InFlight() const override
            {
                return _state == State::Flying;
            }

            bool Stop(char const* why) override
            {
                if (_state != State::Scooping)
                    return false;
                Creature* victim = Victim();
                Log("toss-stopped", Acore::StringFormat("why={} victim={}", why ? why : "-",
                    victim ? victim->GetGUID().GetCounter() : 0));
                if (Creature* owner = Owner())
                    if (owner->FindCurrentSpellBySpellId(SPELL_TOSS_SCOOP))
                        owner->InterruptSpell(CURRENT_GENERIC_SPELL, false);
                if (victim)
                    Rebind(victim);
                Finish(Outcome::Stopped);
                return true;
            }

            void Update(uint32 diff) override
            {
                UpdateWalkers(diff);
                Creature* owner = Owner();
                if (_state == State::Idle || !owner)
                    return;
                Creature* victim = Victim();
                if (!victim || !victim->IsAlive())
                {
                    // Gone or dead by another hand: no catch, no drop hit.
                    Log("toss-lost", Acore::StringFormat("state={} victim gone", StateName()));
                    if (_soak)
                        Mechanic::Cancel(owner, _soak);
                    _soak = {};
                    Finish(Outcome::VictimDied);
                    return;
                }
                _elapsed += diff;
                if (_state == State::Scooping)
                {
                    if (_elapsed >= _spec.scoopMs)
                        StartFlight(owner, victim);
                    return;
                }
                bool const resolved = _resolved && _resolved->done;
                if (resolved || _elapsed >= _spec.flightMs + Tune::kResolveGraceMs)
                    Land(owner, victim, resolved);
            }

            void Clear() override
            {
                Creature* owner = Owner();
                if (_soak && owner)
                    Mechanic::Cancel(owner, _soak);
                _soak = {};
                for (Walker const& w : _walkers)
                    if (Creature* guard = Get(w.guard))
                        if (guard->IsAlive())
                            guard->StopMoving();
                _walkers.clear();
                bool const running = _state != State::Idle;
                if (running)
                {
                    Log("toss-cleared", Acore::StringFormat("state={}", StateName()));
                    Finish(Outcome::Cleared);
                }
                _resolved.reset();
                Release(_key, _id);
            }

            std::string Describe() const override
            {
                return Acore::StringFormat("toss: state={} t={} victim={} landing=({:.1f}, {:.1f}) walking={} "
                    "throws={} caught={} dropped={} fallback={} candidates={}", StateName(), _elapsed,
                    _victim.GetCounter(), _landing.GetPositionX(), _landing.GetPositionY(), _walkers.size(), _throws,
                    _caught, _dropped, _fallbacks, _candidates.size());
            }

        private:
            enum class State : uint8
            {
                Idle,
                Scooping,
                Flying,
            };

            struct Walker
            {
                ObjectGuid guard;
                Position home;
                uint32 ageMs = 0;
            };

            char const* StateName() const
            {
                switch (_state)
                {
                    case State::Scooping:
                        return "scoop";
                    case State::Flying:
                        return "flight";
                    default:
                        return "idle";
                }
            }

            static Vec2 PlaneOf(Position const& p)
            {
                return { p.GetPositionX(), p.GetPositionY() };
            }

            Creature* Get(ObjectGuid guid) const
            {
                return _map && !guid.IsEmpty() ? _map->GetCreature(guid) : nullptr;
            }

            Creature* Owner() const
            {
                return Get(_owner);
            }

            Creature* Victim() const
            {
                return Get(_victim);
            }

            void Log(char const* mechanic, std::string const& detail) const
            {
                DungeonKit::LogMechanic(StockadeRework::kLogDungeon, _spec.bossKey, mechanic, detail);
            }

            // Hamhock's own heroic: Winded and Static belong to his fight (the Brute's toss carries neither).
            bool HamhockHeroic(Creature const* owner) const
            {
                return owner && owner->GetEntry() == StockadeRework::NPC_HAMHOCK && DungeonKit::IsHeroicMap(owner);
            }

            // The players of the owner's fight: alive, not GMs, in combat with the owner, on the bounds' floor (rule 5,
            // R-1-B m-3: one in a doorway or the corridor neither steers a landing nor takes a drop).
            std::vector<Player*> FightPlayers(Creature* owner) const
            {
                std::vector<Player*> out;
                if (!_map)
                    return out;
                for (auto const& ref : _map->GetPlayers())
                {
                    Player* player = ref.GetSource();
                    if (!CountsAsPlayer(player) || !owner->IsInCombatWith(player))
                        continue;
                    if (!_arena.Empty() && !_arena.Contains(PlaneOf(player->GetPosition()), player->GetPositionZ()))
                        continue;
                    out.push_back(player);
                }
                return out;
            }

            // The bounds' regions as an arena (empty without bounds: no floor filter, no landing grid).
            static DungeonKit::Arena ArenaOf(GuardTossSpec const& spec)
            {
                DungeonKit::Arena arena;
                if (!spec.within)
                    return arena;
                for (BossMechanics::SpotBounds::Area const& area : spec.within->areas)
                {
                    if (area.radius > 0.f)
                    {
                        arena.Add(DungeonKit::ArenaRegion::Circle(PlaneOf(area.center), area.radius, area.zMin,
                            area.zMax));
                        continue;
                    }
                    std::vector<Vec2> poly;
                    for (Position const& p : area.polygon)
                        poly.push_back(PlaneOf(p));
                    if (poly.size() >= 3)
                        arena.Add(DungeonKit::ArenaRegion::Polygon(std::move(poly), area.zMin, area.zMax));
                }
                return arena;
            }

            // The landing grid, once: the bounds' arena at the owner's height, every candidate with a floor under it
            // near that height (rule 51) and clear of the open-frame props (rule 50).
            void BuildCandidates(Creature* owner)
            {
                if (_candidatesBuilt)
                    return;
                _candidatesBuilt = true;
                _floorZ = owner->GetPositionZ();
                if (_arena.Empty())
                    return;
                for (Vec2 const& p : LandingGrid(_arena, _floorZ, _spec.circleRadiusYd))
                {
                    if (StockadeRework::InsideProp(p))
                        continue;
                    float const z = owner->GetMapHeight(p.x, p.y, _floorZ + 2.f);
                    if (z <= INVALID_HEIGHT || std::fabs(z - _floorZ) > Tune::kLandingFloorZTolYd)
                        continue;
                    _candidates.push_back(p);
                    _heights.push_back(z);
                }
            }

            std::optional<Position> PickLandingFor(Creature* owner)
            {
                if (_candidates.empty())
                    return std::nullopt;
                std::vector<Vec2> players;
                for (Player* player : FightPlayers(owner))
                    players.push_back(PlaneOf(player->GetPosition()));
                std::vector<KeepApart> keep;
                for (Vec2 const& other : OthersOf(_key, _id))
                    keep.push_back({ other, Tune::kGoldApartYd });
                LandingRule rule;
                rule.minYd = _spec.landMinFromPlayersYd;
                rule.maxYd = _spec.landMaxFromPlayersYd;
                rule.fallbackMinYd = _spec.landFallbackMinYd;
                std::optional<LandingPick> const pick = PickLanding(_candidates, players, keep, rule,
                    [](std::size_t n) { return std::size_t(urand(0, uint32(n - 1))); });
                if (!pick)
                    return std::nullopt;
                if (pick->fallback)
                    ++_fallbacks;
                Vec2 const at = _candidates[pick->index];
                _lastPickFallback = pick->fallback;
                _lastPickNearest = pick->nearestYd;
                return Position(at.x, at.y, _heights[pick->index], 0.f);
            }

            void StartFlight(Creature* owner, Creature* victim)
            {
                // The landing again on the players' spots now (they moved during the scoop); the first pick stands
                // when nothing fits any more.
                if (std::optional<Position> const again = PickLandingFor(owner))
                    _landing = *again;
                Reserve(_key, _id, PlaneOf(_landing));
                float const dist = victim->GetExactDist2d(_landing.GetPositionX(), _landing.GetPositionY());
                float const seconds = float(_spec.flightMs) / 1000.f;
                float const speedXY = std::max(0.5f, dist / std::max(0.1f, seconds));
                float const speedZ = std::sqrt(2.f * float(Movement::gravity) * Tune::kTossArcHeightYd);
                victim->StopMoving();
                victim->GetMotionMaster()->Clear();
                victim->GetMotionMaster()->MoveJump(_landing.GetPositionX(), _landing.GetPositionY(),
                    _landing.GetPositionZ(), speedXY, speedZ);
                if (victim->GetEntry() == StockadeRework::NPC_CAPTURED_GUARD && victim->IsAIEnabled)
                    victim->AI()->Talk(SAY_GUARD_IN_AIR);

                _resolved = std::make_shared<Resolved>();
                std::weak_ptr<Resolved> weak = _resolved;
                BossMechanics::Eligibility eligible;
                eligible.playersOnly = true;
                if (HamhockHeroic(owner))
                    eligible.excludeAuras.push_back(SPELL_WINDED);
                MechanicRef ref = Mechanic::Soak(owner, BossMechanics::Anchor(_landing), _spec.circleRadiusYd, 1,
                    Ms(_spec.flightMs));
                ref.Eligible(eligible).Color(BossMechanics::Color::Yellow).Tag(TAG_CATCH)
                    .OnResolve([weak](BossMechanics::ResolveResult const& r)
                    {
                        if (std::shared_ptr<Resolved> const s = weak.lock())
                        {
                            s->done = true;
                            s->inside = r.hits;
                        }
                    });
                if (_spec.within)
                    ref.Within(*_spec.within);
                _soak = ref.Handle();
                _state = State::Flying;
                _elapsed = 0;
                Log("toss-throw", Acore::StringFormat("victim={} landing=({:.1f}, {:.1f}) dist={:.1f} nearest={:.1f} "
                    "fallback={} soak={}", victim->GetGUID().GetCounter(), _landing.GetPositionX(),
                    _landing.GetPositionY(), dist, _lastPickNearest, _lastPickFallback ? 1 : 0, _soak ? 1 : 0));
            }

            // The catcher: the eligible player in the circle nearest its center, from the registry's resolve, or by
            // distance when it never came (a refused registration).
            Player* Catcher(Creature* owner, bool resolved) const
            {
                bool const winded = HamhockHeroic(owner);
                Player* best = nullptr;
                float bestYd = 0.f;
                auto consider = [&](Player* player)
                {
                    if (!CountsAsPlayer(player) || (winded && player->HasAura(SPELL_WINDED)))
                        return;
                    float const d = player->GetExactDist2d(_landing.GetPositionX(), _landing.GetPositionY());
                    if (d > _spec.circleRadiusYd + 0.5f || std::fabs(player->GetPositionZ() - _landing.GetPositionZ())
                        > 5.f)
                        return;
                    if (!best || d < bestYd)
                    {
                        best = player;
                        bestYd = d;
                    }
                };
                if (resolved)
                {
                    for (ObjectGuid const& guid : _resolved->inside)
                        if (guid.IsPlayer())
                            consider(ObjectAccessor::GetPlayer(*owner, guid));
                }
                else
                {
                    for (Player* player : FightPlayers(owner))
                        consider(player);
                }
                return best;
            }

            void Land(Creature* owner, Creature* victim, bool resolved)
            {
                if (_soak)
                    Mechanic::Cancel(owner, _soak);
                _soak = {};
                Player* catcher = Catcher(owner, resolved);
                bool const hamhockHeroic = HamhockHeroic(owner);
                if (catcher)
                {
                    ++_caught;
                    DungeonKit::RegistryHitSpec hit;
                    hit.pct = _spec.catchPct;
                    hit.tankPct = _spec.catchPct;
                    hit.school = SPELL_SCHOOL_NORMAL;
                    hit.spellId = SPELL_TOSS_CATCH_HIT;
                    hit.weakened = false;       // a done job (SP HH1)
                    hit.tag = TAG_CATCH_HIT;
                    DungeonKit::RegistryHit(owner, GuidSet{ catcher->GetGUID() }, hit);
                    uint32 staticCleared = 0;
                    if (hamhockHeroic)
                    {
                        owner->AddAura(SPELL_WINDED, catcher);
                        staticCleared = catcher->GetAuraCount(SPELL_STATIC);
                        catcher->RemoveAurasDueToSpell(SPELL_STATIC);
                    }
                    victim->CastSpell(victim, SPELL_TOSS_CATCH_LOOK, true);
                    if (victim->GetEntry() == StockadeRework::NPC_CAPTURED_GUARD && victim->IsAIEnabled)
                        victim->AI()->Talk(SAY_GUARD_CAUGHT);
                    Log("toss-caught", Acore::StringFormat("victim={} catcher={} pct={:.0f} winded={} "
                        "static-cleared={} judged={}", victim->GetGUID().GetCounter(), catcher->GetName(),
                        _spec.catchPct, hamhockHeroic ? 1 : 0, staticCleared, resolved ? "registry" : "distance"));
                    if (_spec.walkBackToPile)
                    {
                        _walkers.push_back({ victim->GetGUID(), _from, 0 });
                        victim->SetWalk(!_spec.runBackToPile);
                        victim->GetMotionMaster()->MovePoint(kPointWalkBack, _from.GetPositionX(),
                            _from.GetPositionY(), _from.GetPositionZ());
                    }
                    Finish(Outcome::Saved);
                    return;
                }

                ++_dropped;
                victim->CastSpell(victim, SPELL_STONE_SLAM_LOOK, true);
                victim->CastSpell(victim, SPELL_TOSS_BLOOD_LOOK, true);
                Unit::DealDamage(nullptr, victim, victim->GetHealth(), nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NORMAL,
                    nullptr, false, false, nullptr, true);
                GuidSet everyone;
                for (Player* player : FightPlayers(owner))
                    everyone.insert(player->GetGUID());
                if (!everyone.empty())
                {
                    DungeonKit::RegistryHitSpec hit;
                    hit.pct = _spec.missAllPct;
                    hit.tankPct = _spec.missAllPct;
                    hit.school = SPELL_SCHOOL_NORMAL;
                    hit.spellId = SPELL_TOSS_DROP_HIT;
                    hit.weakened = false;
                    hit.tag = TAG_DROP;
                    DungeonKit::RegistryHit(owner, everyone, hit);
                }
                Log("toss-dropped", Acore::StringFormat("victim={} pct={:.0f} players={} judged={}",
                    _victim.GetCounter(), _spec.missAllPct, everyone.size(), resolved ? "registry" : "distance"));
                Finish(Outcome::VictimDied);
            }

            // A hostage of the instance goes back into its row (kneel, Shackled, the anchor's chain); anyone else is
            // the caller's.
            void Rebind(Creature* guard) const
            {
                InstanceScript* instance = StockadeRework::StockadeInstance(guard);
                if (!instance || guard->GetEntry() != StockadeRework::NPC_CAPTURED_GUARD)
                    return;
                uint32 const bit = StockadeRework::HostageBitOf(instance, guard);
                if (bit >= StockadeRework::kHostageCount)
                    return;
                ObjectGuid const anchorGuid = instance->GetGuidData(StockadeRework::kGuidAnchorBase
                    + StockadeRework::TrioOfBit(bit));
                StockadeRework::BindHostage(guard, Get(anchorGuid));
            }

            void UpdateWalkers(uint32 diff)
            {
                for (auto it = _walkers.begin(); it != _walkers.end();)
                {
                    Creature* guard = Get(it->guard);
                    if (!guard || !guard->IsAlive())
                    {
                        it = _walkers.erase(it);
                        continue;
                    }
                    it->ageMs += diff;
                    float const d = guard->GetExactDist2d(it->home.GetPositionX(), it->home.GetPositionY());
                    bool const timedOut = it->ageMs >= Tune::kWalkBackTimeoutMs;
                    if (d > Tune::kWalkBackArriveYd && !timedOut)
                    {
                        ++it;
                        continue;
                    }
                    if (timedOut && d > Tune::kWalkBackArriveYd)
                        guard->NearTeleportTo(it->home.GetPositionX(), it->home.GetPositionY(),
                            it->home.GetPositionZ(), it->home.GetOrientation());
                    else
                        guard->SetFacingTo(it->home.GetOrientation());
                    guard->SetWalk(false);
                    Rebind(guard);
                    Log("toss-back", Acore::StringFormat("victim={} how={}", guard->GetGUID().GetCounter(),
                        timedOut && d > Tune::kWalkBackArriveYd ? "teleport" : "walked"));
                    it = _walkers.erase(it);
                }
            }

            void Finish(Outcome outcome)
            {
                ObjectGuid const victim = _victim;
                _state = State::Idle;
                _elapsed = 0;
                _victim.Clear();
                _resolved.reset();
                Release(_key, _id);
                OutcomeFn const onEnd = _spec.onEnd;
                if (onEnd)
                    onEnd(victim, outcome);
            }

            Map* _map = nullptr;
            ObjectGuid _owner;
            OwnerKey _key;
            GuardTossSpec _spec;
            uint32 _id = 0;
            DungeonKit::Arena _arena;
            State _state = State::Idle;
            ObjectGuid _victim;
            Position _from;
            Position _landing;
            uint32 _elapsed = 0;
            MechanicHandle _soak;
            std::shared_ptr<Resolved> _resolved;
            std::vector<Vec2> _candidates;
            std::vector<float> _heights;
            bool _candidatesBuilt = false;
            float _floorZ = 0.f;
            std::vector<Walker> _walkers;
            bool _lastPickFallback = false;
            float _lastPickNearest = 0.f;
            uint32 _throws = 0;
            uint32 _caught = 0;
            uint32 _dropped = 0;
            uint32 _fallbacks = 0;
        };
    }

    std::vector<DungeonKit::Vec2> LiveTossLandings(Creature const* owner)
    {
        return owner ? OthersOf(KeyOf(owner), 0) : std::vector<DungeonKit::Vec2>{};
    }

    std::unique_ptr<GuardToss> MakeGuardToss(Creature* owner, GuardTossSpec const& spec)
    {
        return std::make_unique<StockadeGuardToss>(owner, spec);
    }
}
