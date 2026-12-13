/*
 * mod-dungeon-bosses, Razorfen Downs D6H: the hard mode The Long Cold (Amnennar, heroic only, human only; handoff
 * section 3.7), the package on D6's hooks (AmnennarFight.h). Build spec docs/dungeons/razorfen-downs-rework.md "Hard
 * mode: The Long Cold"; the pure half and every number is TheLongColdLogic.h; the Phylactery that arms it is
 * go_coldbringers_phylactery.cpp.
 *
 *   OnEngage   his health 400,000 (user ruling STAGE-D6H Q1 D; the Dire Maul set; a wipe restores the old body), the
 *              summit's numbers raised (LongColdNumbers: Death and Decay never fades, at most 3 live and at most 4
 *              drifting storms, every value and cap at least heroic).
 *   OnUpdate   LC1 the two Cast Downs on the fight's clock (40 s, then 52 s after climb 1 ends: section 10 #55 B
 *              refined, never mid-climb) through KT-RFD's Climb: the yell, his hold and
 *              channel (D6's Hold), 2 s, every living player cast down to the landing (pets and guardians with them,
 *              rule 110), Deepening Cold stacks (LC2, the climb's stack clock; the package ticks 1% a stack a second),
 *              the ramp's storms (LC3, one per station, wall to wall on the pinned chord, Roamers PingPong) and
 *              spectres (LC4, walking down the climb's walk, D6's SpectreNova at 10 yd); the first player back within
 *              15 yd ends his hold; the climb ends when every climber arrived, died or left (or the 90 s safety), and
 *              its ramp units go with it. No Cast Down starts while a climb runs (the old cut is gone).
 *              Section 7 #12 A: TheLongCold::kLandingSeesAmnennar picks whether he is untargetable while out of reach.
 *   OnClimb    R-1-C M-1: a player still on the climb (landed, not arrived) is out of D6's summit kit; ClimbAura
 *              (Deepening Cold) is excluded from D6's summit shapes.
 *   OnEnd      the climb stopped, the ramp's units, circles and auras gone, his body restored on a wipe.
 *
 * Every firing logs "razorfen-downs-build amnennar <mechanic> hp=<pct> t=<s> ..." through D6's Log.
 * `.dbtest rfd longcold info|state|castdown|stations|sightline`. Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "AmnennarFight.h"
#include "AmnennarLogic.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitRoamers.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RazorfenDownsClimb.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "SharedDefines.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TheLongColdLogic.h"
#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using AmnennarRework::AmnennarFight;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

class TheLongColdPackage;

namespace
{
    namespace LC = TheLongCold;

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    Position PositionOf(Point3 const& p)
    {
        return Position(p.x, p.y, p.z, p.o);
    }

    // The exact body health of a hard mode unit (the Dire Maul set, RFK charlga_hard_mode precedent).
    void SetBodyHealth(Creature* creature, uint32 health)
    {
        if (!creature || !health || !creature->IsAlive())
            return;
        creature->SetCreateHealth(health);
        creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
        creature->UpdateMaxHealth();
        creature->SetHealth(creature->GetMaxHealth());
    }

    // The bots' hard bounds on the ramp (rule 14, RB-80): the circle around the spiral and its z band.
    BossMechanics::SpotBounds RampBounds()
    {
        return BossMechanics::SpotBounds().Circle(Position(LC::kRampBoundsCenter.x, LC::kRampBoundsCenter.y,
            (LC::kRampZMin + LC::kRampZMax) / 2.f), LC::kRampBoundsRadiusYd, LC::kRampZMin, LC::kRampZMax);
    }

    // A station's two drift ends (the pinned chord at the station's height).
    std::pair<Position, Position> StationEnds(LC::Station const& st)
    {
        LC::Chord const c = LC::PinnedChord(st);
        return { Position(c.a.x, c.a.y, st.at.z), Position(c.b.x, c.b.y, st.at.z) };
    }

    template <std::size_t N>
    std::vector<LC::Station> StationsOf(std::array<LC::Station, N> const& stations)
    {
        return std::vector<LC::Station>(stations.begin(), stations.end());
    }

    std::vector<LC::Station> Stations(std::size_t climb)
    {
        return climb == 0 ? StationsOf(LC::kClimb1Stations) : StationsOf(LC::kClimb2Stations);
    }

    // The walk down from a spectre's start (s) to the hold point: the climb's 8 yd points below the start, in order.
    std::vector<Position> WalkDown(std::size_t climb, float startS, Position* spawn)
    {
        std::vector<LC::WalkPoint> walk = climb == 0
            ? std::vector<LC::WalkPoint>(LC::kClimb1Walk.begin(), LC::kClimb1Walk.end())
            : std::vector<LC::WalkPoint>(LC::kClimb2Walk.begin(), LC::kClimb2Walk.end());
        std::vector<Position> out;
        for (auto it = walk.rbegin(); it != walk.rend(); ++it)
        {
            if (it->s > startS)
                continue;
            if (it->s == startS)
            {
                if (spawn)
                    *spawn = PositionOf(it->at);
                continue;
            }
            if (it->s >= LC::kSpectreHoldYd)
                out.push_back(PositionOf(it->at));
        }
        return out;
    }

    std::mutex& PackagesLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::unordered_map<Map const*, TheLongColdPackage*>& Packages()
    {
        static std::unordered_map<Map const*, TheLongColdPackage*> packages;
        return packages;
    }
}

class TheLongColdPackage final : public AmnennarRework::AmnennarHardMode
{
public:
    explicit TheLongColdPackage(AmnennarFight& fight)
        : _fight(&fight), _map(fight.Boss() ? fight.Boss()->GetMap() : nullptr), _rampBounds(RampBounds())
    {
        DungeonKit::RoamSpec storms;
        storms.speed = LC::Tune::kRampStormSpeed;
        storms.ignorePathfinding = true;    // W25: straight legs across the ramp (the chord stays on the floor)
        storms.logPrefix = "razorfen-downs-build longcold storms";
        _storms.Configure(std::move(storms));

        DungeonKit::RoamSpec spectres;
        spectres.speed = LC::Tune::kRampSpectreSpeed;
        spectres.periodMs = LC::Tune::kRampGlowPeriodMs;
        spectres.glowMs = LC::Tune::kRampGlowMs;
        spectres.glowSpell = fight.SpectreGlowSpell();
        spectres.onGlow = [this](Unit* /*owner*/, Creature* spectre) { return OnRampGlow(spectre); };
        spectres.onFire = [this](Unit* /*owner*/, Creature* spectre)
        {
            if (spectre)
                _fight->SpectreNovaLook(spectre, KindOf(spectre->GetGUID()));
        };
        spectres.logPrefix = "razorfen-downs-build longcold spectres";
        _spectres.Configure(std::move(spectres));

        std::lock_guard<std::mutex> guard(PackagesLock());
        if (_map)
            Packages()[_map] = this;
    }

    ~TheLongColdPackage() override
    {
        std::lock_guard<std::mutex> guard(PackagesLock());
        auto it = Packages().find(_map);
        if (it != Packages().end() && it->second == this)
            Packages().erase(it);
    }

    // The package on `map` (nullptr between pulls). Only from a chat command (the world thread).
    static TheLongColdPackage* On(Map const* map)
    {
        std::lock_guard<std::mutex> guard(PackagesLock());
        auto it = Packages().find(map);
        return it == Packages().end() ? nullptr : it->second;
    }

    // ---- AmnennarHardMode ------------------------------------------------------------------------------------------

    void OnEngage(AmnennarFight& fight) override
    {
        Creature* boss = fight.Boss();
        if (boss)
        {
            _baseHealth = boss->GetCreateHealth();
            SetBodyHealth(boss, LC::Tune::kHealth);
        }
        Amnennar::AmnennarNumbers const before = fight.Numbers();
        fight.Numbers() = LC::LongColdNumbers(before);
        bool const atLeast = Amnennar::NumbersAtLeast(fight.Numbers(), Amnennar::NumbersFor(true))
            && Amnennar::CapsAtLeastHeroic(fight.Numbers());
        fight.Log("longcold-engage", Acore::StringFormat("health={} base={} decay-life={} caps={}/{} "
            "at-least-heroic={} sees={} cast-down1={}s cast-down2=climb1-end+{}s", boss ? boss->GetMaxHealth() : 0,
            _baseHealth, fight.Numbers().decayLifeMs, fight.Numbers().maxLiveDecays,
            fight.Numbers().maxDriftingStorms, atLeast ? 1 : 0, _landingSees ? 1 : 0, LC::Tune::kCastDown1AtMs / 1000,
            LC::Tune::kCastDown2AfterClimb1Ms / 1000));
        fight.RefreshDescriptors();
    }

    void OnUpdate(AmnennarFight& fight, uint32 diff) override
    {
        Creature* boss = fight.Boss();
        if (!boss || !boss->IsInWorld())
            return;

        // LC2 the second's tick first: the stacks gained before it (ColdCostPct's convention).
        _coldTickMs += diff;
        if (_coldTickMs >= LC::Tune::kColdTickMs)
        {
            _coldTickMs -= LC::Tune::kColdTickMs;
            if (_climb.Climbing())
                ColdTick(fight);
        }

        _climb.Update(boss, diff);
        _storms.Update(boss, diff);
        _spectres.Update(boss, diff);

        // Section 10 #55 B: never while a climb runs; the second waits for climb 1's end plus the delay.
        if (!_climb.Active())
        {
            std::size_t const due = LC::CastDownDue(fight.ClockMs(), _castDowns, _climb1EndMs);
            if (due < LC::kClimbs)
                BeginCastDown(fight, due, false);
        }
    }

    // R-1-C M-1: cast down and not back at the summit (the climb's own list: landed, not arrived, not gone).
    bool OnClimb(Player const* player) const override
    {
        if (!player || !_climb.Climbing())
            return false;
        uint64 const raw = player->GetGUID().GetRawValue();
        std::vector<uint64> const climbing = _climb.Tracker().Climbing();
        return std::find(climbing.begin(), climbing.end(), raw) != climbing.end();
    }

    uint32 ClimbAura() const override { return LC::SPELL_DEEPENING_COLD; }

    void OnEnd(AmnennarFight& fight, bool won) override
    {
        Creature* boss = fight.Boss();
        if (boss)
            _climb.Stop(boss);
        EndRamp(fight, won ? "won" : "end");
        if (boss && boss->IsInWorld())
        {
            boss->RemoveAurasDueToSpell(LC::SPELL_COLD_CHANNEL);
            for (MapReference const& ref : boss->GetMap()->GetPlayers())
                if (Player* player = ref.GetSource())
                {
                    player->RemoveAurasDueToSpell(LC::SPELL_DEEPENING_COLD);
                    player->RemoveAurasDueToSpell(LC::SPELL_RAMP_STORM_CHILL);
                    player->RemoveAurasDueToSpell(LC::SPELL_CAST_DOWN);
                }
            if (!won && _baseHealth)
                SetBodyHealth(boss, _baseHealth);
        }
        fight.Log("longcold-end", Acore::StringFormat("won={} {}", won ? 1 : 0, Describe()));
    }

    std::string Describe() const override
    {
        return Acore::StringFormat("longcold: cast-downs={} climb={} phase={} out={} storms={} spectres={} "
            "cold-ticks={} landed={} arrived={} climb1-end={} sees={}", _castDowns,
            _current < LC::kClimbs ? _current + 1 : 0,
            _climb.Warning() ? "warning" : _climb.Climbing() ? "climbing" : "idle", _climb.OutOfReach() ? 1 : 0,
            _storms.Size(), _spectres.Size(), _coldTicks, _landed, _arrived,
            _climb1EndMs == LC::kClimbNotEnded ? std::string("-") : Acore::StringFormat("{}s", _climb1EndMs / 1000),
            _landingSees ? 1 : 0);
    }

    // ---- `.dbtest rfd longcold` -------------------------------------------------------------------------------------

    // The next Cast Down now (a GM is cast down too); false when both have run or a climb still runs (section 10
    // #55 B: never mid-climb, the GM included).
    bool ForceCastDown(AmnennarFight& fight)
    {
        if (_castDowns >= LC::kClimbs || _climb.Active())
            return false;
        return BeginCastDown(fight, _castDowns, true);
    }

    void SetLandingSees(bool sees) { _landingSees = sees; }
    bool LandingSees() const { return _landingSees; }
    uint32 StacksOf(ObjectGuid player) const { return _climb.StacksOf(player); }

private:
    bool BeginCastDown(AmnennarFight& fight, std::size_t climb, bool gm)
    {
        Creature* boss = fight.Boss();
        if (!boss)
            return false;
        // Section 10 #55 B: a climb is never cut. Both callers wait for its end; this refusal changes nothing.
        if (_climb.Active())
            return false;
        _castDowns = climb + 1;
        _current = climb;
        _landed = 0;
        _arrived = 0;
        _coldTickMs = 0;

        ObjectGuid const bossGuid = boss->GetGUID();
        RazorfenDownsKit::ClimbSpec spec;
        spec.landing = PositionOf(LC::LandingOf(climb));
        spec.arrival = LC::ArrivalArena();     // R-1-C n-3: the room, not the ramp's inner edge under it
        spec.tuning = LC::ClimbTuningFor();
        spec.stackSpell = LC::SPELL_DEEPENING_COLD;
        spec.castDownSpell = LC::SPELL_CAST_DOWN;
        spec.guard = fight.Guard();
        spec.untargetableWhileOut = LC::UntargetableWhileOut(_landingSees);
        spec.includeGameMasters = gm;
        spec.logPrefix = Acore::StringFormat("razorfen-downs-build longcold climb{}", climb + 1);
        spec.onWarn = [this, climb](Creature* owner)
        {
            _fight->Say(climb == 0 ? LC::YELL_CAST_DOWN_1 : LC::YELL_CAST_DOWN_2);
            _fight->Hold(true, "cast-down");
            owner->CastSpell(owner, LC::SPELL_COLD_CHANNEL, true);
            SpawnRamp(*_fight, climb);
        };
        spec.onLand = [this, climb](Creature* /*owner*/, Player* p)
        {
            ++_landed;
            BringCompanions(p, climb);
        };
        spec.onArrive = [this](Creature* /*owner*/, Player* p)
        {
            ++_arrived;
            _fight->Log("longcold-arrive", Acore::StringFormat("player={} climb={}", p->GetName(), _current + 1));
        };
        spec.onResume = [this](Creature* owner, Player* first)
        {
            owner->RemoveAurasDueToSpell(LC::SPELL_COLD_CHANNEL);
            _fight->Hold(false, "climb-resume");
            _fight->Say(LC::EMOTE_RESUME, first);
        };
        spec.onEnd = [this, bossGuid](Creature* owner, uint32 landed, uint32 arrived, bool timedOut)
        {
            if (_current == 0)
                _climb1EndMs = _fight->ClockMs();      // section 10 #55 B: Cast Down 2's delay counts from here
            if (_fight->Held())
            {
                owner->RemoveAurasDueToSpell(LC::SPELL_COLD_CHANNEL);
                _fight->Hold(false, "climb-end");
            }
            EndRamp(*_fight, timedOut ? "timed-out" : "climbed");
            _fight->Log("longcold-climb-end", Acore::StringFormat("climb={} landed={} arrived={} timed-out={} boss={}",
                _current + 1, landed, arrived, timedOut ? 1 : 0, bossGuid.GetCounter()));
        };
        bool const begun = _climb.Begin(boss, std::move(spec));
        if (!begun)
        {
            if (climb == 0)
                _climb1EndMs = fight.ClockMs();     // no climb 1 to wait for: the delay counts from now
            if (fight.Held())                       // a hold with no climb to end it
            {
                boss->RemoveAurasDueToSpell(LC::SPELL_COLD_CHANNEL);
                fight.Hold(false, "cast-down-refused");
            }
        }
        fight.Log("longcold-cast-down", Acore::StringFormat("climb={} begun={} gm={} untargetable={} t={}s", climb + 1,
            begun ? 1 : 0, gm ? 1 : 0, LC::UntargetableWhileOut(_landingSees) ? 1 : 0, fight.ClockMs() / 1000));
        return begun;
    }

    // Rule 110: a climber's pet and guardians land with it (the climb moves players only). Totems stay where they
    // were dropped and vehicles are not moved (R-1-C n-1).
    void BringCompanions(Player* p, std::size_t climb)
    {
        Position const at = PositionOf(LC::LandingOf(climb));
        std::vector<ObjectGuid> companions;
        for (Unit* unit : p->m_Controlled)
            if (unit && unit->IsInWorld() && unit->IsAlive() && unit->GetMap() == p->GetMap() && !unit->IsTotem()
                && !unit->IsVehicle())
                companions.push_back(unit->GetGUID());
        for (ObjectGuid const& g : companions)
            if (Unit* unit = ObjectAccessor::GetUnit(*p, g))
            {
                unit->AttackStop();
                unit->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), at.GetOrientation());
            }
    }

    // LC3 and LC4: the climb's storms and spectres, spawned at the yell (their 2 s telegraphs run out as the group
    // lands).
    void SpawnRamp(AmnennarFight& fight, std::size_t climb)
    {
        Creature* boss = fight.Boss();
        if (!boss)
            return;
        float const stormPct = std::max(LC::Tune::kRampStormPct, fight.Numbers().stormPct);
        std::vector<LC::Station> const stations = Stations(climb);
        uint32 storms = 0;
        for (std::size_t i = 0; i < stations.size(); ++i)
        {
            auto [a, b] = StationEnds(stations[i]);
            if (i % 2)
                std::swap(a, b);    // alternate ends: neighbors never block the same wall
            Creature* storm = fight.Summon(LC::NPC_RAMP_STORM, a, 0, false);
            if (!storm)
                continue;
            storm->CastSpell(storm, LC::SPELL_RAMP_STORM_LOOK, true);
            MechanicRef ref = Mechanic::Circle(boss, BossMechanics::Anchor(static_cast<Unit const*>(storm)),
                LC::Tune::kRampStormRadiusYd, Ms(LC::Tune::kRampStormWarnMs));
            ref.Persistent(Ms(LC::Tune::kClimbMaxMs + LC::Tune::kCastDownWarnMs), Ms(LC::Tune::kRampStormTickMs))
                .Damage(stormPct).TankDamage(stormPct).Spell(LC::SPELL_RAMP_STORM_HIT)
                .Rider(LC::SPELL_RAMP_STORM_CHILL).Within(_rampBounds).ZTolerance(LC::Tune::kRampStormZToleranceYd)
                .Tag(LC::TAG_RAMP_STORM);
            MechanicHandle const h = ref.Handle();
            _stormCircles.push_back(h);
            fight.Track(h);
            DungeonKit::RoamJoin join;
            join.mode = DungeonKit::RoamMode::PingPong;
            join.path = { a, b };
            join.glow = false;
            if (_storms.Add(boss, storm, join))
                ++storms;
        }

        uint32 spectres = 0;
        std::vector<LC::SpectreStart> starts = climb == 0
            ? std::vector<LC::SpectreStart>(LC::kClimb1Spectres.begin(), LC::kClimb1Spectres.end())
            : std::vector<LC::SpectreStart>(LC::kClimb2Spectres.begin(), LC::kClimb2Spectres.end());
        for (std::size_t i = 0; i < starts.size(); ++i)
        {
            Position spawn;
            std::vector<Position> path = WalkDown(climb, starts[i].s, &spawn);
            if (path.empty())
                continue;
            Creature* spectre = fight.Summon(LC::NPC_RAMP_SPECTRE, spawn, 0, false);
            if (!spectre)
                continue;
            Amnennar::SpectreKind const kind = starts[i].shadow ? Amnennar::SpectreKind::Shadow
                : Amnennar::SpectreKind::Frost;
            spectre->SetDisplayId(starts[i].shadow ? Amnennar::kDisplayShadowSpectre : Amnennar::kDisplayFrostSpectre);
            if (starts[i].shadow)
                if (Aura* turn = boss->AddAura(Amnennar::SPELL_SHADOW_TURN, spectre))
                {
                    turn->SetMaxDuration(-1);
                    turn->SetDuration(-1);
                }
            _kinds[spectre->GetGUID()] = kind;
            DungeonKit::RoamJoin join;
            join.mode = DungeonKit::RoamMode::Path;
            join.path = std::move(path);
            join.glow = true;
            join.firstGlowInMs = LC::FirstGlowMs(i);
            if (_spectres.Add(boss, spectre, join))
                ++spectres;
        }
        fight.Log("longcold-ramp", Acore::StringFormat("climb={} storms={} radius={:.1f} pct={:.0f} spectres={} "
            "nova={:.0f}yd", climb + 1, storms, LC::Tune::kRampStormRadiusYd, stormPct, spectres,
            std::max(LC::Tune::kRampNovaYd, fight.Numbers().novaYd)));
    }

    // The climb's units go (its end or the encounter's end): circles canceled, storms and spectres despawned.
    void EndRamp(AmnennarFight& fight, char const* why)
    {
        Creature* boss = fight.Boss();
        std::size_t const storms = _storms.Size();
        std::size_t const spectres = _spectres.Size();
        if (boss)
        {
            for (MechanicHandle& h : _stormCircles)
                if (h)
                    Mechanic::Cancel(boss, h);
            _storms.DespawnAll(boss);
            _spectres.DespawnAll(boss);
        }
        _stormCircles.clear();
        _kinds.clear();
        if (storms || spectres)
            fight.Log("longcold-ramp-end", Acore::StringFormat("why={} storms={} spectres={}", why, storms, spectres));
    }

    // LC2: each climber with stacks takes 1% of the reference row a stack (one registry hit per stack count). Only
    // the climb's own climbers (R-1-C m-2: landed, not arrived, not gone), never the map at large. The hits are
    // one-shot: not tracked (R-1-C n-2).
    void ColdTick(AmnennarFight& fight)
    {
        Creature* boss = fight.Boss();
        if (!boss)
            return;
        std::map<uint32, GuidSet> byStacks;
        for (uint64 raw : _climb.Tracker().Climbing())
        {
            Player* p = ObjectAccessor::GetPlayer(*boss, ObjectGuid(raw));
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->GetMap() != boss->GetMap())
                continue;
            if (uint32 const stacks = DungeonKit::Stacks(p, LC::SPELL_DEEPENING_COLD))
                byStacks[stacks].insert(p->GetGUID());
        }
        for (auto const& [stacks, guids] : byStacks)
        {
            DungeonKit::RegistryHitSpec spec;
            spec.pct = LC::Tune::kColdPctPerStack * float(stacks);
            spec.tankPct = spec.pct;        // rule 17: the tank row on the tank
            spec.school = SPELL_SCHOOL_FROST;
            spec.spellId = LC::SPELL_COLD_HIT;
            spec.weakened = false;          // no dodge: the climb is the answer
            spec.tag = LC::TAG_DEEPENING_COLD;
            DungeonKit::RegistryHit(boss, guids, spec);
        }
        if (!byStacks.empty())
            ++_coldTicks;
    }

    MechanicHandle OnRampGlow(Creature* spectre)
    {
        if (!spectre)
            return {};
        Amnennar::SpectreKind const kind = KindOf(spectre->GetGUID());
        bool const shadow = kind == Amnennar::SpectreKind::Shadow;
        Amnennar::AmnennarNumbers const& n = _fight->Numbers();
        float const radius = std::max(LC::Tune::kRampNovaYd, n.novaYd);
        return _fight->SpectreNova(spectre, kind, radius, LC::RampNovaPct(n, shadow),
            shadow ? LC::TAG_RAMP_SHADOW_NOVA : LC::TAG_RAMP_NOVA, false, &_rampBounds);
    }

    Amnennar::SpectreKind KindOf(ObjectGuid spectre) const
    {
        auto it = _kinds.find(spectre);
        return it == _kinds.end() ? Amnennar::SpectreKind::Frost : it->second;
    }

    AmnennarFight* _fight;
    Map const* _map;
    BossMechanics::SpotBounds const _rampBounds;
    uint32 _baseHealth = 0;
    bool _landingSees = LC::kLandingSeesAmnennar;
    RazorfenDownsKit::Climb _climb;
    DungeonKit::Roamers _storms;
    DungeonKit::Roamers _spectres;
    std::vector<MechanicHandle> _stormCircles;
    std::map<ObjectGuid, Amnennar::SpectreKind> _kinds;
    std::size_t _castDowns = 0;
    std::size_t _current = LC::kClimbs;
    uint32 _coldTickMs = 0;
    uint32 _coldTicks = 0;
    uint32 _landed = 0;
    uint32 _arrived = 0;
    uint64 _climb1EndMs = LC::kClimbNotEnded;     // the fight clock at climb 1's end (section 10 #55 B)
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest rfd longcold <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenDownsTest::ShowBossInfo(handler, NPC_AMNENNAR, SLOT_AMNENNAR);
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = RazorfenDownsTest::GmInstance(handler);
        if (!instance)
            return false;
        RazorfenDownsTest::PrintRunState(handler, instance);
        Map* map = handler->GetPlayer()->GetMap();
        AmnennarFight* fight = AmnennarRework::FindAmnennarFight(map);
        TheLongColdPackage* package = fight && fight->HardMode() ? TheLongColdPackage::On(map) : nullptr;
        handler->PSendSysMessage("package registered {}; fight live {}; hard mode pull {}; sightline constant {}",
            AmnennarRework::AmnennarHardModeRegistered() ? 1 : 0, fight ? 1 : 0, fight && fight->HardMode() ? 1 : 0,
            LC::kLandingSeesAmnennar ? 1 : 0);
        if (package)
            handler->PSendSysMessage("{} | clock {}s held {} | my Deepening Cold {}", package->Describe(),
                fight->ClockMs() / 1000, fight->Held() ? 1 : 0, package->StacksOf(handler->GetPlayer()->GetGUID()));
        return true;
    }

    TheLongColdPackage* Running(ChatHandler* handler, AmnennarFight** fightOut)
    {
        if (!RazorfenDownsTest::RequireRfd(handler))
            return nullptr;
        Map* map = handler->GetPlayer()->GetMap();
        AmnennarFight* fight = AmnennarRework::FindAmnennarFight(map);
        TheLongColdPackage* package = fight && fight->HardMode() ? TheLongColdPackage::On(map) : nullptr;
        if (!package)
        {
            handler->SendErrorMessage("{}", "No The Long Cold pull is running (arm the Phylactery on heroic, then pull "
                "Amnennar).");
            return nullptr;
        }
        *fightOut = fight;
        return package;
    }

    // `castdown`: the next Cast Down now (the GM is cast down too).
    bool HandleCastDown(ChatHandler* handler)
    {
        AmnennarFight* fight = nullptr;
        TheLongColdPackage* package = Running(handler, &fight);
        if (!package)
            return false;
        bool const ok = package->ForceCastDown(*fight);
        handler->PSendSysMessage("The Long Cold: Cast Down {}.", ok ? "begun (2 s)"
            : "refused (both have run, or a climb still runs)");
        return ok;
    }

    // `sightline <0|1>`: section 7 #12 A for this pull only (the next Cast Down reads it); the constant is
    // TheLongCold::kLandingSeesAmnennar.
    bool HandleSightline(ChatHandler* handler, uint32 sees)
    {
        AmnennarFight* fight = nullptr;
        TheLongColdPackage* package = Running(handler, &fight);
        if (!package)
            return false;
        package->SetLandingSees(sees != 0);
        handler->PSendSysMessage("The Long Cold: landing sees Amnennar {} for this pull (he is {} while out of reach "
            "from the next Cast Down).", sees ? 1 : 0, sees ? "untargetable" : "targetable");
        return true;
    }

    // `stations`: each storm station's pinned chord against a live wall ray (stand on map 129).
    bool HandleStations(ChatHandler* handler)
    {
        if (!RazorfenDownsTest::RequireRfd(handler))
            return false;
        Player* gm = handler->GetPlayer();
        DungeonKit::WallRaySpec ray;
        ray.inset = LC::Tune::kRampStormInsetYd + 1.f;     // the wall, where the mesh edge is 1 yd short of it
        for (std::size_t climb = 0; climb < LC::kClimbs; ++climb)
            for (LC::Station const& st : Stations(climb))
            {
                auto const [a, b] = StationEnds(st);
                float const pinned = a.GetExactDist2d(b);
                DungeonKit::WallChord const live = DungeonKit::WallRay(gm, PositionOf(st.at), st.bearing, ray);
                handler->PSendSysMessage("climb {} s {:.0f}: lane {:.1f} | pinned ({:.1f}, {:.1f}) - ({:.1f}, {:.1f}) "
                    "{:.1f} yd | live {} {:.1f} yd z {:.1f}/{:.1f}", climb + 1, st.s, LC::LaneAtWallYd(st),
                    a.GetPositionX(), a.GetPositionY(), b.GetPositionX(), b.GetPositionY(), pinned,
                    live.valid ? "ok" : "none", live.Length(), live.aZ, live.bZ);
            }
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "castdown",  HandleCastDown,  SEC_GAMEMASTER, Console::No },
            { "sightline", HandleSightline, SEC_GAMEMASTER, Console::No },
            { "stations",  HandleStations,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_amnennar_hard_mode_rework()
{
    AmnennarRework::RegisterAmnennarHardMode([](AmnennarFight& fight)
    {
        return std::make_unique<TheLongColdPackage>(fight);
    });
    RazorfenDownsTest::RegisterBoss(TheLongCold::kKey, TestCommands());
}
