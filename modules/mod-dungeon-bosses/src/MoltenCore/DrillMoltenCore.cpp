/*
 * mod-dungeon-bosses, Molten Core: the drivers of the build's drills (WP G0; HANDOFF section 4.4 rows 2, 11 and 12).
 * Drill only: no creature row of the world database names these scripts, and they are registered in the sim
 * (DpsSim.Enabled) alone, so a live server never has them.
 *
 * mod-boss-mechanics' program drills `molten-core-kite-a`, `-kite-b`, `molten-core-pack`, `molten-core-brands` and
 * `-brands-uncured` (MechanicDescriptorDrills.h) each summon one driver from the boss stand-in. Its creature_template
 * row, and the ScriptName that lets the kit's Firesworn run off map 409, are in the scratch world schema that the
 * build's G0-RUN-PLAN makes. Tags, numbers and rules: mod-boss-mechanics MoltenCoreDrill.h (tests/drill_test.cpp).
 *
 *   kite    the shared FireswornMarch against a boss his tank walks round a pack: MechanicRef::Flee (plan A), or a Park
 *           moved every 2 s (plan B, with Marked (drill) on the driver). Decides HANDOFF section 7 #28.
 *   pack    McTrashPackAI and five McTrashAI: every shape is the stalker's; two of the five are killed.
 *   brands  a BrandDirector of its own, each brand fired once. With Marked (drill) on the driver nobody can answer
 *           them: the Firesworn cannot be hit and the standard cannot be pulled, so every hold must end by itself.
 *
 * Every shape belongs to the stand-in's encounter (the pack's: to its stalker's) and goes with it.
 * Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "BossMechanics.h"
#include "Brands.h"
#include "Config.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GameTime.h"
#include "Map.h"
#include "MechanicBotGuard.h"
#include "MechanicBotView.h"
#include "MoltenCoreDrill.h"
#include "MoltenCoreKit.h"
#include "MoveSpline.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "Trash.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <list>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#if BOSS_MECHANICS_WITH_BOTS
#include "MechanicBotBrain.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#endif

namespace
{
    namespace Mc = BossMechanics::Drill::MoltenCore;
    namespace Kit = MoltenCoreKit;
    using BossMechanics::FailureEvent;
    using BossMechanics::Registry;

    constexpr uint32 NPC_MARKER = 300400;       // mod-boss-mechanics: an invisible stalker, on every world
    constexpr uint32 NPC_DRILL_BODY = 300405;   // mod-boss-mechanics: the Drill Add
    constexpr uint32 kTickMs = 250;
    constexpr float kBossYdS = 7.f;             // as the `chase` drill step moves the rooted stand-in

    // The kit's numbers behind BrandLimitMs.
    static_assert(Mc::BrandLimitMs(Kit::TAG_BRAND_KRESS_MARK) == Kit::BrandTune::kKressMarkMs);
    static_assert(Mc::BrandLimitMs(Kit::TAG_BRAND_KRESS_POOL)
        == Kit::BrandTune::kKressMarkMs + Kit::BrandTune::kKressLifeMs);
    static_assert(Mc::BrandLimitMs(Kit::TAG_BRAND_ZETH) == Kit::BrandTune::kZethFuseMs);
    static_assert(Mc::BrandLimitMs(Kit::TAG_BRAND_MAZJ) == Kit::BrandTune::kMazjWarnMs);
    static_assert(Mc::BrandLimitMs(Kit::TAG_BRAND_KORO_BURN) == 2000 + Kit::BrandTune::kKoroLifeMs);
    static_assert(Mc::BrandLimitMs(Kit::TAG_BRAND_THERI_CHAIN) == Kit::BrandTune::kTheriLifeMs);
    static_assert(Mc::kBrandFirstMs == Kit::kBrandFirstMs && Mc::kBrandPeriodMs == Kit::kBrandPeriodMs);
    static_assert(Mc::kBrands == Kit::kBrandCount && Mc::TAG_PACK_WARNED == Kit::kKitTagLast + 1);
    static_assert(Mc::BrandOfTag(Kit::TAG_BRAND_KRESS_POOL) == Kit::BRAND_KRESS
        && Mc::BrandOfTag(Kit::TAG_BRAND_BLAZ_BURST) == Kit::BRAND_BLAZ
        && Mc::BrandOfTag(Kit::TAG_BRAND_MAZJ) == Kit::BRAND_MAZJ
        && Mc::BrandOfTag(Kit::TAG_BRAND_ZETH) == Kit::BRAND_ZETH
        && Mc::BrandOfTag(Kit::TAG_BRAND_KORO_PULL) == Kit::BRAND_KORO
        && Mc::BrandOfTag(Kit::TAG_BRAND_THERI_PAIR) == Kit::BRAND_THERI);

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    // "mc drill <row> ..." in module.dungeonbosses: what G0-RUN-PLAN reads.
    void Say(char const* row, std::string const& detail)
    {
        DungeonKit::LogMechanic(MoltenCoreRework::kLogDungeon, "drill", row, detail);
    }

    // A failure of the whole raid: no player to blame.
    void PostGroupFailure(Creature* owner, uint32 tag)
    {
        FailureEvent e;
        e.encounter = owner->GetGUID();
        e.tag = tag;
        e.kind = BossMechanics::Kind::Zone;
        e.type = FailureEvent::Type::MissedSoak;
        e.at = GameTime::GetGameTimeMS();
        Registry::GetOrCreate(owner->GetMap()).PostFailure(e);
    }

    BossMechanics::Flee::Vec2 Flat(WorldObject const* o)
    {
        return { o->GetPositionX(), o->GetPositionY() };
    }

    Position Ground(WorldObject const* on, float x, float y)
    {
        float const z = on->GetMap()->GetHeight(on->GetPhaseMask(), x, y, on->GetPositionZ() + 5.f, true, 15.f);
        return Position(x, y, z > INVALID_HEIGHT ? z : on->GetPositionZ(), 0.f);
    }

    std::vector<Player*> Raid(Creature* owner)
    {
        std::vector<Player*> out;
        for (auto const& ref : owner->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource(); p && p->IsAlive() && p->IsWithinDist(owner, 80.f))
                out.push_back(p);
        return out;
    }

    // The base of the three: it finds the stand-in that summoned it, stands out of everyone's way and ticks.
    class DriverAI : public ScriptedAI
    {
    public:
        explicit DriverAI(Creature* c) : ScriptedAI(c)
        {
            me->SetReactState(REACT_PASSIVE);
            me->SetCombatMovement(false);
            me->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_IMMUNE_TO_PC);
        }

        void AttackStart(Unit* /*who*/) override { }
        void MoveInLineOfSight(Unit* /*who*/) override { }
        void EnterEvadeMode(EvadeReason /*why*/) override { }

        void UpdateAI(uint32 diff) final
        {
            TempSummon* const summon = me->ToTempSummon();
            Creature* const boss = summon ? summon->GetSummonerCreatureBase() : nullptr;
            if (!boss || !boss->IsAlive() || _over)
                return;
            if (!_begun)
            {
                _begun = true;
                // The program puts the aura on after the summon: read here, never in the constructor.
                _otherMode = me->HasAura(Mc::kDriverModeAura);
                Begin(boss);
            }
            _ms += diff;
            Tick(boss, diff);
        }

    protected:
        virtual void Begin(Creature* boss) = 0;
        virtual void Tick(Creature* boss, uint32 diff) = 0;

        uint32 Clock() const { return _ms; }
        bool OtherMode() const { return _otherMode; }
        void Over() { _over = true; }

    private:
        uint32 _ms = 0;
        bool _begun = false;
        bool _otherMode = false;
        bool _over = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Row 2: the kite
    // ----------------------------------------------------------------------------------------------------------------

    // The marching one: its march moves it, the raid's 20 s of damage is a number of the drill.
    struct DrillMarcher : public ScriptedAI
    {
        explicit DrillMarcher(Creature* c) : ScriptedAI(c)
        {
            me->SetReactState(REACT_PASSIVE);
            me->SetCombatMovement(false);
            me->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        }

        void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/,
            SpellSchoolMask /*school*/) override
        {
            if (Kit::FireswornMarch* march = Kit::FireswornMarch::Of(me))
                march->Intercept(me, damage);
        }

        void AttackStart(Unit* /*who*/) override { }
        void MoveInLineOfSight(Unit* /*who*/) override { }
        void EnterEvadeMode(EvadeReason /*why*/) override { }
        void UpdateAI(uint32 /*diff*/) override { }
    };

    struct npc_mcore_drill_kite : public DriverAI
    {
        explicit npc_mcore_drill_kite(Creature* c) : DriverAI(c) { }

        void Begin(Creature* boss) override
        {
            // The pack stands where the whole ring round it can be walked, asked of the bots' own navmesh. This driver
            // is its middle: Flee keeps toward it. He is put on his tank's side of it.
            Unit const* const tank = boss->GetVictim();
            BossMechanics::NavOracleStats stats;
            BossMechanics::NavOracle nav(tank ? tank : boss, &stats);
            float const z = boss->GetPositionZ();
            Mc::KiteGround const ground = Mc::FindKiteGround(Flat(boss), [&nav, z](BossMechanics::Flee::Vec2 p)
            {
                BossMechanics::Geo::Vec3 spot{ p.x, p.y, z };
                return nav.Walkable(spot) && std::hypot(spot.x - p.x, spot.y - p.y) <= Mc::kKiteSnapYd;
            });
            _pack = Ground(boss, ground.pack.x, ground.pack.y);
            me->NearTeleportTo(_pack.GetPositionX(), _pack.GetPositionY(), _pack.GetPositionZ(), 0.f);
            float const side = tank ? _pack.GetAngle(tank) : boss->GetOrientation();
            Position const at = Ground(boss, _pack.GetPositionX() + std::cos(side) * Mc::kKitePackYd,
                _pack.GetPositionY() + std::sin(side) * Mc::kKitePackYd);
            boss->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), at.GetAngle(&_pack));
            Say("kite", Acore::StringFormat("begin plan={} pack=({:.1f},{:.1f},{:.1f}) gaps={} of {}{}",
                OtherMode() ? "B" : "A", _pack.GetPositionX(), _pack.GetPositionY(), _pack.GetPositionZ(),
                ground.gaps, ground.cells, stats.probeNoMesh ? " NO NAVMESH: this run does not count"
                : ground.gaps ? " THE RING IS CUT: this run does not count" : ""));
        }

        void Tick(Creature* boss, uint32 diff) override
        {
            if (_march)
            {
                _march->Update(boss, diff);
                if (!_march->Active())
                    _march.reset();
            }
            _tickMs += diff;
            if (_tickMs < kTickMs)
                return;
            uint32 const step = _tickMs;
            _tickMs = 0;

            if (Clock() >= Mc::kKiteSettleMs)
                Follow(boss, step);
            if (_call < Mc::kKiteCalls && Clock() >= Mc::kKiteFirstMs + _call * Mc::kKitePeriodMs)
                Call(boss);
            if (_running)
                Watch(boss);
            if (_call == Mc::kKiteCalls && !_running && !_march)
            {
                Say("kite", Acore::StringFormat("end plan={} calls={} fence={} touched={} window={}",
                    OtherMode() ? "B" : "A", _call, _fences, _touches, _windows));
                Over();
            }
        }

    private:
        // He is rooted by the sim: moved after his victim as a boss would walk.
        void Follow(Creature* boss, uint32 ms)
        {
            Unit* const victim = boss->GetVictim();
            if (!victim || victim->GetMap() != boss->GetMap())
                return;
            float const far = boss->GetExactDist2d(victim) - (boss->GetMeleeRange(victim) - 1.f);
            if (far <= 0.f)
                return;
            float const yards = std::min(far, kBossYdS * float(ms) / 1000.f);
            float const a = boss->GetAngle(victim);
            Position const to = Ground(boss, boss->GetPositionX() + std::cos(a) * yards,
                boss->GetPositionY() + std::sin(a) * yards);
            boss->NearTeleportTo(to.GetPositionX(), to.GetPositionY(), to.GetPositionZ(), a);
        }

        void Call(Creature* boss)
        {
            uint32 const call = _call++;
            StopWalk(boss);
            if (_march)
                _march->Stop(boss, true);
            _march.reset();
            Creature* const unit = boss->SummonCreature(NPC_DRILL_BODY, _pack, TEMPSUMMON_TIMED_DESPAWN,
                Mc::kKitePeriodMs - 1000);
            if (!unit)
            {
                Say("kite", "no marcher: the drill did not run");
                Over();
                return;
            }
            unit->AIM_Initialize(new DrillMarcher(unit));
            Kit::MarchSpec spec;
            spec.speed = Mc::KiteSpeed(call);
            spec.touchYd = Mc::kKiteTouchYd;
            spec.radius = Mc::kKiteBurstYd;
            spec.touchPct = 1.f;                // a count, not a wound: the raid must live through six
            spec.killPct = 1.f;
            spec.burstTag = Mc::TAG_KITE_BURST;
            _march = std::make_unique<Kit::FireswornMarch>();
            if (!_march->Start(boss, unit, boss, std::move(spec)))
            {
                Say("kite", "the march did not start: the drill did not run");
                unit->DespawnOrUnsummon();
                _march.reset();
                Over();
                return;
            }
            _unit = unit->GetGUID();
            _judge = {};
            _speed = Mc::KiteSpeed(call);
            _calledAt = Clock();
            _farthest = 0.f;
            _nearest = 1000.f;
            _packNearest = 1000.f;
            _walkMs = 0;
            _tracedAt = 0;
            _walking = false;
            _running = true;
        }

        void Watch(Creature* boss)
        {
            Creature* const unit = ObjectAccessor::GetCreature(*boss, _unit);
            uint32 const at = Clock() - _calledAt;
            if (!unit || !_march)
            {
                EndCall(boss, "gone", 0.f);
                return;
            }
            float const gap = unit->GetExactDist2d(boss);
            float const packYd = boss->GetExactDist2d(&_pack);
            _farthest = std::max(_farthest, packYd);
            _packNearest = std::min(_packNearest, packYd);
            _nearest = std::min(_nearest, gap);
            if (_judge.Fence(packYd))
            {
                ++_fences;
                PostGroupFailure(boss, OtherMode() ? Mc::TAG_KITE_B_FENCE : Mc::TAG_KITE_A_FENCE);
            }
            if (_judge.Touched(gap, false))
            {
                ++_touches;
                PostGroupFailure(boss, OtherMode() ? Mc::TAG_KITE_B_TOUCHED : Mc::TAG_KITE_A_TOUCHED);
            }
            if (_march->Step() != Kit::MarchStep::Marching)
            {
                EndCall(boss, "touched", gap);
                return;
            }
            if (at >= Mc::kKiteKillMs)
            {
                if (_judge.Window(gap))
                {
                    ++_windows;
                    PostGroupFailure(boss, OtherMode() ? Mc::TAG_KITE_B_WINDOW : Mc::TAG_KITE_A_WINDOW);
                }
                uint32 damage = unit->GetHealth();
                _march->Intercept(unit, damage);
                EndCall(boss, "killed", gap);
                return;
            }
            Walk(boss, unit, gap);
            Trace(boss, unit, at, gap);
        }

        // Once a second of a call: where he, his tank and the marcher are (from the pack's middle), what the tank was
        // told, what his brain made of it, and whether the floor carries it.
        void Trace(Creature* boss, Creature* unit, uint32 at, float gap)
        {
            if (_tracedAt && at < _tracedAt + 1000)
                return;

            _tracedAt = std::max<uint32>(at, 1);
            Unit* const victim = boss->GetVictim();
            if (!victim)
            {
                Say("kite", Acore::StringFormat("trace call={} t={:.1f} gap={:.1f} no victim", _call, at / 1000.f,
                    gap));
                return;
            }
            auto off = [this](float x, float y)
            {
                return Acore::StringFormat("({:.1f},{:.1f})", x - _pack.GetPositionX(), y - _pack.GetPositionY());
            };
            bool const moving = victim->movespline->Initialized() && !victim->movespline->Finalized();
            std::string line = Acore::StringFormat("trace call={} t={:.1f} gap={:.1f} walk={} boss={} marcher={} "
                "tank={} {} lead={:.1f} told={} moving={}", _call, at / 1000.f, gap, _walking ? 1 : 0,
                off(boss->GetPositionX(), boss->GetPositionY()), off(unit->GetPositionX(), unit->GetPositionY()),
                victim->GetName(), off(victim->GetPositionX(), victim->GetPositionY()),
                boss->GetExactDist2d(victim), _hint && _told == victim->GetGUID() ? 1 : 0, moving ? 1 : 0);
            if (moving)
            {
                G3D::Vector3 const end = victim->movespline->FinalDestination();
                line += Acore::StringFormat(" to={}", off(end.x, end.y));
            }
            std::optional<BossMechanics::Geo::Vec3> order;
            if (_hint && OtherMode())
                order = BossMechanics::Geo::Vec3{ _parkSpot.GetPositionX(), _parkSpot.GetPositionY(),
                    _parkSpot.GetPositionZ() };
#if BOSS_MECHANICS_WITH_BOTS
            Player* const player = victim->ToPlayer();
            PlayerbotAI* const botAI = player ? GET_PLAYERBOT_AI(player) : nullptr;
            if (BossMechanics::MechanicBotState const* st = botAI ? BossMechanics::BotBrain::StateOf(botAI) : nullptr)
            {
                static constexpr char const* kOutcomes[] = { "safe", "move", "grace", "fallback", "nopath" };
                std::size_t const outcome = std::size_t(st->plan.outcome);
                line += Acore::StringFormat(" bot={} plan={} violated={} target={}", BossMechanics::ModeName(st->mode),
                    outcome < std::size(kOutcomes) ? kOutcomes[outcome] : "?", uint32(st->plan.violated),
                    off(st->plan.target.x, st->plan.target.y));
                // Plan A's order is the bot's own pick: the leg it was given.
                if (_hint && !OtherMode())
                    for (BossMechanics::Solver::Region const& region : st->input.regions)
                        if (region.id == _hint.id && !region.poses.empty())
                            order = BossMechanics::Geo::Vec3{ region.poses.front().x, region.poses.front().y,
                                region.poses.front().z };
            }
#endif
            if (order)
            {
                BossMechanics::Geo::Vec3 const from{ victim->GetPositionX(), victim->GetPositionY(),
                    victim->GetPositionZ() };
                BossMechanics::NavOracle nav(victim);
                BossMechanics::Geo::Vec3 spot = *order;
                std::vector<BossMechanics::Geo::Vec3> path;
                bool const floor = nav.Walkable(spot);
                float way = 0.f;
                if (floor && nav.Find(from, spot, path))
                    for (std::size_t i = 1; i < path.size(); ++i)
                        way += std::hypot(path[i].x - path[i - 1].x, path[i].y - path[i - 1].y);
                line += Acore::StringFormat(" order={} away={:.1f} floor={} way={:.1f}", off(order->x, order->y),
                    std::hypot(order->x - from.x, order->y - from.y), floor ? 1 : 0, way);
            }
            Say("kite", line);
        }

        void EndCall(Creature* boss, char const* how, float gap)
        {
            StopWalk(boss);
            _running = false;
            Say("kite", Acore::StringFormat("call={} speed={:.1f} {} at={:.2f} gap={:.1f} nearest={:.1f} "
                "pack={:.1f}-{:.1f} walked={:.1f}", _call, _speed, how, (Clock() - _calledAt) / 1000.f, gap, _nearest,
                _packNearest, _farthest, _walkMs / 1000.f));
        }

        void StopWalk(Creature* boss)
        {
            if (_hint)
                Mechanic::Cancel(boss, _hint);
            _hint = {};
            _walking = false;
        }

        // Both plans walk him by the same rule; they differ in what the tank is told.
        void Walk(Creature* boss, Creature* unit, float gap)
        {
            Unit* const victim = boss->GetVictim();
            bool const was = _walking;
            _walking = victim && Mc::KiteWalks(_walking, gap, _speed,
                Mc::KiteLeftS(_call - 1, Clock() - _calledAt));
            if (!_walking)
            {
                if (was)
                    StopWalk(boss);
                return;
            }
            _walkMs += kTickMs;
            BossMechanics::Eligibility tank;
            tank.carriers.insert(victim->GetGUID());
            tank.playersOnly = true;
            if (!OtherMode())
            {
                if (_hint)
                    return;

                _told = victim->GetGUID();
                BossMechanics::Flee::Spec flee = Mc::KiteFlee();
                flee.toward = { me->GetGUID().GetRawValue() };
                _hint = Mechanic::Circle(boss, BossMechanics::Anchor(unit), Mc::kKiteTouchYd + 3.f, 0ms)
                    .Persistent(Ms(Mc::kKitePeriodMs), 500ms).Eligible(tank).NoTelegraph().Flee(flee)
                    .Within(BossMechanics::SpotBounds().Circle(_pack, Mc::kKiteHoldYd)).Tag(Mc::TAG_KITE_FLEE)
                    .Handle();
                return;
            }
            if (was && Clock() - _parkedAt < Mc::kKiteParkMs)
                return;
            _parkedAt = Clock();
            std::optional<BossMechanics::Flee::Vec2> const next = Mc::ParkSpot(Flat(boss), Flat(victim),
                { _pack.GetPositionX(), _pack.GetPositionY() }, Flat(unit));
            if (_hint)
                Mechanic::Cancel(boss, _hint);
            _hint = {};
            if (!next)
                return;

            _told = victim->GetGUID();
            _parkSpot = Ground(boss, next->x, next->y);
            _hint = Mechanic::Circle(boss, _parkSpot, Mc::kKiteParkYd, Ms(Mc::kKiteParkLifeMs))
                .Park(boss).NoTelegraph().Eligible(tank).Tag(Mc::TAG_KITE_FLEE).Handle();
        }

        std::unique_ptr<Kit::FireswornMarch> _march;
        BossMechanics::MechanicHandle _hint;    // plan A's Flee circle, plan B's Park
        Mc::KiteJudge _judge;
        Position _pack;
        Position _parkSpot;                     // plan B's last order
        ObjectGuid _unit;
        ObjectGuid _told;                       // whom the last order was for
        uint32 _tickMs = 0;
        uint32 _call = 0;
        uint32 _calledAt = 0;
        uint32 _parkedAt = 0;
        uint32 _tracedAt = 0;
        uint32 _walkMs = 0;
        uint32 _fences = 0;
        uint32 _touches = 0;
        uint32 _windows = 0;
        float _speed = 0.f;
        float _farthest = 0.f;
        float _nearest = 0.f;
        float _packNearest = 0.f;
        bool _walking = false;
        bool _running = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Row 11: the pack
    // ----------------------------------------------------------------------------------------------------------------

    // One of the five, on the real trash base. It dies when the drill says so and never before.
    struct DrillPackMob : public Kit::McTrashAI
    {
        explicit DrillPackMob(Creature* c) : McTrashAI(c) { }

        void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/,
            SpellSchoolMask /*school*/) override
        {
            if (!doomed && damage >= me->GetHealth())
                damage = me->GetHealth() > 1 ? uint32(me->GetHealth()) - 1 : 0;
        }

        // Its lasting circle, on the pack's owner. A real kind with a shape that ends with it takes it down here.
        void OnKindDied(Unit* /*killer*/) override
        {
            if (Creature* const owner = ShapeOwner(); owner && lasting)
                Mechanic::Cancel(owner, lasting);
            lasting = {};
        }

        void UpdateKind(uint32 /*diff*/) override { }       // no swings: the tank is the stand-in's

        BossMechanics::MechanicHandle lasting;
        bool doomed = false;
    };

    struct npc_mcore_drill_pack : public DriverAI
    {
        explicit npc_mcore_drill_pack(Creature* c) : DriverAI(c) { }

        void Begin(Creature* boss) override
        {
            Unit* const tank = boss->GetVictim();
            // Timed: a run cut short leaves nobody behind.
            TempSummon* const stalker = boss->SummonCreature(NPC_MARKER, boss->GetPosition(), TEMPSUMMON_TIMED_DESPAWN,
                Mc::kPackSeconds * 1000);
            if (!tank || !stalker)
            {
                Say("pack", "no tank or no stalker: the drill did not run");
                if (stalker)
                    stalker->DespawnOrUnsummon();
                Over();
                return;
            }
            // The real frame on a stand-in body: npc_mcore_pack_owner itself is bound to map 409.
            stalker->AIM_Initialize(new Kit::McTrashPackAI(stalker));
            _stalker = stalker->GetGUID();
            Kit::McTrashPackAI* const pack = Pack(boss);

            for (uint32 i = 0; i < Mc::kPackMobs; ++i)
            {
                float const a = 2.f * float(M_PI) * float(i) / float(Mc::kPackMobs);
                Creature* const mob = boss->SummonCreature(NPC_DRILL_BODY, Ground(boss, boss->GetPositionX()
                    + std::cos(a) * 5.f, boss->GetPositionY() + std::sin(a) * 5.f), TEMPSUMMON_TIMED_DESPAWN,
                    Mc::kPackSeconds * 1000);
                if (!mob)
                    continue;
                mob->SetLevel(boss->GetLevel());
                mob->AIM_Initialize(new DrillPackMob(mob));
                _mobs[i] = mob->GetGUID();
                if (!i)
                {
                    pack->Begin(mob, tank);
                    // Off map 409 an encounter's scope is the drill's: the stand-in's own.
                    Registry& reg = Registry::GetOrCreate(boss->GetMap());
                    if (BossMechanics::Encounter const* enc = reg.FindEncounter(boss->GetGUID()))
                        reg.SetScopePlayers(stalker->GetGUID(), enc->testGms);
                }
                else
                    pack->AddMember(mob, 0, true);
                if (DrillPackMob* const ai = Mob(mob))
                    ai->lasting = Mechanic::Circle(ai->ShapeOwner(), Ground(boss, boss->GetPositionX()
                        + std::cos(a) * Mc::kPackRingYd, boss->GetPositionY() + std::sin(a) * Mc::kPackRingYd),
                        Mc::kPackLastingYd, 2000ms).Persistent(Ms(Mc::kPackSeconds * 1000), 1000ms).Damage(1.f)
                        .TankDamage(1.f).Tag(Mc::TAG_PACK_LASTING).Handle();
            }
            Say("pack", Acore::StringFormat("begin members={}", pack->Members().size()));
        }

        void Tick(Creature* boss, uint32 diff) override
        {
            _tickMs += diff;
            if (_tickMs < kTickMs)
                return;
            _tickMs = 0;
            Kit::McTrashPackAI* const pack = Pack(boss);
            if (Clock() >= Mc::kPackEndMs)
            {
                uint32 const living = pack ? uint32(pack->Living().size()) : 0;
                if (pack)
                    pack->Evade("drill-over");
                for (ObjectGuid const guid : _mobs)
                    if (Creature* const c = ObjectAccessor::GetCreature(*boss, guid))
                        c->DespawnOrUnsummon();
                Registry const* reg = Registry::Get(boss->GetMap());
                Say("pack", Acore::StringFormat("end living={} lost={} warned={} hits before={} after={} encounter={}",
                    living, _lost.size(), _warned, (*_hits)[0], (*_hits)[1],
                    reg && reg->FindEncounter(_stalker) ? "ending" : "gone"));
                Over();
                return;
            }

            Kill(boss);
            Check(boss, pack);
            if (pack && Clock() >= _nextWarnedMs)
            {
                _nextWarnedMs = Clock() + Mc::kPackWarnedEveryMs;
                Warn(boss, pack);
            }
        }

    private:
        static DrillPackMob* Mob(Creature* c)
        {
            return c && c->IsAIEnabled ? dynamic_cast<DrillPackMob*>(c->AI()) : nullptr;
        }

        Kit::McTrashPackAI* Pack(Creature* boss) const
        {
            Creature* const c = ObjectAccessor::GetCreature(*boss, _stalker);
            Kit::McTrashPackAI* const ai = c && c->IsAIEnabled ? dynamic_cast<Kit::McTrashPackAI*>(c->AI()) : nullptr;
            return ai && (ai->Open() || !Clock()) ? ai : nullptr;
        }

        // The second member, then the third.
        void Kill(Creature* boss)
        {
            if (_dead >= std::size(Mc::kPackDeathsMs) || Clock() < Mc::kPackDeathsMs[_dead])
                return;
            Creature* const c = ObjectAccessor::GetCreature(*boss, _mobs[1 + _dead]);
            ++_dead;
            if (DrillPackMob* const ai = Mob(c))
            {
                ai->doomed = true;
                Say("pack", Acore::StringFormat("kill member={} at={:.1f}", _dead + 1, Clock() / 1000.f));
                c->KillSelf();
            }
        }

        // A living member's circle, and the pack's encounter, must be there until the end.
        void Check(Creature* boss, Kit::McTrashPackAI const* pack)
        {
            Registry const* reg = Registry::Get(boss->GetMap());
            for (uint32 i = 0; i < Mc::kPackMobs; ++i)
            {
                if (_lost.count(i) || (i >= 1 && i <= _dead))
                    continue;
                DrillPackMob const* const ai = Mob(ObjectAccessor::GetCreature(*boss, _mobs[i]));
                if (ai && pack && reg && ai->lasting && reg->Find(ai->lasting.id) && ai->me->IsAlive())
                    continue;
                _lost.insert(i);
                PostGroupFailure(boss, Mc::TAG_PACK_SHAPE_LOST);
                Say("pack", Acore::StringFormat("lost member={} at={:.1f} pack={}", i + 1, Clock() / 1000.f,
                    pack ? 1 : 0));
            }
        }

        // Every living member throws one circle at a raid member: the shapes the bots must still read after a death.
        void Warn(Creature* boss, Kit::McTrashPackAI* pack)
        {
            std::vector<Player*> raid = Raid(boss);
            uint32 const tag = _dead ? Mc::TAG_PACK_WARNED_AFTER : Mc::TAG_PACK_WARNED;
            for (Creature* const c : pack->Living())
            {
                DrillPackMob* const ai = Mob(c);
                if (!ai || raid.empty())
                    continue;
                std::size_t const pick = urand(0, uint32(raid.size()) - 1);
                Position const at = raid[pick]->GetPosition();
                raid.erase(raid.begin() + std::ptrdiff_t(pick));
                ++_warned;
                Mechanic::Circle(ai->ShapeOwner(), at, Mc::kPackWarnedYd, Ms(Mc::kPackWarnMs)).Damage(1.f)
                    .TankDamage(1.f).Tag(tag).OnHit([hits = _hits, after = _dead > 0](Unit* hit)
                    {
                        if (hit->IsPlayer())
                            ++(*hits)[after ? 1 : 0];
                    });
            }
        }

        std::array<ObjectGuid, Mc::kPackMobs> _mobs{};
        std::set<uint32> _lost;
        ObjectGuid _stalker;
        uint32 _tickMs = 0;
        uint32 _nextWarnedMs = 4000;
        uint32 _dead = 0;
        uint32 _warned = 0;
        // Players hit by the warned circles before and after the first death (a circle may outlive this driver).
        std::shared_ptr<std::array<uint32, 2>> _hits = std::make_shared<std::array<uint32, 2>>();
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Row 12: the brands
    // ----------------------------------------------------------------------------------------------------------------

    // npc_mcore_brand_firesworn without its instance gate (NPC_BRAND_FIRESWORN's ScriptName in the scratch schema).
    struct npc_mcore_drill_firesworn : public ScriptedAI
    {
        explicit npc_mcore_drill_firesworn(Creature* c) : ScriptedAI(c)
        {
            me->SetReactState(REACT_PASSIVE);
            me->SetCombatMovement(false);
        }

        void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/,
            SpellSchoolMask /*school*/) override
        {
            if (Kit::FireswornMarch* march = Kit::FireswornMarch::Of(me))
                march->Intercept(me, damage);
        }

        void AttackStart(Unit* /*who*/) override { }
        void MoveInLineOfSight(Unit* /*who*/) override { }
        void EnterEvadeMode(EvadeReason /*why*/) override { }
        void UpdateAI(uint32 /*diff*/) override { }
    };

    struct npc_mcore_drill_brands : public DriverAI
    {
        explicit npc_mcore_drill_brands(Creature* c) : DriverAI(c) { }

        void Begin(Creature* boss) override
        {
            // No instance here, so no brand is held and the director's own schedule stays still: this driver fires.
            Kit::BrandFight fight;
            fight.held = uint32(Raid(boss).size());
            fight.enemies = [guid = boss->GetGUID(), this]()
            {
                Creature* const c = ObjectAccessor::GetCreature(*me, guid);
                return c ? std::vector<Creature*>{ c } : std::vector<Creature*>();
            };
            _held = fight.held;
            _director.FightBegan(boss, std::move(fight));
            Say("brands", Acore::StringFormat("begin mode={} count={}", OtherMode() ? "uncured" : "cured", _held));
        }

        void Tick(Creature* boss, uint32 diff) override
        {
            _director.Update(boss, diff);
            if (OtherMode())
                Unanswered(boss);
            _tickMs += diff;
            if (_tickMs < kTickMs)
                return;
            _tickMs = 0;
            if (_next < Mc::kBrands && Clock() >= Mc::kBrandFirstMs + _next * Mc::kBrandPeriodMs)
            {
                uint32 const brand = _next++;
                bool const fired = _director.Fire(boss, brand);
                _firedAt[brand] = Clock();
                if (!fired)
                    PostGroupFailure(boss, Mc::TAG_BRAND_NOT_FIRED);
                Say("brands", Acore::StringFormat("beat brand={} at={:.1f} fired={}",
                    MoltenCoreRework::BrandName(brand), Clock() / 1000.f, fired ? 1 : 0));
            }
            Outlived(boss);
            if (Clock() >= (Mc::kBrandSeconds - 5) * 1000)
            {
                Say("brands", Acore::StringFormat("end mode={} peak={} outlived={} {}",
                    OtherMode() ? "uncured" : "cured", _peak, _outlived.size(), _director.StateLine()));
                _director.FightEnded(boss);
                Over();
            }
        }

    private:
        // Nobody answers: the marcher takes no damage and the standard has no click.
        void Unanswered(Creature* boss)
        {
            std::list<Creature*> units;
            boss->GetCreatureListWithEntryInGrid(units, { uint32(Kit::NPC_BRAND_FIRESWORN),
                uint32(Kit::NPC_BRAND_STANDARD) }, 100.f);
            for (Creature* const c : units)
            {
                if (c->GetEntry() == Kit::NPC_BRAND_STANDARD)
                    c->RemoveNpcFlag(UNIT_NPC_FLAG_SPELLCLICK);
                else
                    c->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
            }
        }

        void Outlived(Creature* boss)
        {
            Registry const* reg = Registry::Get(boss->GetMap());
            if (!reg)
                return;
            uint32 live = 0;
            std::vector<uint32> late;
            reg->ForEachActive(GameTime::GetGameTimeMS(), [&](BossMechanics::ActiveMechanic const& m)
            {
                uint32 const brand = Mc::BrandOfTag(m.tag);
                if (m.owner != boss->GetGUID() || brand >= Mc::kBrands)
                    return;
                ++live;
                // A set kept for the next firing is no shape while it is empty.
                if (m.zoneSet && m.zoneSet->circles.empty())
                    return;
                // A Firesworn nobody kills has no end of its own while its runner keeps ahead (the end line counts it).
                if (OtherMode() && (m.tag == Kit::TAG_BRAND_BLAZ_FLEE || m.tag == Kit::TAG_BRAND_BLAZ_BURST))
                    return;
                if (_firedAt[brand] && Mc::BrandOutlived(m.tag, _firedAt[brand], Clock()))
                    late.push_back(m.tag);
            });
            _peak = std::max(_peak, live);
            for (uint32 const tag : late)
                if (_outlived.insert(tag).second)
                {
                    PostGroupFailure(boss, Mc::TAG_BRAND_OUTLIVED);
                    Say("brands", Acore::StringFormat("outlived tag={} at={:.1f}", tag, Clock() / 1000.f));
                }
        }

        Kit::BrandDirector _director;
        std::array<uint32, Mc::kBrands> _firedAt{};
        std::set<uint32> _outlived;
        uint32 _tickMs = 0;
        uint32 _next = 0;
        uint32 _held = 0;
        uint32 _peak = 0;
    };
}

void AddSC_mcore_drills()
{
    // The sim alone: anywhere else they would be scripts without a creature.
    if (!sConfigMgr->GetOption<bool>("DpsSim.Enabled", false))
        return;
    RegisterCreatureAI(npc_mcore_drill_kite);
    RegisterCreatureAI(npc_mcore_drill_pack);
    RegisterCreatureAI(npc_mcore_drill_firesworn);
    RegisterCreatureAI(npc_mcore_drill_brands);
}
