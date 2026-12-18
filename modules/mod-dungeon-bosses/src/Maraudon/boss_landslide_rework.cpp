/*
 * mod-dungeon-bosses, Maraudon D7: Landslide (12203), from the stub WP-S0 pre-wired (handoff section 3.2). Build spec
 * docs/dungeons/maraudon-rework.md (Landslide), handoff section 3.5 D7 digest; the pure half (ids, Tune, the lane
 * frame and the boulder paths, the slide's axes, the debris closes, the cells, Knock Away's slides, the Shardlings
 * per boulder, Compacted, the Trample choice, the beat) is LandslideLogic.h.
 *
 *   slot      SLOT_LANDSLIDE (4); ScriptName boss_landslide_rework (bound by
 *             source/npcs/maraudon/landslide.py)
 *   numbers   MaraudonRework::Health::kLandslide (section 3.6; HealthModifier::kLandslide)
 *   spells    kSpellsLandslide 222690-222704; creatures 302076 (Theradrim Shardling, npc_theradrim_shardling), 302077
 *             (Avalanche Boulder, npc_avalanche_boulder), 302078 (the dust stalker)
 *   notes     spawn 89018 (kLandslideSpawn); the lane frame is LandslideLogic.h's (the user's `.gps` corners)
 *
 * The fight (normal / heroic):
 *   Avalanche   every 15 s (first at 8 s): a 3 s bar facing the north wall with the emote, dust along the rolling
 *               lanes, a rock thrown to each lane's head. Three of five 14 yd lanes roll (the open pair 1+4, 2+4 or
 *               2+5): registry lanes from BM's LaneBuilder::Pattern on the fixed frame, each a projectile tracking its
 *               boulder (a stalker with the State 94179 body) that rolls its lane's floor at 15 yd/s once the bar
 *               lands, bounding over the rock where the floor does. 40% / 80% and a 2 s knockdown. Heroic From Every
 *               Wall: slide 1 north to south, slide 2 west to east (five 14.2 yd rows), every later slide both.
 *   Debris      each boulder breaks at its lane's end: 2 Shardlings (normal, 12 alive at most; heroic six a slide
 *               split across the boulders) that run at the nearest player, and Tremor (6% / 12% to everyone) at the
 *               slide's first break. Normal: 3 or more alive at a cast close one more lane (one open lane left).
 *               Heroic No Holes: every 2 alive close one, no cap, north to south first then west to east. The
 *               Shardlings that close a lane ride the slide (3 s, SV 12187); heroic they come out Compacted (x2 health
 *               and damage a ride; 5 stacks the logged ceiling).
 *   Trample     10 s after each Avalanche cast: the farthest player beyond 15 yd, an 8 yd line from him to them, a 2 s
 *               bar with the emote, 35% / 70% and Weakened, then the charge (the kit's LaneCharge, IGNORE_PATHFINDING
 *               cleared on every exit); Shardlings on the line are crushed as it lands. Nobody beyond 15 yd: a 10 yd
 *               circle round him, the same hit.
 *   Knock Away  as the Avalanche bar starts, every second slide (heroic every slide): 15% / 30% and a 25 yd throw
 *               on his target, no threat effect.
 *   Bots        the lanes are one lane set (the open lanes its freeLanes, the heroic cells its crossings); the
 *               Shardlings a kill order above him (the kit's KillOrderBook, the nearest to him first, cleave legal).
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock SmartAI rows of 12203 are dropped by the D7 rev and
 * replaced here; the StandStill pattern is boss_glutton_rework.cpp's, after boss_lurker_below.cpp).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFlex.h"
#include "DungeonKitKillOrder.h"
#include "DungeonKitLanes.h"
#include "LandslideLogic.h"
#include "Map.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using namespace Landslide;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using Landslide::kKey;

namespace
{
    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    enum LandslideTexts : uint8
    {
        EMOTE_AVALANCHE = 0,        // "%s tears at the wall. The cave begins to slide!"
        EMOTE_DEBRIS = 1,           // "%s drags the debris back into the slide!"
        EMOTE_TRAMPLE = 2,          // "%s lowers his head at $n!"
        EMOTE_EVERY_WALL = 3,       // heroic, the first double slide: "%s roars. Every wall is coming down!"
    };

    uint32 constexpr kLegPointId = 47101;           // a boulder leg's MoveCharge / MoveJump id

    // The bars (rule 86: the kit's latch). Neither is kickable (no kicks on him, section 3.5).
    constexpr DungeonKit::BarSpec kAvalancheBar{ .spell = SPELL_AVALANCHE_BAR, .tag = TAG_LANE, .name = "avalanche",
        .kickable = false };
    constexpr DungeonKit::BarSpec kTrampleBar{ .spell = SPELL_TRAMPLE_BAR, .tag = TAG_TRAMPLE, .name = "trample",
        .kickable = false };

    BossMechanics::Axis RegistryAxis(Landslide::Axis axis)
    {
        return axis == Landslide::Axis::Ns ? BossMechanics::Axis::X : BossMechanics::Axis::Y;
    }

    float FloorZ(WorldObject const* ref, FloorFilter const& filter, float x, float y)
    {
        if (std::optional<Position> const p = FloorAt(ref, filter, Vec2{ x, y }))
            return p->GetPositionZ();
        return Frame::kFloorZ;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Avalanche Boulder (302077): a stalker wearing the boulder body (State 94179); the boss hands it its lane's path and
// it rolls it leg by leg at 15 yd/s (MoveCharge; MoveJump on a bound leg). A leg that does not arrive within its time
// plus 1 s ends by a teleport. The boss reads Arrived() and breaks it.
// ---------------------------------------------------------------------------------------------------------------------

struct npc_avalanche_boulder : public ScriptedAI
{
    explicit npc_avalanche_boulder(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }

    void MoveInLineOfSight(Unit* /*who*/) override { }

    // Starts the roll down `path` (point 0 is where it stands).
    void Roll(Path const& path)
    {
        _path = path;
        _z.clear();
        FloorFilter const filter = FloorFilterFor(SLOT_LANDSLIDE, Frame::kFloorZ);
        for (PathPoint const& p : _path)
            _z.push_back(FloorZ(me, filter, p.x, p.y));
        _leg = 0;
        _arrived = false;
        _rolling = _path.size() > 1;
        if (_rolling)
            StartLeg();
        else
            _arrived = true;
    }

    bool Arrived() const { return _arrived; }
    bool Rolling() const { return _rolling; }

    void MovementInform(uint32 /*type*/, uint32 id) override
    {
        if (id == kLegPointId && _rolling)
            NextLeg();
    }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick
        if (!_rolling)
            return;
        if (_legLeftMs > diff)
        {
            _legLeftMs -= diff;
            return;
        }
        PathPoint const& to = _path[_leg + 1];
        me->NearTeleportTo(to.x, to.y, _z[_leg + 1], me->GetOrientation());
        ++_timeouts;
        NextLeg();
    }

    uint32 Timeouts() const { return _timeouts; }

private:
    void StartLeg()
    {
        PathPoint const& from = _path[_leg];
        PathPoint const& to = _path[_leg + 1];
        float const z = _z[_leg + 1];
        _legLeftMs = uint32(LegLength(from, to) / Tune::kBoulderSpeed * 1000.f) + Tune::kLegSlackMs;
        if (to.bound)
            me->GetMotionMaster()->MoveJump(to.x, to.y, z, Tune::kBoulderSpeed, Tune::kBoundSpeedZ, kLegPointId);
        else
            me->GetMotionMaster()->MoveCharge(to.x, to.y, z, Tune::kBoulderSpeed, kLegPointId);
    }

    void NextLeg()
    {
        ++_leg;
        if (_leg + 1 >= _path.size())
        {
            _rolling = false;
            _arrived = true;
            return;
        }
        StartLeg();
    }

    Path _path;
    std::vector<float> _z;
    std::size_t _leg = 0;
    uint32 _legLeftMs = 0;
    uint32 _timeouts = 0;
    bool _rolling = false;
    bool _arrived = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// Theradrim Shardling (302076): the Debris. Runs at the nearest player; its swing (the Strike copy) every 2 s is a
// percent of the reference row; riding a slide it stands 3 s (Roll Back In) and, heroic, comes out Compacted.
// ---------------------------------------------------------------------------------------------------------------------

struct npc_theradrim_shardling : public ScriptedAI
{
    explicit npc_theradrim_shardling(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        _heroic = IsHeroicMap(me);
        if (me->IsAlive() && !me->IsEngaged() && !_stacks)
            DungeonKit::Flex::SetHealth(me, Tune::kShardHealth(_heroic), true);
        _swingMs = 0;
    }

    // The boss's handover: the nearest player of the fight.
    void Begin(Unit* nearest)
    {
        DoZoneInCombat(me, 100.f);
        if (nearest)
        {
            me->AddThreat(nearest, 1000.f);
            AttackStart(nearest);
        }
    }

    // Heroic: one more ride. False at the ceiling (held, the caller logs it once).
    bool Compact()
    {
        bool const held = _stacks >= Tune::kCompactedCeiling;
        _stacks = CompactedStacks(_stacks + 1);
        DungeonKit::Flex::SetHealth(me, Tune::kShardHealth(_heroic) * CompactedMultiplier(_stacks));
        me->CastSpell(me, SPELL_COMPACTED, true);
        return !held;
    }

    uint32 Stacks() const { return _stacks; }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _swingMs += diff;
        if (me->HasUnitState(UNIT_STATE_STUNNED) || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (_swingMs < Tune::kShardSwingMs)
            return;
        Unit* victim = me->GetVictim();
        if (!victim || !me->IsWithinMeleeRange(victim))
            return;
        _swingMs = 0;
        me->CastCustomSpell(SPELL_STRIKE, SPELLVALUE_BASE_POINT0,
            int32(DungeonKit::RefFlatOn(me, victim, SwingPct(_heroic, _stacks))), victim, TRIGGERED_FULL_MASK);
    }

private:
    uint32 _swingMs = 0;
    uint32 _stacks = 0;
    bool _heroic = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// Landslide
// ---------------------------------------------------------------------------------------------------------------------

struct boss_landslide_rework : public BossAI
{
    explicit boss_landslide_rework(Creature* creature)
        : BossAI(creature, SLOT_LANDSLIDE), _arena(ArenaFor(SLOT_LANDSLIDE), LeashOptions(kKey)),
        _room(LandslideArena()), _bounds(FloorBounds(SLOT_LANDSLIDE)),
        _floor(FloorFilterFor(SLOT_LANDSLIDE, Frame::kFloorZ))
    {
    }

    enum class TestMechanic : uint8
    {
        Avalanche,
        Trample,
        Knock,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        _heroic = IsHeroicMap(me);
        _avalancheAt = Tune::kAvalancheFirstMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_LANDSLIDE;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Describe();
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("slides={} boulders={} shards={} "
            "killed={} crushed={} closed={} compacted={} tramples={} in-place={} knocks={} alive={} killer={}",
            _slide, _bouldersMade, _shardsMade, _shardsKilled, _crushed, _debrisClosed, _compactions, _tramples,
            _tramplesIn, _knocks, _shards.CountAlive(me), killer ? killer->GetName() : "none"));
        Cleanup();      // his death despawns the Shardlings (spec: Keep)
        BossAI::JustDied(killer);
    }

    void JustSummoned(Creature* summon) override
    {
        // The fight's units live in their own SummonSets only (Cleanup despawns them).
        switch (summon->GetEntry())
        {
            case NPC_THERADRIM_SHARDLING:
                _shards.Add(summon);
                _order.Add(summon->GetGUID());
                ++_shardsMade;
                return;
            case NPC_AVALANCHE_BOULDER:
                summon->SetReactState(REACT_PASSIVE);
                _boulderUnits.Add(summon);
                summon->CastSpell(summon, SPELL_BOULDER_BODY, true);
                return;
            case NPC_LANE_DUST:
                summon->SetReactState(REACT_PASSIVE);
                _dust.Add(summon);
                summon->CastSpell(summon, SPELL_LANE_DUST, true);
                return;
            default:
                BossAI::JustSummoned(summon);
                return;
        }
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        ObjectGuid const guid = summon->GetGUID();
        switch (summon->GetEntry())
        {
            case NPC_THERADRIM_SHARDLING:
                _shards.Remove(guid);
                _order.Remove(guid);
                return;
            case NPC_AVALANCHE_BOULDER:
                _boulderUnits.Remove(guid);
                return;
            case NPC_LANE_DUST:
                _dust.Remove(guid);
                return;
            default:
                BossAI::SummonedCreatureDespawn(summon);
                return;
        }
    }

    void SummonedCreatureDies(Creature* summon, Unit* /*killer*/) override
    {
        if (summon->GetEntry() != NPC_THERADRIM_SHARDLING)
            return;
        _order.Remove(summon->GetGUID());
        ++_shardsKilled;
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

    void MovementInform(uint32 type, uint32 id) override
    {
        BossAI::MovementInform(type, id);
        _charge.MovementInform(type, id);
    }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))       // rule 86: every tick, before any gate
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        UpdateBoulders();
        UpdateCharge(diff);
        _order.Update(me, diff);

        if (_fightMs >= _avalancheAt && !Busy())
        {
            if (StartAvalanche("timer"))
                _avalancheAt = NextBeat(_avalancheAt, _fightMs, Tune::kAvalancheEveryMs);
            else
                _avalancheAt = _fightMs + DungeonKit::BarLatch::RetryMs(kAvalancheBar);
        }
        if (_trampleAt && _fightMs >= *_trampleAt && !Busy())
        {
            _trampleAt.reset();
            StartTrample("timer");
        }

        if (Busy())
            return;
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest mara landslide`
    // ----------------------------------------------------------------------------------------------------------------
    bool HeroicNumbers() const { return _heroic; }

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged())
            return "Landslide is not in combat: pull him first (the slide and Trample read the fight's players).";
        if (Busy())
            return "he is busy (a bar or a charge): try again in a moment.";
        switch (mechanic)
        {
            case TestMechanic::Avalanche:
                return StartAvalanche("test") ? "" : "no Avalanche: the bar was refused.";
            case TestMechanic::Trample:
                return StartTrample("test") ? "" : "no Trample: no player, or no lane reaches.";
            case TestMechanic::Knock:
                return KnockAway("test") ? "" : "no Knock Away: he has no target.";
        }
        return "unknown mechanic.";
    }

    std::string TestState() const
    {
        uint32 maxStacks = 0;
        for (Creature* shard : _shards.Alive(me))
            if (auto* ai = shard->IsAIEnabled ? dynamic_cast<npc_theradrim_shardling*>(shard->AI()) : nullptr)
                maxStacks = std::max(maxStacks, ai->Stacks());
        return Acore::StringFormat("t={}s heroic={} slide={} rolling={} shards alive={} (made {} killed {} crushed {} "
            "max stacks {}) closed={} compacted={} tramples={} in-place={} knocks={} timeouts={} next avalanche={}s "
            "trample={}s order={}", _fightMs / 1000, _heroic ? 1 : 0, _slide, _boulders.size(), _shards.CountAlive(me),
            _shardsMade, _shardsKilled, _crushed, maxStacks, _debrisClosed, _compactions, _tramples, _tramplesIn,
            _knocks, _legTimeouts, _avalancheAt / 1000, _trampleAt ? int64(*_trampleAt / 1000) : -1,
            _order.Listed().size());
    }

private:
    struct Boulder
    {
        ObjectGuid guid;
        Landslide::Axis axis = Landslide::Axis::Ns;
        uint32 index = 0;               // the lane or row
        uint32 slide = 0;
        uint32 order = 0;               // its place among the slide's boulders (heroic Debris split)
        uint32 ofSlide = 0;             // the slide's boulder count
        MechanicHandle lane;
        bool launched = false;
    };

    struct PendingTrample
    {
        TrampleKind kind = TrampleKind::Line;
        MechanicHandle zone;            // the circle (in place); the line is the LaneCharge's
        DungeonKit::LanePlan plan;
    };

    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), detail);
    }

    bool Busy() const
    {
        return _bars.Busy(me) || _charge.Running() || _trample.has_value();
    }

    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(me))
                out.push_back(player);
        }
        return out;
    }

    // The fight's players on his cave's floor (rule 133).
    std::vector<Player*> RoomPlayers() const
    {
        std::vector<Player*> out;
        for (Player* p : FightPlayers())
            if (_room.Contains(DungeonKit::PlaneOf(p), p->GetPositionZ()))
                out.push_back(p);
        return out;
    }

    // The bots: the Shardlings a kill order above him (the nearest to him first, cleave legal). No interrupts, no
    // dispels; the lanes are a lane set the solver walks.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.ignores.emplace_back(uint32(NPC_AVALANCHE_BOULDER));
        d.ignores.emplace_back(uint32(NPC_LANE_DUST));
        Mechanic::Describe(me, std::move(d));

        DungeonKit::KillOrderSpec spec;
        spec.rule.top = Tune::kOrderTop;
        spec.rule.floor = Tune::kOrderFloor;
        spec.score = DungeonKit::KillOrderScore::NearOwner;
        spec.aoeOk = true;
        spec.periodMs = Tune::kOrderPeriodMs;
        spec.logDungeon = kLogDungeon;
        spec.logPrefix = kKey;
        _order.Configure(spec);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Knock Away
    // ----------------------------------------------------------------------------------------------------------------
    bool KnockAway(char const* why)
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return false;
        float const pct = Tune::kKnockPct(_heroic);
        me->CastCustomSpell(SPELL_KNOCK_AWAY, SPELLVALUE_BASE_POINT0, int32(DungeonKit::RefFlatOn(me, victim, pct)),
            victim, TRIGGERED_FULL_MASK);
        ++_knocks;
        Log("knock", Acore::StringFormat("why={} slide={} target={} pct={:.0f} tag={}", why, _slide,
            victim->GetName(), pct, uint32(TAG_TREMOR)));
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Avalanche
    // ----------------------------------------------------------------------------------------------------------------

    // A random open pair, minus `closes` of them (the debris).
    static std::vector<uint32> OpenLanes(uint32 closes)
    {
        auto const& pair = OpenPatterns()[urand(0, uint32(OpenPatterns().size()) - 1)];
        std::vector<uint32> open{ pair.first, pair.second };
        for (uint32 i = 0; i < closes && !open.empty(); ++i)
            open.erase(open.begin() + urand(0, uint32(open.size()) - 1));
        return open;
    }

    static std::vector<uint32> ClosedOf(std::vector<uint32> const& open)
    {
        std::vector<uint32> closed;
        for (uint32 i = 0; i < Frame::kLanes; ++i)
            if (std::find(open.begin(), open.end(), i) == open.end())
                closed.push_back(i);
        return closed;
    }

    static std::string Join(std::vector<uint32> const& v)
    {
        std::string s;
        for (uint32 i : v)
            s += (s.empty() ? "" : "+") + std::to_string(i + 1);
        return s.empty() ? "-" : s;
    }

    bool StartAvalanche(char const* why)
    {
        uint32 const slide = _slide + 1;
        SlideAxes const axes = AxesOf(slide, _heroic);
        if (_bars.Start(me, me, kAvalancheBar) != DungeonKit::BarStart::Started)
        {
            Log("avalanche-refused", Acore::StringFormat("why={} slide={}", why, slide));
            return false;
        }
        _slide = slide;
        // Knock Away once the bar is up (a refused bar knocks nobody, R-1-B n2); triggered, so the bar stays.
        bool const knock = KnockThisSlide(slide, _heroic);
        if (knock)
            KnockAway("slide");
        me->SetFacingTo(0.f);       // the north wall
        Talk(EMOTE_AVALANCHE);

        // The debris: the Shardlings alive at the cast close lanes; those ride the slide.
        std::vector<Creature*> const alive = _shards.Alive(me);
        uint32 const closes = DebrisCloses(uint32(alive.size()), _heroic);
        std::pair<uint32, uint32> const split = SplitCloses(closes, axes, 2, 2, _heroic);
        std::vector<uint32> const openNs = axes.ns ? OpenLanes(split.first) : std::vector<uint32>();
        std::vector<uint32> const openWe = axes.we ? OpenLanes(split.second) : std::vector<uint32>();
        _riders.clear();
        if (split.first + split.second > 0)
        {
            _debrisClosed += split.first + split.second;
            Talk(EMOTE_DEBRIS);
            for (Creature* shard : alive)
            {
                shard->CastSpell(shard, SPELL_ROLL_BACK_IN, true);
                _riders.push_back(shard->GetGUID());
            }
        }
        if (_heroic && axes.Double() && !_everyWallSaid)
        {
            Talk(EMOTE_EVERY_WALL);
            _everyWallSaid = true;
        }

        // The lanes: one lane set on the fixed frame, a Pattern per rolling axis.
        BossMechanics::RoomFrame frame;
        frame.origin = Position(Frame::kNorthX, Frame::kWestY, Frame::kFloorZ, 0.f);
        frame.angle = Frame::kAngle;
        frame.sizeX = Frame::kLengthNs;
        frame.sizeY = Frame::kWidthWe;
        BossMechanics::LaneBuilder lanes = Mechanic::RoomFrame(me, frame);
        std::vector<std::pair<Landslide::Axis, uint32>> rolling;
        Milliseconds const warn = Ms(Tune::kAvalancheCastMs);
        if (axes.ns)
        {
            BossMechanics::LanePattern p;
            p.count = Frame::kLanes;
            p.width = Frame::kLaneWidthYd;
            p.closed = ClosedOf(openNs);
            p.axis = BossMechanics::Axis::X;
            lanes.Pattern(p, warn);
            for (uint32 i : p.closed)
                rolling.emplace_back(Landslide::Axis::Ns, i);
        }
        if (axes.we)
        {
            BossMechanics::LanePattern p;
            p.count = Frame::kLanes;
            p.width = Frame::kRowWidthYd;
            p.closed = ClosedOf(openWe);
            p.axis = BossMechanics::Axis::Y;
            lanes.Pattern(p, warn);
            for (uint32 i : p.closed)
                rolling.emplace_back(Landslide::Axis::We, i);
        }
        float const pct = Tune::kBoulderPct(_heroic);
        lanes.Each([this, pct](MechanicRef& lane)
        {
            lane.Damage(pct).TankDamage(pct).Spell(SPELL_BOULDER_HIT).Rider(SPELL_KNOCKDOWN)
                .Projectile(Tune::kRegistrySpeed).ZTolerance(Tune::kLaneZToleranceYd).Within(_bounds);
        });

        // A boulder at each rolling lane's head, tracked by its lane; the rock and the dust as the look.
        uint32 order = 0;
        uint32 dust = 0;
        for (auto const& [axis, index] : rolling)
        {
            Path const& path = PathOf(axis, index);
            PathPoint const& head = path.front();
            Position const at(head.x, head.y, FloorZ(me, _floor, head.x, head.y),
                axis == Landslide::Axis::Ns ? Frame::kAngle : Frame::kAngle * 1.5f);
            Boulder b;
            b.axis = axis;
            b.index = index;
            b.slide = _slide;
            b.order = order++;
            b.ofSlide = uint32(rolling.size());
            b.lane = lanes.PatternLane(RegistryAxis(axis), index);
            if (Creature* unit = me->SummonCreature(NPC_AVALANCHE_BOULDER, at, TEMPSUMMON_MANUAL_DESPAWN))
            {
                b.guid = unit->GetGUID();
                me->CastSpell(unit, SPELL_ROCK_THROW, true);
                if (b.lane)
                {
                    MechanicRef ref(me->GetMap(), b.lane.id, false);
                    ref.Tag(axis == Landslide::Axis::Ns ? TAG_LANE : TAG_CROSS).ProjectileUnit(unit);
                }
            }
            else
                Log("boulder-refused", Acore::StringFormat("slide={} lane={}", _slide, index + 1));
            _boulders.push_back(b);
            ++_bouldersMade;
            for (PathPoint const& spot : DustSpots(path))
            {
                if (_dust.Size() >= Tune::kDustCeiling)
                {
                    if (!_dustCeilingLogged)
                        Log("dust-ceiling", Acore::StringFormat("standing={}", _dust.Size()));
                    _dustCeilingLogged = true;
                    break;
                }
                Position const p(spot.x, spot.y, FloorZ(me, _floor, spot.x, spot.y), 0.f);
                if (me->SummonCreature(NPC_LANE_DUST, p, TEMPSUMMON_TIMED_DESPAWN, Tune::kAvalancheCastMs + 500))
                    ++dust;
            }
        }
        _trampleAt = _fightMs + Tune::kTrampleAfterMs;
        _tremorSlide = 0;
        Log("avalanche", Acore::StringFormat("why={} slide={} axes={}{} open-ns={} open-we={} alive={} closes={} "
            "split={}/{} riders={} boulders={} dust={} knock={} cells={}", why, _slide, axes.ns ? "ns" : "",
            axes.we ? "we" : "", axes.ns ? Join(openNs) : "-", axes.we ? Join(openWe) : "-", alive.size(), closes,
            split.first, split.second, _riders.size(), rolling.size(), dust, knock ? 1 : 0,
            axes.Double() ? openNs.size() * openWe.size() : 0));
        return true;
    }

    // The bar landed: the boulders roll; heroic riders come out Compacted. Lost: the lanes and boulders go.
    void AvalancheEnded(bool landed)
    {
        if (!landed)
        {
            for (Boulder const& b : _boulders)
                if (!b.launched)
                {
                    if (b.lane)
                        Mechanic::Cancel(me, b.lane);
                    if (Creature* unit = ObjectAccessor::GetCreature(*me, b.guid))
                        unit->DespawnOrUnsummon();
                }
            _boulders.erase(std::remove_if(_boulders.begin(), _boulders.end(),
                [](Boulder const& b) { return !b.launched; }), _boulders.end());
            _riders.clear();
            _trampleAt.reset();
            Log("avalanche-lost", Acore::StringFormat("slide={}", _slide));
            return;
        }
        for (Boulder& b : _boulders)
        {
            if (b.launched)
                continue;
            b.launched = true;
            Creature* unit = ObjectAccessor::GetCreature(*me, b.guid);
            auto* ai = unit && unit->IsAIEnabled ? dynamic_cast<npc_avalanche_boulder*>(unit->AI()) : nullptr;
            if (ai)
                ai->Roll(PathOf(b.axis, b.index));
        }
        if (_heroic)
            for (ObjectGuid const& guid : _riders)
            {
                Creature* shard = ObjectAccessor::GetCreature(*me, guid);
                auto* ai = shard && shard->IsAlive() && shard->IsAIEnabled
                    ? dynamic_cast<npc_theradrim_shardling*>(shard->AI()) : nullptr;
                if (!ai)
                    continue;
                if (!ai->Compact() && !_compactCeilingLogged)
                {
                    Log("compacted-ceiling", Acore::StringFormat("stacks={} (rule 48)", ai->Stacks()));
                    _compactCeilingLogged = true;
                }
                ++_compactions;
            }
        _riders.clear();
    }

    // Each rolling boulder that reached its lane's end breaks: the Debris, Tremor at the slide's first break.
    void UpdateBoulders()
    {
        for (std::size_t i = _boulders.size(); i-- > 0;)
        {
            Boulder const b = _boulders[i];
            if (!b.launched)
                continue;
            Creature* unit = ObjectAccessor::GetCreature(*me, b.guid);
            auto* ai = unit && unit->IsAIEnabled ? dynamic_cast<npc_avalanche_boulder*>(unit->AI()) : nullptr;
            if (ai && !ai->Arrived())
                continue;
            _boulders.erase(_boulders.begin() + std::ptrdiff_t(i));
            if (ai)
                _legTimeouts += ai->Timeouts();
            Break(b, unit);
        }
    }

    void Break(Boulder const& b, Creature* unit)
    {
        if (b.lane)
            Mechanic::Cancel(me, b.lane);
        if (!unit)
            return;
        Position const at = unit->GetPosition();
        unit->RemoveAurasDueToSpell(SPELL_BOULDER_BODY);
        unit->CastSpell(unit, SPELL_BREAK, true);
        unit->DespawnOrUnsummon(Milliseconds(1500));

        uint32 const wanted = ShardsFor(b.order, b.ofSlide, _heroic);
        uint32 const made = ShardsAllowed(wanted, _shards.CountAlive(me), _heroic);
        if (made < wanted && !_shardCapLogged)
        {
            Log(_heroic ? "shard-ceiling" : "shard-cap", Acore::StringFormat("alive={} wanted={} made={}",
                _shards.CountAlive(me), wanted, made));
            _shardCapLogged = true;
        }
        std::vector<Player*> const players = RoomPlayers();
        for (uint32 k = 0; k < made; ++k)
        {
            float const off = (float(k) - float(made - 1) / 2.f) * 2.f;
            float const x = at.GetPositionX() + (b.axis == Landslide::Axis::We ? off : 0.f);
            float const y = at.GetPositionY() + (b.axis == Landslide::Axis::Ns ? off : 0.f);
            Position spot(x, y, at.GetPositionZ(), 0.f);
            if (std::optional<Position> const floor = FloorAt(me, _floor, Vec2{ x, y }))
                spot = *floor;
            Creature* shard = me->SummonCreature(NPC_THERADRIM_SHARDLING, spot, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 5000);
            if (!shard)
                continue;
            Player* nearest = nullptr;
            for (Player* p : players)
                if (!nearest || shard->GetExactDist2d(p) < shard->GetExactDist2d(nearest))
                    nearest = p;
            if (auto* ai = shard->IsAIEnabled ? dynamic_cast<npc_theradrim_shardling*>(shard->AI()) : nullptr)
                ai->Begin(nearest);
        }
        if (_tremorSlide != b.slide)
        {
            _tremorSlide = b.slide;
            Tremor();
        }
        Log("break", Acore::StringFormat("slide={} {}={} at=({:.1f}, {:.1f}) shards={}/{} alive={}", b.slide,
            b.axis == Landslide::Axis::Ns ? "lane" : "row", b.index + 1, at.GetPositionX(), at.GetPositionY(), made,
            wanted, _shards.CountAlive(me)));
    }

    void Tremor()
    {
        float const pct = Tune::kTremorPct(_heroic);
        uint32 hit = 0;
        for (Player* p : FightPlayers())
        {
            me->CastCustomSpell(SPELL_TREMOR, SPELLVALUE_BASE_POINT0, int32(DungeonKit::RefFlatOn(me, p, pct)), p,
                TRIGGERED_FULL_MASK);
            ++hit;
        }
        Log("tremor", Acore::StringFormat("slide={} pct={:.0f} players={} tag={}", _slide, pct, hit,
            uint32(TAG_TREMOR)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Trample
    // ----------------------------------------------------------------------------------------------------------------
    DungeonKit::LaneChargeSpec TrampleSpec() const
    {
        DungeonKit::LaneChargeSpec spec;
        float const pct = Tune::kTramplePct(_heroic);
        spec.strike.width = Tune::kTrampleWidthYd;
        spec.strike.overrun = 0.f;
        spec.strike.warn = Ms(Tune::kTrampleCastMs);
        spec.strike.pct = pct;
        spec.strike.tankPct = pct;
        spec.strike.school = SPELL_SCHOOL_NORMAL;
        spec.strike.spellId = SPELL_TRAMPLE_HIT;
        spec.strike.weakened = true;
        spec.strike.tag = TAG_TRAMPLE;
        spec.strike.zTolerance = Tune::kLaneZToleranceYd;
        spec.room = &_room;
        spec.rayYd = Tune::kTrampleRayYd;
        spec.speed = Tune::kTrampleSpeed;
        return spec;
    }

    // The walk's stand-still (boss_glutton_rework.cpp, after boss_lurker_below.cpp).
    void StandStill()
    {
        me->AttackStop();
        me->SetReactState(REACT_PASSIVE);
        me->SetTarget();
        me->GetMotionMaster()->Clear();
        me->StopMoving();
    }

    void Resume()
    {
        if (!me->IsAlive())
            return;
        me->SetReactState(REACT_AGGRESSIVE);
        me->resetAttackTimer();
        if (Unit* victim = me->SelectVictim())
            AttackStart(victim);
    }

    bool StartTrample(char const* why)
    {
        std::vector<Player*> players = RoomPlayers();
        if (players.empty())
            return false;
        std::sort(players.begin(), players.end(), [this](Player const* a, Player const* b)
        {
            return me->GetExactDist2d(a) > me->GetExactDist2d(b);
        });
        float const farthest = me->GetExactDist2d(players.front());
        float const pct = Tune::kTramplePct(_heroic);
        PendingTrample t;
        if (TrampleFor(farthest) == TrampleKind::Line)
        {
            std::vector<Unit*> cands;
            for (Player* p : players)
                if (me->GetExactDist2d(p) > Tune::kTrampleMinYd)
                    cands.push_back(p);
            DungeonKit::LaneChargeSpec const spec = TrampleSpec();
            bool reached = false;
            Unit* aim = _charge.PickAim(me, cands, spec, t.plan, &reached);
            if (aim && _charge.Mark(me, me, t.plan, spec))
            {
                StandStill();
                me->SetFacingTo(t.plan.bearing);
                if (_bars.Start(me, me, kTrampleBar) != DungeonKit::BarStart::Started)
                {
                    _charge.Stop(me);
                    Resume();
                    Log("trample-refused", "the bar");
                    return false;
                }
                t.kind = TrampleKind::Line;
                _trample = t;
                Talk(EMOTE_TRAMPLE, aim);
                ++_tramples;
                Log("trample", Acore::StringFormat("why={} aim={} dist={:.1f} lane={:.1f} reach={} clipped={} "
                    "pct={:.0f}", why, aim->GetName(), t.plan.aimDist, t.plan.length, reached ? 1 : 0,
                    t.plan.clipped ? 1 : 0, pct));
                return true;
            }
            Log("trample-no-lane", Acore::StringFormat("why={} farthest={:.1f}: in place", why, farthest));
        }

        // Nobody beyond 15 yd (or no lane reaches): the same hit in a 10 yd circle round him.
        if (_bars.Start(me, me, kTrampleBar) != DungeonKit::BarStart::Started)
        {
            Log("trample-refused", "the bar");
            return false;
        }
        MechanicRef ref = Mechanic::Circle(me, me->GetPosition(), Tune::kTrampleInYd, Ms(Tune::kTrampleCastMs));
        if (ref.IsValid())
        {
            ref.Damage(pct).TankDamage(pct).Spell(SPELL_TRAMPLE_HIT).Weakened().ZTolerance(Tune::kLaneZToleranceYd)
                .Within(_bounds).Tag(TAG_TRAMPLE_IN);
            t.zone = ref.Handle();
        }
        t.kind = TrampleKind::InPlace;
        _trample = t;
        ++_tramplesIn;
        Log("trample-in", Acore::StringFormat("why={} farthest={:.1f} pct={:.0f}", why, farthest, pct));
        return true;
    }

    // The Trample bar ended: the line crushes the Shardlings on it and he charges; lost, the shape goes.
    void TrampleEnded(bool landed)
    {
        if (!_trample)
            return;
        PendingTrample const t = *_trample;
        _trample.reset();
        if (!landed)
        {
            if (t.zone)
                Mechanic::Cancel(me, t.zone);
            if (t.kind == TrampleKind::Line)
                _charge.Stop(me);
            Resume();
            Log("trample-lost", "");
            return;
        }
        if (t.kind == TrampleKind::InPlace)
            return;
        Vec2 const a = t.plan.from;
        Vec2 const b = t.plan.end;
        uint32 crushed = 0;
        for (Creature* shard : _shards.Alive(me))
            if (DungeonKit::SegmentDistance(a, b, DungeonKit::PlaneOf(shard)) <= Tune::kTrampleWidthYd / 2.f)
            {
                Unit::Kill(me, shard, false);
                ++crushed;
            }
        _crushed += crushed;
        if (!_charge.Launch(me))
        {
            Log("trample-run-refused", "no plan");
            Resume();
            return;
        }
        me->CastSpell(me, SPELL_TRAMPLE_LOOK, true);
        if (crushed)
            Log("trample-crush", Acore::StringFormat("crushed={}", crushed));
    }

    void UpdateCharge(uint32 diff)
    {
        if (!_charge.Running())
            return;
        DungeonKit::ChargeStep const step = _charge.Update(me, diff);
        if (step == DungeonKit::ChargeStep::TimedOut)
            Log("trample-timeout", "finished by a teleport to the lane's end");
        if (step == DungeonKit::ChargeStep::Arrived || step == DungeonKit::ChargeStep::TimedOut)
            Resume();
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag == TAG_LANE)
            AvalancheEnded(r.Landed());
        else if (r.tag == TAG_TRAMPLE)
            TrampleEnded(r.Landed());
    }

    // RB-1: every aura, shape, unit and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        _charge.Stop(me);
        for (Boulder const& b : _boulders)
            if (b.lane)
                Mechanic::Cancel(me, b.lane);
        _boulders.clear();
        if (_trample && _trample->zone)
            Mechanic::Cancel(me, _trample->zone);
        _trample.reset();
        _order.Clear(me);
        _shards.DespawnAll(me);         // W15: the set is swapped out before the first despawn
        _boulderUnits.DespawnAll(me);
        _dust.DespawnAll(me);
        _riders.clear();
        if (me->IsAlive())
            me->SetReactState(REACT_AGGRESSIVE);
        _trampleAt.reset();
        _avalancheAt = 0;
        _slide = 0;
        _tremorSlide = 0;
        _bouldersMade = 0;
        _shardsMade = 0;
        _shardsKilled = 0;
        _crushed = 0;
        _debrisClosed = 0;
        _compactions = 0;
        _tramples = 0;
        _tramplesIn = 0;
        _knocks = 0;
        _legTimeouts = 0;
        _everyWallSaid = false;
        _shardCapLogged = false;
        _compactCeilingLogged = false;
        _dustCeilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena const _room;                  // his cave (the charge's clip, the floor filter)
    BossMechanics::SpotBounds const _bounds;        // FloorBounds(SLOT_LANDSLIDE): every shape's bot bounds
    FloorFilter const _floor;                       // rule 133: the boulder heads, the dust, the Debris
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    DungeonKit::LaneCharge _charge;                 // Trample's run
    DungeonKit::KillOrderBook _order;               // the Shardlings above him
    MaraudonShared::SummonSet _shards;              // W15
    MaraudonShared::SummonSet _boulderUnits;
    MaraudonShared::SummonSet _dust;
    std::vector<Boulder> _boulders;                 // made and not yet broken
    std::vector<ObjectGuid> _riders;                // the Shardlings riding the casting slide
    std::optional<PendingTrample> _trample;
    std::optional<uint64> _trampleAt;
    uint64 _fightMs = 0;                            // ms since the pull: every timer of the fight
    uint64 _avalancheAt = 0;
    uint32 _slide = 0;                              // slides cast this pull (1-based once one has)
    uint32 _tremorSlide = 0;                        // the last slide whose Tremor fired
    uint32 _bouldersMade = 0;
    uint32 _shardsMade = 0;
    uint32 _shardsKilled = 0;
    uint32 _crushed = 0;
    uint32 _debrisClosed = 0;
    uint32 _compactions = 0;
    uint32 _tramples = 0;
    uint32 _tramplesIn = 0;
    uint32 _knocks = 0;
    uint32 _legTimeouts = 0;
    bool _heroic = false;
    bool _everyWallSaid = false;
    bool _shardCapLogged = false;
    bool _compactCeilingLogged = false;
    bool _dustCeilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara landslide <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_landslide_rework* FindLandslideAI(ChatHandler* handler)
    {
        Creature* boss = MaraudonTest::FindBoss(handler, Landslide::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_landslide_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Landslide is not running boss_landslide_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_landslide_rework::TestMechanic mechanic, char const* what)
    {
        boss_landslide_rework* ai = FindLandslideAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Landslide: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Landslide::kEntry, SLOT_LANDSLIDE);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_landslide_rework* ai = FindLandslideAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Landslide: {}", ai->TestState());
        return true;
    }

    bool HandleAvalanche(ChatHandler* handler)
    {
        return Fire(handler, boss_landslide_rework::TestMechanic::Avalanche, "an Avalanche (the next slide)");
    }

    bool HandleTrample(ChatHandler* handler)
    {
        return Fire(handler, boss_landslide_rework::TestMechanic::Trample, "Trample");
    }

    bool HandleKnock(ChatHandler* handler)
    {
        return Fire(handler, boss_landslide_rework::TestMechanic::Knock, "Knock Away");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "avalanche", HandleAvalanche, SEC_GAMEMASTER, Console::No },
            { "trample",   HandleTrample,   SEC_GAMEMASTER, Console::No },
            { "knock",     HandleKnock,     SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_landslide_rework()
{
    RegisterDungeonReworkCreatureAI(boss_landslide_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_theradrim_shardling, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_avalanche_boulder, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
