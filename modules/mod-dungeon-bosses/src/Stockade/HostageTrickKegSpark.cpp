/*
 * mod-dungeon-bosses, Stormwind Stockade: the KegSpark hostage trick (HostageTricks.h), Kam's (WP-D4; KD1 a spark
 * crawling to a keg beside a guard, KD2 the blast). Kam Deepfury runs it on his three trails; the hard mode's Sapper
 * (D6H, HM5) runs it on the rescued guards with its own spec. Numbers come from the spec the caller passes; the pure
 * rules (the trail a spark walks, the Singed convention, the warning floor, the tags) are Kam's (KamLogic.h).
 *
 *   Light(victim, kegAt, sparkFrom)
 *       kegEntry set: the keg is placed at kegAt and casts the chain (StockadeRework::SPELL_CHAINED) on the victim
 *       (Kam passes 0: his kegs stand). The spark (sparkEntry) is the kit's CrawlPickups on a fixed trail (KT-S F21):
 *       Kam's polyline when kegAt is one of his kegs (it joins at the segment nearest sparkFrom, so a bomb-lit spark
 *       walks the rest), else the straight line; the speed walks the whole trail in sparkMs (reach 0: it arrives at
 *       the trail's end). A run under the warning floor lies still first (rule 24). Beside it, the blast's registry
 *       circle (blastRadiusYd, blastPct, Weakened when blastWeakened) whose warning is the spark's run.
 *   The stamp: the first eligible player to touch the spark (2 yd) takes stampPct of the reference row (Fire, no
 *       Weakened: a done job), or singedStampPct when Singed is on (SingedApplies) and the stamper is Singed; Singed
 *       is then applied (Kam's SPELL_SINGED, 30 s). The blast is canceled. Outcome::Saved.
 *   The arrival (or the spark's life running out): the blast resolves, everyone in combat with the owner takes
 *       blastAllPct (the group failure, tag 462 for a spark lit at its trail's start, 465 for one lit mid-trail), the
 *       blast look plays at the keg, the victim dies by DealDamage(..., skipCombat = true) (rule 30). Outcome::
 *       VictimDied. The caller does the rest (Kam: the burning floor, the bomb per volley, ReportHostageLost).
 *   Stop: every running spark goes out (Outcome::Stopped). Clear: the same with Outcome::Cleared, and the kegs it
 *       placed go.
 *
 * Every kit callback only queues an event (rule 41): the stamp and the blow run after the kit's Update returns, in the
 * owner's tick. The owner is kept as a guid; Clear() is safe twice and with the owner gone. No stock code mirrored.
 */

#include "HostageTricks.h"
#include "BossMechanics.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "DungeonKitChase.h"
#include "DungeonKitFields.h"
#include "KamLogic.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "StockadeKit.h"
#include "StockadeRework.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace HostageTricks
{
    namespace
    {
        using BossMechanics::MechanicHandle;
        using BossMechanics::MechanicRef;
        using DungeonKit::Vec2;
        using namespace StockadeKam;

        uint32 constexpr kKegDespawnMs = 5000;      // a blown keg the trick placed leaves this long after the blast
        uint32 constexpr kLookStalkerMs = 3000;

        Vec2 XY(Position const& p)
        {
            return { p.GetPositionX(), p.GetPositionY() };
        }

        class KegSparkTrick final : public KegSpark
        {
        public:
            KegSparkTrick(Creature* owner, KegSparkSpec const& spec)
                : _map(owner ? owner->GetMap() : nullptr), _owner(owner ? owner->GetGUID() : ObjectGuid::Empty),
                _spec(spec)
            {
            }

            bool Light(Unit* victim, Position const& kegAt, Position const& sparkFrom) override
            {
                Creature* owner = Owner();
                if (!owner || !owner->IsInWorld() || !victim || !victim->IsAlive() || !_spec.sparkEntry)
                    return false;
                for (Spark const& s : _running)
                    if (kegAt.GetExactDist2d(&s.kegAt) <= 0.5f)
                    {
                        Log("refused", Acore::StringFormat("keg=({:.1f},{:.1f}) a spark already runs to it",
                            kegAt.GetPositionX(), kegAt.GetPositionY()));
                        return false;
                    }

                std::vector<Vec2> const pts = TrailPolyline(XY(kegAt), XY(sparkFrom));
                float const whole = DungeonKit::TrailLength(pts);
                float const remaining = RemainingYd(pts, XY(sparkFrom));
                uint32 const runMs = SparkRunMs(whole, remaining, _spec.sparkMs);
                uint32 const waitMs = SparkWaitMs(runMs);
                uint32 const warnMs = BlastWarnMs(runMs);
                bool const midTrail = LitMidTrail(pts, XY(sparkFrom));
                float const z = kegAt.GetPositionZ();

                Spark s;
                s.serial = ++_serial;
                s.victim = victim->GetGUID();
                s.kegAt = kegAt;
                s.midTrail = midTrail;
                s.litAtMs = _clockMs;
                if (_spec.kegEntry)
                    s.keg = PlaceKeg(owner, kegAt, victim);

                {
                    MechanicRef ref = Mechanic::Circle(owner, BossMechanics::Anchor(kegAt), _spec.blastRadiusYd,
                        Milliseconds(warnMs));
                    ref.Damage(_spec.blastPct).TankDamage(_spec.blastPct).School(SPELL_SCHOOL_FIRE)
                        .Spell(SPELL_KEG_BLAST).Tag(TAG_KEG_BLAST);
                    if (_spec.blastWeakened)
                        ref.Weakened();
                    if (_spec.within)
                        ref.Within(*_spec.within);
                    s.blast = ref.Handle();
                }

                DungeonKit::CrawlPickupSpec pick;
                pick.entry = _spec.sparkEntry;
                pick.radius = Tune::kSparkTouchYd;
                pick.zBand = Tune::kSparkZBandYd;
                pick.dwell = Milliseconds(0);
                pick.crawl = true;
                pick.wait = Milliseconds(waitMs);
                pick.crawlSpeed = DungeonKit::TrailSpeedFor(whole, _spec.sparkMs);
                pick.reach = 0.f;   // KT-S: measured along the trail, so the spark arrives at the trail's end
                pick.life = Milliseconds(warnMs);
                BossMechanics::Ordering order;
                if (SingedApplies(_spec.stampPct, _spec.singedStampPct))
                {
                    // Heroic: the least Singed stamp first (G1 row 5's order); all five rotate (SP: "three stamps a
                    // round against two players who are not Singed").
                    order.auraSpell = SPELL_SINGED;
                    order.ascending = true;
                }
                else
                    order.roleLast = BossMechanics::Role::Tank | BossMechanics::Role::Healer;   // SP Roles
                pick.order = order;
                pick.count = 1;
                pick.oneClaimPerBot = true;
                pick.retakeGap = Milliseconds(Tune::kRetakeMs);
                pick.tag = TAG_SPARK_SOAK;
                if (_spec.within)
                {
                    BossMechanics::SpotBounds const bounds = *_spec.within;
                    pick.configure = [bounds](MechanicRef& ref) { ref.Within(bounds); };
                }
                for (Vec2 const& p : pts)
                    pick.trail.emplace_back(p.x, p.y, z, 0.f);
                uint32 const serial = s.serial;
                pick.onPick = [this, serial](Player* taker, Position const& at)
                {
                    _events.push_back(Event{ EventKind::Picked, serial, taker ? taker->GetGUID() : ObjectGuid::Empty,
                        at });
                };
                pick.onReach = [this, serial](ObjectGuid /*goal*/, Position const& at)
                {
                    _events.push_back(Event{ EventKind::Reached, serial, ObjectGuid::Empty, at });
                };
                pick.onExpire = [this, serial](Position const& at)
                {
                    _events.push_back(Event{ EventKind::Expired, serial, ObjectGuid::Empty, at });
                };

                Position const start(sparkFrom.GetPositionX(), sparkFrom.GetPositionY(), z,
                    DungeonKit::BearingTo(XY(sparkFrom), XY(kegAt)));
                s.pickup = _sparks.Add(owner, start, std::move(pick));
                if (!s.pickup)
                {
                    Mechanic::Cancel(owner, s.blast);
                    DespawnKeg(s.keg, 0);
                    Log("refused", "the spark did not summon");
                    return false;
                }
                if (Creature* spark = _map->GetCreature(_sparks.UnitOf(s.pickup)))
                    spark->CastSpell(spark, SPELL_SPARK, true);
                if (_spec.lightText && owner->IsAIEnabled)
                    owner->AI()->Talk(*_spec.lightText);
                _running.push_back(s);
                ++_lit;
                Log("spark", Acore::StringFormat("victim={} keg=({:.1f},{:.1f}) from=({:.1f},{:.1f}) mid={} run_ms={} "
                    "wait_ms={} warn_ms={} spark_ms={} running={}", victim->GetGUID().GetCounter(),
                    kegAt.GetPositionX(), kegAt.GetPositionY(), sparkFrom.GetPositionX(), sparkFrom.GetPositionY(),
                    midTrail ? 1 : 0, runMs, waitMs, warnMs, _spec.sparkMs, _running.size()));
                return true;
            }

            uint32 SparksRunning() const override
            {
                return uint32(_running.size());
            }

            void Stop(char const* why) override
            {
                EndAll(Outcome::Stopped, why);
            }

            void Update(uint32 diff) override
            {
                _clockMs += diff;
                Creature* owner = Owner();
                if (!owner || !owner->IsInWorld())
                    return;
                _sparks.Update(owner, diff);
                std::vector<Event> events;
                events.swap(_events);
                for (Event const& e : events)
                    Process(owner, e);
            }

            void Clear() override
            {
                EndAll(Outcome::Cleared, "clear");
                _events.clear();
                Creature* owner = Owner();
                if (owner && owner->IsInWorld())
                    _sparks.Clear(owner);
                else
                {
                    // The owner is gone: the kit cannot cancel its Soaks (the encounter ended with him), but the
                    // spark units still stand. Despawn them by guid.
                    for (uint32 id : _sparks.Ids())
                        if (Creature* spark = _map ? _map->GetCreature(_sparks.UnitOf(id)) : nullptr)
                            spark->DespawnOrUnsummon();
                    _sparks.Clear(nullptr);
                }
            }

            std::string Describe() const override
            {
                return Acore::StringFormat("keg spark: running={} lit={} stamped={} blown={} stopped={} spark_ms={}",
                    _running.size(), _lit, _stamped, _blown, _stopped, _spec.sparkMs);
            }

        private:
            enum class EventKind : uint8
            {
                Picked,
                Reached,
                Expired,
            };

            struct Event
            {
                EventKind kind = EventKind::Reached;
                uint32 serial = 0;
                ObjectGuid taker;
                Position at;
            };

            struct Spark
            {
                uint32 serial = 0;
                uint32 pickup = 0;
                ObjectGuid victim;
                ObjectGuid keg;         // placed by this trick (kegEntry), else empty
                Position kegAt;
                MechanicHandle blast;
                bool midTrail = false;
                uint32 litAtMs = 0;
            };

            Creature* Owner() const
            {
                return _map && _owner ? _map->GetCreature(_owner) : nullptr;
            }

            // The victim by guid on the owner's map (a hostage or a rescued guard; a player is looked up too).
            Unit* VictimUnit(ObjectGuid guid) const
            {
                if (!guid || !_map)
                    return nullptr;
                if (guid.IsPlayer())
                {
                    Player* player = ObjectAccessor::FindPlayer(guid);
                    return player && player->GetMap() == _map ? player : nullptr;
                }
                return _map->GetCreature(guid);
            }

            void Log(char const* mechanic, std::string const& detail) const
            {
                DungeonKit::LogMechanic(StockadeRework::kLogDungeon, _spec.bossKey, mechanic, detail);
            }

            // kegEntry: a passive keg at the spot (the floor height read there), chained to the victim.
            ObjectGuid PlaceKeg(Creature* owner, Position const& at, Unit* victim)
            {
                float z = owner->GetMapHeight(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ() + 2.f);
                if (z <= INVALID_HEIGHT || std::fabs(z - at.GetPositionZ()) > 4.f)
                    z = at.GetPositionZ();
                TempSummon* keg = owner->SummonCreature(_spec.kegEntry, Position(at.GetPositionX(), at.GetPositionY(),
                    z, at.GetOrientation()), TEMPSUMMON_MANUAL_DESPAWN);
                if (!keg)
                    return ObjectGuid::Empty;
                keg->SetReactState(REACT_PASSIVE);
                keg->AddAura(StockadeRework::SPELL_CHAINED, victim);
                return keg->GetGUID();
            }

            void DespawnKeg(ObjectGuid guid, uint32 afterMs)
            {
                if (!guid || !_map)
                    return;
                if (Creature* keg = _map->GetCreature(guid))
                    keg->DespawnOrUnsummon(Milliseconds(afterMs));
            }

            std::vector<Player*> Everyone(Creature* owner) const
            {
                std::vector<Player*> out;
                for (auto const& ref : owner->GetMap()->GetPlayers())
                {
                    Player* player = ref.GetSource();
                    if (player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster()
                        && owner->IsInCombatWith(player))
                        out.push_back(player);
                }
                return out;
            }

            void Process(Creature* owner, Event const& e)
            {
                auto it = std::find_if(_running.begin(), _running.end(),
                    [&e](Spark const& s) { return s.serial == e.serial; });
                if (it == _running.end())
                    return;
                Spark const s = *it;
                _running.erase(it);
                if (e.kind == EventKind::Picked)
                    Stamp(owner, s, e);
                else
                    Blow(owner, s, e.at, e.kind == EventKind::Reached ? "arrived" : "expired");
            }

            void Stamp(Creature* owner, Spark const& s, Event const& e)
            {
                if (s.blast)
                    Mechanic::Cancel(owner, s.blast);
                Player* taker = e.taker ? ObjectAccessor::GetPlayer(*owner, e.taker) : nullptr;
                bool const singedOn = SingedApplies(_spec.stampPct, _spec.singedStampPct);
                bool const wasSinged = taker && taker->HasAura(SPELL_SINGED);
                float const pct = StampPct(_spec.stampPct, _spec.singedStampPct, wasSinged);
                if (taker)
                {
                    DungeonKit::RegistryHitSpec hit;
                    hit.pct = pct;
                    hit.tankPct = pct;
                    hit.school = SPELL_SCHOOL_FIRE;
                    hit.spellId = SPELL_SPARK_STAMP;
                    hit.weakened = false;   // a done job (SP KD1 Penalty: none)
                    hit.tag = TAG_STAMP;
                    DungeonKit::RegistryHit(owner, GuidSet{ taker->GetGUID() }, hit);
                    if (singedOn)
                        owner->AddAura(SPELL_SINGED, taker);    // a fresh 30 s (the spell row's duration)
                }
                ++_stamped;
                Log("stamp", Acore::StringFormat("by={} singed={} pct={:.1f} at=({:.1f},{:.1f}) ran_ms={} mid={}",
                    taker ? taker->GetName() : "-", wasSinged ? 1 : 0, pct, e.at.GetPositionX(), e.at.GetPositionY(),
                    _clockMs - s.litAtMs, s.midTrail ? 1 : 0));
                End(s, Outcome::Saved);
            }

            void Blow(Creature* owner, Spark const& s, Position const& at, char const* why)
            {
                MechanicHandle blast = s.blast;
                if (!blast)
                {
                    MechanicRef ref = Mechanic::Circle(owner, BossMechanics::Anchor(s.kegAt), _spec.blastRadiusYd,
                        Milliseconds(StockadeRework::kWarningFloorMs));
                    ref.Damage(_spec.blastPct).TankDamage(_spec.blastPct).School(SPELL_SCHOOL_FIRE)
                        .Spell(SPELL_KEG_BLAST).Tag(TAG_KEG_BLAST);
                    if (_spec.blastWeakened)
                        ref.Weakened();
                    blast = ref.Handle();
                }
                Mechanic::Detonate(owner, blast);   // resolves on the registry's next tick

                std::vector<Player*> const players = Everyone(owner);
                if (_spec.blastAllPct > 0.f && !players.empty())
                {
                    GuidSet all;
                    for (Player* p : players)
                        all.insert(p->GetGUID());
                    DungeonKit::RegistryHitSpec hit;
                    hit.pct = _spec.blastAllPct;
                    hit.tankPct = _spec.blastAllPct;
                    hit.school = SPELL_SCHOOL_FIRE;
                    hit.spellId = SPELL_KEG_SHAKE;
                    hit.weakened = false;   // the group failure (unavoidable)
                    hit.tag = s.midTrail ? TAG_LIT_SPARK : TAG_SPARK;
                    DungeonKit::RegistryHit(owner, all, hit);
                }

                Creature* keg = s.keg ? _map->GetCreature(s.keg) : nullptr;
                if (keg)
                {
                    keg->CastSpell(keg, SPELL_KEG_BLAST_LOOK, true);
                    keg->SetDisplayId(Tune::kBrokenKegDisplay, Tune::kBrokenKegScale);     // rule 4: one call
                    keg->DespawnOrUnsummon(Milliseconds(kKegDespawnMs));
                }
                else if (TempSummon* look = owner->SummonCreature(StockadeRework::NPC_FIRE_STALKER, s.kegAt,
                    TEMPSUMMON_TIMED_DESPAWN, kLookStalkerMs))
                    look->CastSpell(look, SPELL_KEG_BLAST_LOOK, true);

                bool killed = false;
                if (Unit* victim = VictimUnit(s.victim))
                    if (victim->IsAlive() && victim->IsCreature())
                    {
                        // Rule 30: a hostage's death is never a player death and never fails the encounter.
                        Unit::DealDamage(owner, victim, victim->GetHealth(), nullptr, DIRECT_DAMAGE,
                            SPELL_SCHOOL_MASK_FIRE, nullptr, false, false, nullptr, true);
                        killed = true;
                    }
                ++_blown;
                Log("blow", Acore::StringFormat("why={} keg=({:.1f},{:.1f}) at=({:.1f},{:.1f}) ran_ms={} mid={} "
                    "blast={:.1f} all={:.1f} players={} victim_killed={}", why, s.kegAt.GetPositionX(),
                    s.kegAt.GetPositionY(), at.GetPositionX(), at.GetPositionY(), _clockMs - s.litAtMs,
                    s.midTrail ? 1 : 0, _spec.blastPct, _spec.blastAllPct, players.size(), killed ? 1 : 0));
                End(s, Outcome::VictimDied, false);
            }

            // The spark is off the running list already. A keg this trick placed goes with a saved or stopped spark
            // (the chain off its victim); a blown one stays broken a moment (Blow).
            void End(Spark const& s, Outcome outcome, bool dropKeg = true)
            {
                if (dropKeg && s.keg)
                {
                    if (Unit* victim = VictimUnit(s.victim))
                        victim->RemoveAurasDueToSpell(StockadeRework::SPELL_CHAINED, s.keg);
                    DespawnKeg(s.keg, 0);
                }
                if (outcome == Outcome::Stopped)
                    ++_stopped;
                if (_spec.onEnd)
                    _spec.onEnd(s.victim, outcome);
            }

            void EndAll(Outcome outcome, char const* why)
            {
                if (_running.empty())
                    return;
                Creature* owner = Owner();
                std::vector<Spark> running;
                running.swap(_running);
                for (Spark const& s : running)
                {
                    if (owner && owner->IsInWorld())
                    {
                        _sparks.Cancel(owner, s.pickup);
                        if (s.blast)
                            Mechanic::Cancel(owner, s.blast);
                    }
                    else if (Creature* spark = _map ? _map->GetCreature(_sparks.UnitOf(s.pickup)) : nullptr)
                        spark->DespawnOrUnsummon();
                    Log(outcome == Outcome::Stopped ? "stopped" : "cleared", Acore::StringFormat("why={} "
                        "keg=({:.1f},{:.1f})", why, s.kegAt.GetPositionX(), s.kegAt.GetPositionY()));
                    End(s, outcome);
                }
            }

            Map* _map = nullptr;
            ObjectGuid _owner;
            KegSparkSpec _spec;
            DungeonKit::CrawlPickups _sparks;
            std::vector<Spark> _running;
            std::vector<Event> _events;
            uint32 _serial = 0;
            uint32 _clockMs = 0;
            uint32 _lit = 0;
            uint32 _stamped = 0;
            uint32 _blown = 0;
            uint32 _stopped = 0;
        };
    }

    std::unique_ptr<KegSpark> MakeKegSpark(Creature* owner, KegSparkSpec const& spec)
    {
        return std::make_unique<KegSparkTrick>(owner, spec);
    }
}
