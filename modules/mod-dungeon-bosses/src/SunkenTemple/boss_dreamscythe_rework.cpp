/*
 * mod-dungeon-bosses, Sunken Temple D1: Dreamscythe (5721), slot SLOT_DREAMSCYTHE (1), the warden at the ring's door
 * (spawn 239020 at kDreamscytheSpot, moved by the S0 rev; phase 1, no path, no formation). Normal 280,000, heroic
 * 355,000 (Health::kDreamscythe). Build spec docs/dungeons/sunken-temple-rework.md "Dreamscythe" (S:435-597, Build
 * spec 579); handoff section 3.5 D1 digest, 3.6, 3.8, 3.11 (P3 ThrowFrom, P7 GrowthFactor), section 10; NAVMESH 5.1;
 * VISUALS-REPORT Dreamscythe. Bound by apps/dbc-tools source/npcs/sunken_temple/dreamscythe.py (S0's binding, his
 * spells 223600-223615 and the Dream Stalker 302125); numbers and rules in DreamscytheLogic.h.
 *
 *   Hold the line   he never chases (no combat movement) and never steps back: every advance is a script MovePoint
 *                   along the runway toward the door, capped at the mist line (the line lost: line 5): 87 yd ahead on
 *                   the north frame, round the hall's bend; 41 on the south one.
 *                   The door side is read once at the pull from the first attacker (rule 158; the north frame, stair
 *                   B, unless the pull came from behind him). The reach rule (F27): his victim out of melee 4 s on
 *                   the door side, he steps up to 3 yd short of it (an advance like any other).
 *   Acid Bath       on the pull he turns and breathes down the hall behind him: a persistent Line Zone 30 yd deep,
 *                   full width, 25% a second (heroic 50%) for the fight (tag 1410); each advance re-registers the
 *                   lost floor (his spawn to 2 yd behind him) as a strip a leg of the runway, the old one lifted as
 *                   the new one's 1.5 s warning ends. Goo stalkers every 10 yd. A north pull also covers the west
 *                   alcove behind him (GA-m2: no unthrown safe spot).
 *   Acid Breath     at 3 and 10 s of each 30 s cycle: a 2 s bar and a 7 x 15 yd Line from him down the runway's half
 *                   the tank stands in (tag 1411): 40% (heroic 50%), Weakened, each player hit thrown 8 yd toward the
 *                   door, he advances 3 yd a player hit; the lane then lingers 6 s at 5% a second (heroic 25%; 1412).
 *   Turn Back       at 15 s: a 3 s bar, the stock yell (group 0) and an emote (2), a 5 yd Stack on the tank (1413).
 *                   At the landing every player is hit and thrown toward the door by its cluster count (within 5
 *                   yd, itself included, before anyone moves): 5+ 15% and 2 yd, 4 20% and 4, 3 25% and 7, 2 35% and
 *                   11, alone 50% (heroic 75%) and 15 (1414 is the drill's judge; here a logged count). He advances
 *                   as far as the tank was thrown. A shared hit: no Weakened.
 *   Gale            at 23 s: an emote (3), a 6 s channel and a 10 yd Stack on him (1415); four gusts 1.5 s apart
 *                   each throw every player 5 yd toward the door for 3%; at the end he advances 2 yd for each
 *                   player more than 10 yd from him, 10 at most (1416 is the drill's judge; here a logged count).
 *   Driven Out      a player one of his throws carries from the runway past the line is cast out (1418): the look,
 *                   a teleport to the side the group pulled from (stair B's top; on a south pull R2's spot between
 *                   him and the pair, the pair's own spot once both are dead) and a yell (4); he heals 3%, 5 at most
 *                   a fight (heroic no cap: a logged technical ceiling of 30). Walking past it costs nothing.
 *   The runway      his reach ends at the line (GA-M1): a player past it takes no Turn Back or gust, is never thrown
 *                   or cast out again, and counts in no cluster, no far count and no pool pick.
 *   No Way Back     heroic: every throw x1.5 a cycle (GrowthFactor, rule 148), a stack of SPELL_NO_WAY_BACK a cycle
 *                   (its visual cap; the ceiling, eight cycles, is logged; RB-121); 1419 with the advances.
 *   Acid Pool       heroic: with each breath a 3 yd Circle 10 yd behind the player farthest from him (along the
 *                   runway, kept on the floor), 25% a second for the fight: one ZoneSet (1417), a goo stalker each.
 *
 * Every firing logs one INFO line "sunken-temple-build dreamscythe <mechanic> ..." (LogFiring), and the fight's end
 * one summary line of the counters (rule 156). `.dbtest sunk dreamscythe <subcommand>` fires one (breath, turnback,
 * gale, advance, castout) and `state` prints the fight.
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The stock SmartAI (Wing Flap 12882 and Acid Breath 12884 on
 * timers, the aggro line, the phase flip and the call for help) is replaced, not copied; its two lines are kept.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DreamscytheLogic.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitEdges.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "TemporarySummon.h"
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using namespace Dreamscythe;
using Dreamscythe::kKey;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    uint32 constexpr kAdvancePointId = 1;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    Position OnFloor(Vec2 at, float orientation = 0.f)
    {
        return Position(at.x, at.y, kDreamscytheSpot.z, orientation);
    }

    // A registry resolve, queued for UpdateAI (no registration inside a resolve; the lambda holds no Unit*).
    struct Resolved
    {
        uint32 tag = 0;
        std::vector<ObjectGuid> hits;
    };
    using ResolveQueue = std::vector<Resolved>;

    DungeonKit::BarSpec const kBreathBar{ .spell = SPELL_ACID_BREATH, .tag = TAG_ACID_BREATH, .name = "acid-breath",
                                          .kickable = false, .retryMs = Tune::kBarRetryMs };
    DungeonKit::BarSpec const kTurnBackBar{ .spell = SPELL_TURN_BACK, .tag = TAG_TURN_BACK, .name = "turn-back",
                                            .kickable = false, .retryMs = Tune::kBarRetryMs };
}

// Dreamscythe 5721 (and the heroic copy)
struct boss_dreamscythe_rework : public BossAI
{
    explicit boss_dreamscythe_rework(Creature* creature)
        : BossAI(creature, SLOT_DREAMSCYTHE), _arena(ArenaFor(SLOT_DREAMSCYTHE), LeashOptions(kKey)),
          _bars(kLogDungeon, kKey), _resolved(std::make_shared<ResolveQueue>()), _frame(NorthFrame())
    {
        me->SetCombatMovement(false);       // he never chases: every step is an advance (Build spec)
    }

    static boss_dreamscythe_rework* AIOf(Creature* boss)
    {
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_dreamscythe_rework*>(boss->AI());
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        Cleanup("reset");
        _Reset();
        _arena.Reset();
        me->SetCombatMovement(false);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");      // a `.dbtest` firing out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _frame = FrameForPull(who ? DungeonKit::PlaneOf(who) : PointAt(NorthFrame(), 1.f), PairDone());
        _bounds = MakeBounds(_frame);
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_DREAMSCYTHE;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _arena.Engage(me);
        OnBossPull(me, kKey);
        Talk(TEXT_AGGRO);
        PullBreath();
        PlaceMist();
        if (_heroic)
            OpenPools();
        Log("engage", Acore::StringFormat("door={} line_s={:.1f} who={} heroic={}", _frame.north ? "north" : "south",
            _frame.lineS, who ? who->GetName() : "-", _heroic ? 1 : 0));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_engaged)
            LogSummary(me, kKey, Acore::StringFormat("end=evade reason={} {}", uint32(why), Counts()));
        Cleanup("evade");
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(TEXT_DEATH);
        LogFiring(me, kKey, "death", _now, Acore::StringFormat("killer={} {}", killer ? killer->GetName() : "none",
            Counts()));
        if (_engaged)
            LogSummary(me, kKey, Acore::StringFormat("end=kill {}", Counts()));
        _arena.Reset();
        _bars.Reset();
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // His stalkers are scenery (their SummonSet): never zoned in.
    void JustSummoned(Creature* summon) override
    {
        if (summon && summon->GetEntry() != NPC_DREAM_STALKER)
            BossAI::JustSummoned(summon);
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (!summon)
            return;
        BossAI::SummonedCreatureDespawn(summon);
        _stalkers.Remove(summon->GetGUID());
    }

    // GA-m1: a cast that starts during a walk stops it short (the point generator ends with the cast); the walk is
    // sent again until he reaches the committed point (a few times at most), so the lost floor never lies ahead.
    void MovementInform(uint32 type, uint32 id) override
    {
        if (type != POINT_MOTION_TYPE || id != kAdvancePointId)
            return;
        Vec2 const target = PointAt(_frame, _s);
        if (_engaged && StoppedShort(DungeonKit::PlaneOf(me), target) && _walkRelaunches < Tune::kWalkRelaunches)
        {
            ++_walkRelaunches;
            Log("advance-resume", Acore::StringFormat("s={:.1f} left={:.1f} n={}", _s,
                DungeonKit::Distance(DungeonKit::PlaneOf(me), target), _walkRelaunches));
            me->GetMotionMaster()->MovePoint(kAdvancePointId, target.x, target.y, kDreamscytheSpot.z);
            return;
        }
        _walking = false;
        if (Unit* victim = me->GetVictim())
            me->SetFacingToObject(victim);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        _now += diff;
        // Engine order: the bar's end, the queued resolves (throws and advances), the cast-outs, the lifted strips,
        // the Gale's gusts and end, No Way Back's cycle, the next beat, the reach rule, the melee.
        if (auto r = _bars.Check(me))
            OnBarEnded(*r);
        DrainResolves();
        UpdateCastOuts();
        UpdateRetired();
        UpdateGale();
        UpdateCycle();
        UpdateBeats();
        UpdateReach(diff);
        if (!_bars.Busy(me) && !_galeActive)
            DoMeleeAttackIfReady();
    }

    // ---- `.dbtest sunk dreamscythe` ---------------------------------------------------------------------------------

    bool Engaged() const { return _engaged; }

    bool TestBreath() { return StartBreath(true); }
    bool TestTurnBack() { return StartTurnBack(true); }
    bool TestGale() { return StartGale(true); }

    void TestAdvance(float yd)
    {
        Advance(yd, "forced");
    }

    void TestCastOut(Player* player)
    {
        if (player)
            CastOut(player, "forced");
    }

    std::string DescribeState() const
    {
        return Acore::StringFormat("engaged={} heroic={} now={} cycle={} beat={} | door={} s={:.1f}/{:.1f} walking={} "
            "line_lost={} | bar={} gale={} gusts={} | factor={:.2f} nwb={} | pending_cast_outs={} | {}",
            _engaged ? 1 : 0, _heroic ? 1 : 0, _now, _cycle, _beat, _frame.north ? "north" : "south", _s,
            _frame.lineS, _walking ? 1 : 0, _lineLost ? 1 : 0, _bars.Armed() ? 1 : 0, _galeActive ? 1 : 0,
            _gustsDone, ThrowFactor(_cycle, _heroic), DungeonKit::Stacks(me, SPELL_NO_WAY_BACK), _castOutQueue.size(),
            Counts());
    }

private:
    struct PendingCastOut
    {
        ObjectGuid player;
        uint32 at = 0;
        std::string why;
    };

    struct Retired
    {
        MechanicHandle handle;
        uint32 at = 0;
    };

    // ---- logs ------------------------------------------------------------------------------------------------------

    void Log(char const* mechanic, std::string const& detail = {}) const
    {
        LogFiring(me, kKey, mechanic, _now, detail);
    }

    // Rule 156: the counters of the summary line.
    std::string Counts() const
    {
        return Acore::StringFormat("cycles={} breaths={} breath_hits={} lanes={} turn_backs={} alone={} gales={} "
            "gusts={} gale_far={} advances={} advanced_yd={:.1f} reach_steps={} line_lost={} throws={} "
            "throws_blocked={} cast_outs={} heals={} pools={}", _cycle, _breaths, _breathHits, _lanes, _turnBacks,
            _alone, _gales, _gustsTotal, _galeFar, _advances, _advancedYd, _reachSteps, _lineLost ? 1 : 0, _throws,
            _throwsBlocked, _castOuts, _heals, _poolsPlaced);
    }

    // ---- set-up ----------------------------------------------------------------------------------------------------

    static BossMechanics::SpotBounds MakeBounds(Frame const& frame)
    {
        std::vector<Position> points;
        for (Vec2 const& v : BoundsPolygon(frame))
            points.push_back(OnFloor(v));
        BossMechanics::SpotBounds bounds;
        bounds.Polygon(std::move(points), kRingZMin, kRingZMax);
        return bounds;
    }

    // Boss data: no kill order, no interrupts, no dispels (Build spec). The descriptor is set empty so a stale one
    // from another fight never carries over.
    void Describe()
    {
        Mechanic::Describe(me, BossMechanics::Descriptor{});
    }

    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player))
                out.push_back(player);
        }
        return out;
    }

    // GA-M1: the fight's players on the runway (his side of the line); a player past it is out of his reach.
    std::vector<Player*> RunwayPlayers() const
    {
        std::vector<Player*> out;
        for (Player* player : FightPlayers())
            if (OnRunway(_frame, DungeonKit::PlaneOf(player)))
                out.push_back(player);
        return out;
    }

    // GA-m3: Morphaz and Hazzas both dead (a south pull's cast-out may land at their spot).
    bool PairDone() const
    {
        return instance && instance->GetBossState(SLOT_MORPHAZ) == DONE && instance->GetBossState(SLOT_HAZZAS) == DONE;
    }

    void SpawnLook(Vec2 at, uint32 look)
    {
        if (TempSummon* stalker = me->SummonCreature(NPC_DREAM_STALKER, OnFloor(at), TEMPSUMMON_MANUAL_DESPAWN))
        {
            stalker->SetReactState(REACT_PASSIVE);
            stalker->CastSpell(stalker, look, true);
            _stalkers.Add(stalker);
        }
    }

    MechanicRef& Bath(MechanicRef& ref) const
    {
        float const pct = Tune::kBathPct(_heroic);
        return ref.Persistent(Ms(Tune::kFightLongMs), Ms(Tune::kBathTickMs)).Damage(pct).TankDamage(pct)
            .School(SPELL_SCHOOL_NATURE).Spell(SPELL_ACID_BATH_HIT).Within(_bounds)
            .Color(BossMechanics::Color::Green).Tag(TAG_ACID_BATH).NoCross();
    }

    // The pull: he turns and breathes down the hall behind him; the bath is a wall for the fight.
    void PullBreath()
    {
        me->SetFacingTo(_frame.deepBearing);
        me->CastSpell(me, SPELL_PULL_BREATH, true);
        Vec2 const start = DungeonKit::Advance(_frame.origin, _frame.deepBearing, Tune::kBathBehindYd);
        MechanicRef ref = Mechanic::Line(me, OnFloor(start, _frame.deepBearing), _frame.deepBearing,
            Tune::kBathDepthYd, _frame.deepWidth, Ms(Tune::kWarnFloorMs));
        if (ref.IsValid())
        {
            Bath(ref);
            _bath = ref.Handle();
        }
        else
            Log("bath-refused", "the registry refused the bath");
        for (float d = Tune::kLookSpacingYd / 2.f; d < Tune::kBathDepthYd; d += Tune::kLookSpacingYd)
            SpawnLook(DungeonKit::Advance(start, _frame.deepBearing, d), SPELL_ACID_BATH_LOOK);
        if (_frame.north)
            CoverAlcove();
        Log("acid-bath", Acore::StringFormat("tag={} depth={:.0f} width={:.0f} pct={:.0f} alcove={}",
            uint32(TAG_ACID_BATH), Tune::kBathDepthYd, _frame.deepWidth, Tune::kBathPct(_heroic), _alcove ? 1 : 0));
    }

    // GA-m2: on a north pull the west alcove behind him is bath too (its mouth lies past the fixed bath's side).
    void CoverAlcove()
    {
        MechanicRef ref = Mechanic::Line(me, OnFloor(kAlcoveStripStart, kAlcoveStripBearing), kAlcoveStripBearing,
            kAlcoveStripLengthYd, kAlcoveStripWidthYd, Ms(Tune::kWarnFloorMs));
        if (!ref.IsValid())
        {
            Log("alcove-refused", "the registry refused the alcove strip");
            return;
        }
        Bath(ref);
        _alcove = ref.Handle();
        for (float d = Tune::kLookSpacingYd / 2.f; d < kAlcoveStripLengthYd; d += Tune::kLookSpacingYd)
            SpawnLook(DungeonKit::Advance(kAlcoveStripStart, kAlcoveStripBearing, d), SPELL_ACID_BATH_LOOK);
    }

    // The mist line across the hall (look only: crossing it on foot costs nothing).
    void PlaceMist()
    {
        for (uint32 i = 0; i < Tune::kMistStalkers; ++i)
        {
            float const lateral = (float(i) - float(Tune::kMistStalkers - 1) / 2.f) * Tune::kMistSpacingYd;
            SpawnLook(PointAt(_frame, _frame.lineS, lateral), SPELL_MIST_LOOK);
        }
    }

    void OpenPools()
    {
        MechanicRef ref = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kPoolTickMs)));
        if (!ref.IsValid())
        {
            Log("pools-refused", "the registry refused the pool set");
            return;
        }
        ref.Damage(Tune::kPoolPct).TankDamage(Tune::kPoolPct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_ACID_POOL_HIT)
            .Within(_bounds).Color(BossMechanics::Color::Green).Tag(TAG_ACID_POOL);
        _pools = ref.Handle();
    }

    // ---- the cycle -------------------------------------------------------------------------------------------------

    // No Way Back's stack at each new cycle (heroic); the ceiling logged once.
    void UpdateCycle()
    {
        uint32 const cycle = CycleOf(_now);
        if (cycle == _cycle)
            return;
        _cycle = cycle;
        if (!_heroic)
            return;
        DungeonKit::AddStacks(me, SPELL_NO_WAY_BACK, 1, me, Tune::kNoWayBackCeilingSteps);
        Log("no-way-back", Acore::StringFormat("tag={} cycle={} factor={:.2f}", uint32(TAG_ADVANCE), _cycle,
            ThrowFactor(_cycle, true)));
        if (NoWayBackAtCeiling(_cycle) && !_nwbCeilingLogged)
        {
            _nwbCeilingLogged = true;
            Log("no-way-back-ceiling", Acore::StringFormat("cycle={} factor={:.2f} (RB-121: the technical ceiling)",
                _cycle, ThrowFactor(_cycle, true)));
        }
    }

    void UpdateBeats()
    {
        if (_galeActive || _bars.Busy(me) || _now < _retryAt)
            return;
        uint32 const at = BeatAtMs(_beatCycle, kBeats[_beat]);
        if (_now < at)
            return;
        bool fired = false;
        switch (kBeats[_beat])
        {
            case Beat::BreathFirst:
            case Beat::BreathSecond:
                fired = StartBreath(false);
                break;
            case Beat::TurnBack:
                fired = StartTurnBack(false);
                break;
            case Beat::Gale:
                fired = StartGale(false);
                break;
        }
        if (!fired)
        {
            _retryAt = _now + Tune::kBarRetryMs;
            return;
        }
        if (++_beat >= kBeats.size())
        {
            _beat = 0;
            ++_beatCycle;
        }
    }

    // ---- Acid Breath -----------------------------------------------------------------------------------------------

    bool StartBreath(bool forced)
    {
        Unit* tank = me->GetVictim();
        if (!tank)
            return false;
        Vec2 const bossAt = DungeonKit::PlaneOf(me);
        float const bossS = AlongS(_frame, bossAt);
        float const bearing = DoorBearing(_frame, bossS, Tune::kLaneLengthYd);
        float const tankLateral = Leftward(bossAt, bearing, DungeonKit::PlaneOf(tank));
        int const side = LaneSide(tankLateral, urand(0, 1) ? 1 : -1);
        if (_bars.Start(me, tank, kBreathBar) != DungeonKit::BarStart::Started)
            return false;
        _laneBearing = bearing;
        _laneStart = DungeonKit::Advance(PointAt(_frame, bossS), bearing + DungeonKit::kPi / 2.f,
            float(side) * Tune::kLaneOffsetYd);
        float const pct = Tune::kBreathPct(_heroic);
        MechanicRef ref = Mechanic::Line(me, OnFloor(_laneStart, _laneBearing), _laneBearing,
            Tune::kLaneLengthYd, Tune::kLaneWidthYd, Ms(Tune::kBreathCastMs));
        if (ref.IsValid())
        {
            std::weak_ptr<ResolveQueue> queue = _resolved;
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_ACID_BREATH_HIT).Weakened()
                .Within(_bounds).Color(BossMechanics::Color::Green).Tag(TAG_ACID_BREATH)
                .OnResolve([queue](BossMechanics::ResolveResult const& r)
                {
                    if (std::shared_ptr<ResolveQueue> q = queue.lock())
                        q->push_back({ uint32(TAG_ACID_BREATH), r.hits });
                });
            _breathLine = ref.Handle();
        }
        else
            Log("breath-refused", "the registry refused the lane");
        ++_breaths;
        _breathCycle = _cycle;
        if (_heroic)
            PlacePool();
        Log("acid-breath", Acore::StringFormat("tag={} side={} tank={} s={:.1f} pct={:.0f} forced={}",
            uint32(TAG_ACID_BREATH), side > 0 ? "left" : "right", tank->GetName(), bossS, pct, forced ? 1 : 0));
        return true;
    }

    // The lane's hits: each thrown 8 yd (x No Way Back), he advances 3 yd a hit, then the lane lingers.
    void OnBreathResolved(std::vector<ObjectGuid> const& hits)
    {
        float const yd = Tune::kBreathThrowYd * ThrowFactor(_breathCycle, _heroic);
        uint32 count = 0;
        for (ObjectGuid const& guid : hits)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, guid);
            if (!CountsAsPlayer(player))
                continue;
            ++count;
            Throw(player, yd, "breath");
        }
        _breathHits += count;
        float const pct = Tune::kLanePct(_heroic);
        MechanicRef ref = Mechanic::Line(me, OnFloor(_laneStart, _laneBearing), _laneBearing,
            Tune::kLaneLengthYd, Tune::kLaneWidthYd, Ms(0));
        if (ref.IsValid())
        {
            ref.Persistent(Ms(Tune::kLaneMs(_heroic)), Ms(Tune::kLaneTickMs)).Damage(pct).TankDamage(pct)
                .School(SPELL_SCHOOL_NATURE).Spell(SPELL_ACID_LANE_HIT).Within(_bounds)
                .Color(BossMechanics::Color::Green).Tag(TAG_ACID_LANE);
            ++_lanes;
        }
        Log("acid-breath-hit", Acore::StringFormat("hits={} throw={:.1f} lane_pct={:.0f} lane_ms={}", count, yd, pct,
            Tune::kLaneMs(_heroic)));
        if (count)
            Advance(BreathAdvanceYd(count), "breath");
    }

    // Heroic: the pool 10 yd behind the player farthest from him, landing with the breath.
    void PlacePool()
    {
        if (!_pools)
            return;
        Player* farthest = nullptr;
        float best = -1.f;
        for (Player* player : RunwayPlayers())
        {
            float const d = me->GetExactDist2d(player);
            if (d > best)
            {
                best = d;
                farthest = player;
            }
        }
        if (!farthest)
            return;
        Vec2 const spot = PoolSpot(_frame, Hall(), DungeonKit::PlaneOf(farthest));
        if (!Mechanic::ZoneSetAdd(me, _pools, OnFloor(spot), Tune::kPoolRadiusYd, Ms(Tune::kBreathCastMs)))
        {
            Log("pool-refused");
            return;
        }
        SpawnLook(spot, SPELL_ACID_POOL_LOOK);
        ++_poolsPlaced;
        Log("acid-pool", Acore::StringFormat("tag={} count={} behind={} at=({:.1f}, {:.1f})", uint32(TAG_ACID_POOL),
            _poolsPlaced, farthest->GetName(), spot.x, spot.y));
    }

    // ---- Turn Back -------------------------------------------------------------------------------------------------

    bool StartTurnBack(bool forced)
    {
        Unit* tank = me->GetVictim();
        if (!tank)
            return false;
        if (_bars.Start(me, tank, kTurnBackBar) != DungeonKit::BarStart::Started)
            return false;
        _turnBackTank = tank->GetGUID();
        _turnBackCycle = _cycle;
        Talk(TEXT_TURN_BACK_YELL);
        Talk(TEXT_TURN_BACK_EMOTE);
        MechanicRef ref = Mechanic::Stack(me, BossMechanics::Anchor(tank), Tune::kStackYd,
            Ms(Tune::kTurnBackCastMs));
        if (ref.IsValid())
            ref.Within(_bounds).Color(BossMechanics::Color::Green).Tag(TAG_TURN_BACK);
        else
            Log("turn-back-refused", "the registry refused the stack; the throw still lands");
        _turnBackStack = ref.IsValid() ? ref.Handle() : MechanicHandle{};
        Log("turn-back", Acore::StringFormat("tag={} tank={} forced={}", uint32(TAG_TURN_BACK), tank->GetName(),
            forced ? 1 : 0));
        return true;
    }

    // The landing: every player hit and thrown by its cluster count (counted before anyone moves).
    void TurnBackLands()
    {
        ++_turnBacks;
        std::vector<Player*> const players = RunwayPlayers();
        std::vector<Vec2> at;
        for (Player* player : players)
            at.push_back(DungeonKit::PlaneOf(player));
        std::vector<uint32> const counts = ClusterCounts(at);
        float const factor = ThrowFactor(_turnBackCycle, _heroic);
        float tankThrow = 0.f;
        bool tankSeen = false;
        uint32 alone = 0;
        std::string tally;
        for (std::size_t i = 0; i < players.size(); ++i)
        {
            Player* player = players[i];
            float const pct = TurnBackPct(counts[i], _heroic);
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, pct));
            me->CastCustomSpell(player, SPELL_TURN_BACK_HIT, &amount, nullptr, nullptr, true);
            float const thrown = Throw(player, TurnBackThrowYd(counts[i]) * factor, "turn-back");
            if (counts[i] == 1)
                ++alone;
            if (player->GetGUID() == _turnBackTank)
            {
                tankSeen = true;
                tankThrow = thrown;
            }
            tally += Acore::StringFormat("{}{}", tally.empty() ? "" : ",", counts[i]);
        }
        // A pet or a non-player tank: he advances as far as its cluster's throw would be.
        if (!tankSeen)
            if (Unit* tank = ObjectAccessor::GetUnit(*me, _turnBackTank))
            {
                uint32 near = 1;
                for (Vec2 const& p : at)
                    if (DungeonKit::Distance(p, DungeonKit::PlaneOf(tank)) <= Tune::kClusterYd)
                        ++near;
                tankThrow = TurnBackThrowYd(near) * factor;
            }
        _alone += alone;
        _turnBackStack = MechanicHandle{};
        Log("turn-back-land", Acore::StringFormat("clusters=[{}] alone={} alone_tag={} factor={:.2f} tank_throw={:.1f}",
            tally, alone, uint32(TAG_TURN_BACK_ALONE), factor, tankThrow));
        Advance(tankThrow, "turn-back");
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (!_engaged)
            return;
        if (!r.Landed())
        {
            Log("bar-not-landed", Acore::StringFormat("bar={} end={}", r.tag, uint32(r.end)));
            if (r.tag == TAG_TURN_BACK && _turnBackStack)
            {
                Mechanic::Cancel(me, _turnBackStack);
                _turnBackStack = MechanicHandle{};
            }
            if (r.tag == TAG_ACID_BREATH && _breathLine)
            {
                Mechanic::Cancel(me, _breathLine);
                _breathLine = MechanicHandle{};
            }
            return;
        }
        if (r.tag == TAG_TURN_BACK)
            TurnBackLands();
        // The breath's hits come from the registry's resolve (DrainResolves).
    }

    // ---- Gale ------------------------------------------------------------------------------------------------------

    bool StartGale(bool forced)
    {
        if (_galeActive || _bars.Busy(me))
            return false;
        _galeActive = true;
        _galeAt = _now;
        _gustsDone = 0;
        _galeCycle = _cycle;
        ++_gales;
        Talk(TEXT_GALE);
        me->CastSpell(me, SPELL_GALE, false);
        MechanicRef ref = Mechanic::Stack(me, BossMechanics::Anchor(me), Tune::kGaleStackYd,
            Ms(Tune::kGaleChannelMs));
        if (ref.IsValid())
        {
            ref.Within(_bounds).Color(BossMechanics::Color::Green).Tag(TAG_GALE);
            _galeStack = ref.Handle();
        }
        else
            Log("gale-refused", "the registry refused the stack; the gusts still blow");
        Log("gale", Acore::StringFormat("tag={} factor={:.2f} forced={}", uint32(TAG_GALE),
            ThrowFactor(_galeCycle, _heroic), forced ? 1 : 0));
        return true;
    }

    void UpdateGale()
    {
        if (!_galeActive)
            return;
        while (_gustsDone < Tune::kGustCount && _now >= _galeAt + _gustsDone * Tune::kGustGapMs)
            Gust();
        if (_now < _galeAt + Tune::kGaleChannelMs)
            return;
        _galeActive = false;
        _galeStack = MechanicHandle{};
        uint32 far = 0;
        for (Player* player : RunwayPlayers())
            if (me->GetExactDist2d(player) > Tune::kGaleFarYd)
                ++far;
        _galeFar += far;
        float const yd = GaleAdvanceYd(far);
        Log("gale-end", Acore::StringFormat("far={} far_tag={} advance={:.1f}", far, uint32(TAG_GALE_FAR), yd));
        Advance(yd, "gale");
    }

    void Gust()
    {
        ++_gustsDone;
        ++_gustsTotal;
        float const yd = Tune::kGustYd * ThrowFactor(_galeCycle, _heroic);
        uint32 hit = 0;
        for (Player* player : RunwayPlayers())
        {
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, Tune::kGustPct));
            me->CastCustomSpell(player, SPELL_GALE_GUST_HIT, &amount, nullptr, nullptr, true);
            Throw(player, yd, "gust");
            ++hit;
        }
        Log("gust", Acore::StringFormat("n={} hit={} throw={:.1f}", _gustsDone, hit, yd));
    }

    // ---- throws, the advance and Driven Out ------------------------------------------------------------------------

    // `yd` toward the door on the hall's floor, stopped short of a wall; a throw from the runway that lands past the
    // line is cast out (one from past it never is: GA-M1). The distance landed (0: none; GA-n1).
    float Throw(Player* player, float yd, char const* why)
    {
        Vec2 const at = DungeonKit::PlaneOf(player);
        if (!OnRunway(_frame, at))
            return 0.f;
        float const bearing = DoorBearing(_frame, AlongS(_frame, at), yd);
        float const d = ClampThrow(Hall(), at, bearing, yd);
        if (d < Tune::kMinThrowYd)
        {
            ++_throwsBlocked;
            return 0.f;
        }
        Vec2 const from = DungeonKit::Advance(at, bearing + DungeonKit::kPi, Tune::kThrowBehindYd);
        DungeonKit::EdgePushResult const r = ThrowFrom(player, from, d, Hall(), bearing);
        if (!r.pushed)
            return 0.f;
        ++_throws;
        Vec2 const landing{ r.landing.GetPositionX(), r.landing.GetPositionY() };
        if (CastOutDue(_frame, at, landing))
        {
            PendingCastOut c;
            c.player = player->GetGUID();
            c.at = _now + r.flightMs + Tune::kCastOutAfterLandMs;
            c.why = why;
            _castOutQueue.push_back(c);
        }
        return r.distance;
    }

    void UpdateCastOuts()
    {
        for (auto it = _castOutQueue.begin(); it != _castOutQueue.end();)
        {
            if (_now < it->at)
            {
                ++it;
                continue;
            }
            PendingCastOut const c = *it;
            it = _castOutQueue.erase(it);
            Player* player = ObjectAccessor::GetPlayer(*me, c.player);
            if (CountsAsPlayer(player) && player->GetMap() == me->GetMap())
                CastOut(player, c.why.c_str());
        }
    }

    void CastOut(Player* player, char const* why)
    {
        Point3 const dest = _frame.castOut;
        float const facing = DungeonKit::BearingTo(dest.XY(), PointAt(_frame, _frame.lineS));
        player->CastSpell(player, SPELL_DRIVEN_OUT_LOOK, true);
        player->NearTeleportTo(dest.x, dest.y, dest.z, facing);
        ++_castOuts;
        bool const heal = DrivenOutHeals(_heals, _heroic);
        if (heal)
        {
            int32 const amount = int32(me->CountPctFromMaxHealth(int32(Tune::kDrivenOutHealPct)));
            me->CastCustomSpell(me, SPELL_DRIVEN_OUT_HEAL, &amount, nullptr, nullptr, true);
            ++_heals;
        }
        else if (_heroic && !_healCeilingLogged)
        {
            _healCeilingLogged = true;
            Log("driven-out-ceiling", Acore::StringFormat("heals={} (RB-121: the technical ceiling)", _heals));
        }
        if (_now >= _yellAt)
        {
            _yellAt = _now + Tune::kDrivenOutYellGapMs;
            Talk(TEXT_DRIVEN_OUT, player);
        }
        Log("driven-out", Acore::StringFormat("tag={} player={} by={} to={} heal={} cast_outs={} heals={}",
            uint32(TAG_DRIVEN_OUT), player->GetName(), why, _frame.north ? "stair-b" : (PairDone() ? "pair" : "r2"),
            heal ? 1 : 0,
            _castOuts, _heals));
    }

    // He steps `yd` forward along the runway (never back, never past the line); the floor he leaves is lost.
    void Advance(float yd, char const* why)
    {
        float const from = _s;
        float const to = AdvanceTo(_s, yd, _frame.lineS);
        if (to <= from + 0.05f)
        {
            if (yd > 0.f)
                Log("advance-held", Acore::StringFormat("why={} yd={:.1f} s={:.1f} (at the line)", why, yd, _s));
            return;
        }
        _s = to;
        ++_advances;
        _advancedYd += to - from;
        Vec2 const p = PointAt(_frame, _s);
        _walking = true;
        _walkRelaunches = 0;
        me->GetMotionMaster()->MovePoint(kAdvancePointId, p.x, p.y, kDreamscytheSpot.z);
        LoseFloor();
        Log("advance", Acore::StringFormat("tag={} why={} yd={:.1f} s={:.1f} left={:.1f}", uint32(TAG_ADVANCE), why,
            to - from, _s, _frame.lineS - _s));
        if (!_lineLost && _s >= _frame.lineS - 0.05f)
        {
            _lineLost = true;
            Talk(TEXT_LINE_LOST);
            Log("line-lost", Acore::StringFormat("advances={}", _advances));
        }
    }

    // The lost floor, a strip a leg of the runway; a strip that grew is registered again and the old one is lifted as
    // the new one's warning ends.
    void LoseFloor()
    {
        std::array<LostStrip, 2> const strips = LostStrips(_frame, _s);
        for (std::size_t i = 0; i < strips.size(); ++i)
        {
            LostStrip const& strip = strips[i];
            if (strip.length <= _lostLength[i])
                continue;
            MechanicRef ref = Mechanic::Line(me, OnFloor(strip.start, strip.bearing), strip.bearing, strip.length,
                _frame.lostWidth, Ms(Tune::kWarnFloorMs));
            if (!ref.IsValid())
            {
                Log("lost-floor-refused");
                continue;
            }
            Bath(ref);
            if (_lostFloor[i])
                _retired.push_back({ _lostFloor[i], _now + Tune::kWarnFloorMs });
            _lostFloor[i] = ref.Handle();
            _lostLength[i] = strip.length;
            for (float d = Tune::kLookSpacingYd / 2.f + float(_lostLooks[i]) * Tune::kLookSpacingYd; d < strip.length;
                d += Tune::kLookSpacingYd)
            {
                SpawnLook(DungeonKit::Advance(strip.start, strip.bearing, d), SPELL_ACID_BATH_LOOK);
                ++_lostLooks[i];
            }
        }
    }

    void UpdateRetired()
    {
        for (auto it = _retired.begin(); it != _retired.end();)
        {
            if (_now < it->at)
            {
                ++it;
                continue;
            }
            Mechanic::Cancel(me, it->handle);
            it = _retired.erase(it);
        }
    }

    // F27: his victim out of melee on the door side for 4 s: he steps up (an advance like any other).
    void UpdateReach(uint32 diff)
    {
        Unit* victim = me->GetVictim();
        if (!victim || _walking || _galeActive || _bars.Busy(me) || me->IsWithinMeleeRange(victim))
        {
            _outOfReachMs = 0;
            return;
        }
        _outOfReachMs += diff;
        if (_outOfReachMs < Tune::kReachGraceMs)
            return;
        _outOfReachMs = 0;
        float const step = ReachStepYd(_s, AlongS(_frame, DungeonKit::PlaneOf(victim)));
        if (step <= 0.f)
            return;
        ++_reachSteps;
        Advance(step, "reach");
    }

    void DrainResolves()
    {
        if (_resolved->empty())
            return;
        ResolveQueue pending;
        pending.swap(*_resolved);
        for (Resolved const& r : pending)
            if (r.tag == TAG_ACID_BREATH)
            {
                _breathLine = MechanicHandle{};
                OnBreathResolved(r.hits);
            }
    }

    // ---- cleanup ---------------------------------------------------------------------------------------------------

    // RB-1: everything of the pull in one place: the bars, the bath and the lost floor, the lane, the stacks, the
    // pools, the stalkers (the bath, the mist, the pools), No Way Back, the Gale's channel, the queues, the walk, the
    // clocks and the counters.
    void Cleanup(char const* why)
    {
        bool const was = _engaged;
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        for (MechanicHandle const h : { _bath, _alcove, _lostFloor[0], _lostFloor[1], _breathLine, _turnBackStack,
            _galeStack, _pools })
            if (h)
                Mechanic::Cancel(me, h);
        for (Retired const& r : _retired)
            Mechanic::Cancel(me, r.handle);
        _bath = _alcove = _breathLine = _turnBackStack = _galeStack = _pools = MechanicHandle{};
        _lostFloor = {};
        _lostLength = {};
        _lostLooks = {};
        _retired.clear();
        _stalkers.DespawnAll(me);
        me->RemoveAurasDueToSpell(SPELL_NO_WAY_BACK);
        if (me->IsAlive() && me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        _resolved->clear();
        _castOutQueue.clear();
        _engaged = false;
        _galeActive = false;
        _walking = false;
        _lineLost = false;
        _nwbCeilingLogged = false;
        _healCeilingLogged = false;
        _s = 0.f;
        _now = 0;
        _cycle = 0;
        _beat = 0;
        _beatCycle = 0;
        _retryAt = 0;
        _breathCycle = 0;
        _turnBackCycle = 0;
        _galeCycle = 0;
        _galeAt = 0;
        _gustsDone = 0;
        _yellAt = 0;
        _outOfReachMs = 0;
        _walkRelaunches = 0;
        _breaths = 0;
        _breathHits = 0;
        _lanes = 0;
        _turnBacks = 0;
        _alone = 0;
        _gales = 0;
        _gustsTotal = 0;
        _galeFar = 0;
        _advances = 0;
        _advancedYd = 0.f;
        _reachSteps = 0;
        _throws = 0;
        _throwsBlocked = 0;
        _castOuts = 0;
        _heals = 0;
        _poolsPlaced = 0;
        if (was)
            DungeonKit::LogMechanic(kLogDungeon, kKey, "cleanup", why);
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    std::shared_ptr<ResolveQueue> _resolved;
    SunkenTempleShared::SummonSet _stalkers;    // the bath's, the mist's and the pools' stalkers
    Frame _frame;
    BossMechanics::SpotBounds _bounds;
    MechanicHandle _bath;
    MechanicHandle _alcove;                     // GA-m2: the west alcove's strip (north pulls)
    std::array<MechanicHandle, 2> _lostFloor;   // a strip a leg of the runway (LostStrips)
    std::array<float, 2> _lostLength{};
    std::array<uint32, 2> _lostLooks{};
    MechanicHandle _breathLine;
    MechanicHandle _turnBackStack;
    MechanicHandle _galeStack;
    MechanicHandle _pools;
    std::vector<Retired> _retired;              // old lost-floor strips, lifted as the new one goes live
    std::vector<PendingCastOut> _castOutQueue;
    ObjectGuid _turnBackTank;
    Vec2 _laneStart;
    float _laneBearing = 0.f;
    float _s = 0.f;                             // where he stands along the runway (committed by the last advance)
    float _advancedYd = 0.f;
    uint32 _now = 0;                            // ms since the pull: every timer of the fight
    uint32 _cycle = 0;
    std::size_t _beat = 0;
    uint32 _beatCycle = 0;
    uint32 _retryAt = 0;
    uint32 _breathCycle = 0;
    uint32 _turnBackCycle = 0;
    uint32 _galeCycle = 0;
    uint32 _galeAt = 0;
    uint32 _gustsDone = 0;
    uint32 _yellAt = 0;
    uint32 _outOfReachMs = 0;
    uint32 _walkRelaunches = 0;                 // GA-m1: the current walk sent again after a cast stopped it
    uint32 _breaths = 0;
    uint32 _breathHits = 0;
    uint32 _lanes = 0;
    uint32 _turnBacks = 0;
    uint32 _alone = 0;
    uint32 _gales = 0;
    uint32 _gustsTotal = 0;
    uint32 _galeFar = 0;
    uint32 _advances = 0;
    uint32 _reachSteps = 0;
    uint32 _throws = 0;
    uint32 _throwsBlocked = 0;
    uint32 _castOuts = 0;
    uint32 _heals = 0;
    uint32 _poolsPlaced = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _galeActive = false;
    bool _walking = false;
    bool _lineLost = false;
    bool _nwbCeilingLogged = false;
    bool _healCeilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk dreamscythe <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_dreamscythe_rework* DreamscytheAI(ChatHandler* handler)
    {
        Creature* boss = SunkenTempleTest::FindBoss(handler, Dreamscythe::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss_dreamscythe_rework::AIOf(boss);
        if (!ai)
            handler->SendErrorMessage("Dreamscythe does not run boss_dreamscythe_rework.");
        return ai;
    }

    boss_dreamscythe_rework* EngagedAI(ChatHandler* handler)
    {
        boss_dreamscythe_rework* ai = DreamscytheAI(handler);
        if (ai && !ai->Engaged())
        {
            handler->SendErrorMessage("Dreamscythe is not in combat: pull him first.");
            return nullptr;
        }
        return ai;
    }

    bool Report(ChatHandler* handler, boss_dreamscythe_rework* ai, bool fired, char const* what)
    {
        if (!fired)
        {
            handler->SendErrorMessage("dreamscythe {}: not fired (no victim, or a cast is on)", what);
            return false;
        }
        handler->PSendSysMessage("dreamscythe {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return SunkenTempleTest::ShowBossInfo(handler, Dreamscythe::kEntry, SLOT_DREAMSCYTHE);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_dreamscythe_rework* ai = DreamscytheAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("dreamscythe: {}", ai->DescribeState());
        return true;
    }

    bool HandleBreath(ChatHandler* handler)
    {
        boss_dreamscythe_rework* ai = EngagedAI(handler);
        return ai && Report(handler, ai, ai->TestBreath(), "acid breath");
    }

    bool HandleTurnBack(ChatHandler* handler)
    {
        boss_dreamscythe_rework* ai = EngagedAI(handler);
        return ai && Report(handler, ai, ai->TestTurnBack(), "turn back");
    }

    bool HandleGale(ChatHandler* handler)
    {
        boss_dreamscythe_rework* ai = EngagedAI(handler);
        return ai && Report(handler, ai, ai->TestGale(), "gale");
    }

    bool HandleAdvance(ChatHandler* handler, Optional<float> yd)
    {
        boss_dreamscythe_rework* ai = EngagedAI(handler);
        if (!ai)
            return false;
        ai->TestAdvance(yd.value_or(5.f));
        handler->PSendSysMessage("dreamscythe advance: {}", ai->DescribeState());
        return true;
    }

    bool HandleCastOut(ChatHandler* handler)
    {
        boss_dreamscythe_rework* ai = EngagedAI(handler);
        Player* player = handler->GetPlayer();
        if (!ai || !player)
            return false;
        ai->TestCastOut(player);
        handler->PSendSysMessage("dreamscythe cast out: {}", ai->DescribeState());
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,     SEC_GAMEMASTER, Console::No },
            { "state",    HandleState,    SEC_GAMEMASTER, Console::No },
            { "breath",   HandleBreath,   SEC_GAMEMASTER, Console::No },
            { "turnback", HandleTurnBack, SEC_GAMEMASTER, Console::No },
            { "gale",     HandleGale,     SEC_GAMEMASTER, Console::No },
            { "advance",  HandleAdvance,  SEC_GAMEMASTER, Console::No },
            { "castout",  HandleCastOut,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_dreamscythe_rework()
{
    RegisterDungeonReworkCreatureAI(boss_dreamscythe_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
