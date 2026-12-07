/*
 * mod-dungeon-bosses, Uldaman D1: Revelosh (6910), the first boss of section 1, normal and heroic. Build spec:
 * docs/dungeons/uldaman-rework.md "## Revelosh" (RV1-RV8, Build spec 462), rulings 7, 10, 11 and 36; handoff section
 * 3.5 row D1, rules 1-47 and the kick and dispel table, sections 3.6, 3.8 (his hall), 3.9 rows 1-2, section 7 #9 A,
 * #10 A, #19 A, #24 A, #25 A, #26 (a) A, #27 A, section 10. Replaces SmartAI 6910 (Lightning Bolt 15801 and Chain
 * Lightning 16006, dropped by rev_skeleton_uldaman.sql; every spell is a new row in the slice, rule 16). Bound by
 * apps/dbc-tools source/npcs/uldaman/revelosh.py; numbers in ReveloshLogic.h, health in UldamanRework.h Health; the
 * texts and his held stave in rev_revelosh_uldaman.sql.
 *
 *   RV1        Wild Bolt: a 2.5 s cast at his target (not interruptible), every 3 to 4 s while nothing else is cast,
 *              its school rolled among Arcane, Fire, Frost and Nature and rerolled off a locked school (section 7 #9
 *              A); normal the stock 129 to 173, heroic 10% of the tank row.
 *   RV2-RV4    Wild Surge: a 3 s Physical bar (not interruptible) every 18 s (heroic 14 s) from 8 s; its colors are
 *              picked at the bar's start (never one twice in a row; two when Overcharged, heroic three), each with its
 *              emote and the Shaft's glow, and register then (L44): Blue a 7 yd Spread whose arcs the script strikes
 *              at the bar's end (every pair within 7 yd, Weakened per arc); Gold a 4 yd circle under every player
 *              (Weakened); Red a 10 yd circle on him (no Weakened) and 3% of his own health.
 *   RV5        Command the Shaft: a 3 s Shadow cast (the descriptor's interrupt) from 17 s (heroic 15 s), every 18 s
 *              (heroic 14 s). Kicked: Backfire, a frog for 6 s (no casting, no melee: the script pacifies him, rule
 *              8; +25% damage taken). Missed: Overcharged
 *              for the next surge (one at most); heroic also 25% Arcane to everyone at once.
 *   RV6, RV6b  The Grounded Shaft: every 40 s from 30 s on its own clock. He plants it 1.5 yd ahead, is thrown up to
 *              12 yd back (section 7 #26 (a): the open bearing nearest "away"), stunned 3 s by SetControlled (rule
 *              8), then walks back at half speed and pulls it out (12 s at most, then where he stands: RB-4). From the
 *              throw to the pull he is Empty-handed (passive, no casts or melee, +20% damage taken) and the surge and
 *              Command clock stands still. The Shaft arcs every 2 s to the nearest player within 10 yd, else to
 *              everyone, 10% / 15% Nature; a registry Soak (count 1) on it for the bots.
 *   RV7        Static (heroic): each arc's target gains a stack (10 s, +50% arc damage per stack); the Soak claims by
 *              the fewest stacks, capped at 3.
 *   RV8        Wild Sparks (heroic): one per color fired, at a floor point 5 to 12 yd from him after the surge, a 3 yd
 *              persistent circle drifting at random in his hall for the whole fight, 35% and Weakened a touch; no
 *              cap (ruling 36), a ceiling of 64 as a safety net (rule 44).
 *
 * Every firing logs one INFO line "uldaman-build revelosh <mechanic> ..."; `.dbtest uldaman revelosh <mechanic>`
 * fires one (surge, blue, gold, red, all, command, overcharge, shaft, bolt, spark) and `state` prints the clocks.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "MovementTypedefs.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ReveloshLogic.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace UldamanRework;
using namespace UldamanRevelosh;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char const* const kKey = "revelosh";

    // V (_visuals.py DISPLAY_FROG_4, the frog Zul'Farrak uses): the Backfire transform's display.
    uint32 constexpr kFrogDisplay = 6297;
    // The oldest transient handles (long resolved) are dropped past this; the sparks' and the Shaft's lasting shapes
    // are held apart and cancelled by name (the Lost Dwarves' cap, R-1-S1A n3).
    std::size_t constexpr kLiveHandleCap = 48;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    void LogRv(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    struct ColorKit
    {
        uint8 emote;
        uint32 glow;
        uint32 touch;
        uint8 school;
    };

    ColorKit KitOf(Color c)
    {
        switch (c)
        {
            case Color::Blue:
                return { EMOTE_SURGE_BLUE, SPELL_SHAFT_GLOW_BLUE, SPELL_SPARK_TOUCH_BLUE, SPELL_SCHOOL_NATURE };
            case Color::Gold:
                return { EMOTE_SURGE_GOLD, SPELL_SHAFT_GLOW_GOLD, SPELL_SPARK_TOUCH_GOLD, SPELL_SCHOOL_ARCANE };
            default:
                return { EMOTE_SURGE_RED, SPELL_SHAFT_GLOW_RED, SPELL_SPARK_TOUCH_RED, SPELL_SCHOOL_FIRE };
        }
    }

    std::string ColorsText(uint8 mask)
    {
        std::string out;
        for (uint32 i = 0; i < kColorCount; ++i)
            if (mask & (1u << i))
                out += (out.empty() ? "" : "+") + std::string(NameOf(static_cast<Color>(i)));
        return out.empty() ? std::string("-") : out;
    }

    std::string Until(uint32 at, uint32 now)
    {
        return at > now ? std::to_string(at - now) : std::string("0");
    }
}

// Revelosh 6910
struct boss_revelosh_rework : public BossAI
{
    explicit boss_revelosh_rework(Creature* creature)
        : BossAI(creature, BOSS_REVELOSH), _arena(ReveloshArena(), LeashOptions(kKey)), _room(ReveloshArena()),
        _bounds(ReveloshFloorBounds())
    {
    }

    void Reset() override
    {
        Cleanup("reset");
        _Reset();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _boltAt = urand(Tune::kBoltFirstMinMs, Tune::kBoltFirstMaxMs);
        _surgeAt = Tune::kSurgeFirstMs;
        _commandAt = Tune::kCommandFirstMs(_heroic);
        _shaftAt = Tune::kShaftFirstMs;

        Talk(SAY_AGGRO);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_REVELOSH;
        Mechanic::BeginEncounter(me, options);
        Describe();
        Mechanic::NoteNextCastIn(me, SPELL_COMMAND_THE_SHAFT, Ms(_commandAt));
        _arena.Engage(me);
        LogRv("engage", Acore::StringFormat("heroic={} who={}", _heroic ? 1 : 0, who ? who->GetName() : "-"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        LogRv("evade", Acore::StringFormat("reason={} surges={} shafts={} sparks={}", uint32(why), _surges, _shafts,
            _sparks.size()));
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        Talk(SAY_DEATH);
        LogRv("death", Acore::StringFormat("killer={} surges={} commands={} kicked={} overcharged={} shafts={} arcs={} "
            "sparks={}", killer ? killer->GetName() : "-", _surges, _commands, _kicked, _overcharges, _shafts, _arcs,
            _sparksMade));
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // His kit units (the Shaft, the sparks, the look stalkers) are tracked for the cleanup and kept passive: no zone
    // in combat (BossAI's default would put them in it).
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
        summon->SetReactState(REACT_PASSIVE);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (type == POINT_MOTION_TYPE && id == kPointShaft && _phase == ShaftPhase::Walking)
            _arrived = true;
        else if (type == EFFECT_MOTION_TYPE && id == kPointThrow && _phase == ShaftPhase::Throw)
            _landed = true;
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (!spell || !_engaged)
            return;
        if (spell->Id == SPELL_WILD_SURGE)
        {
            if (_surging)
                _surgeBarDone = true;   // the strike waits for the registry's 3 s (ResolveSurgeOnTime)
        }
        else if (spell->Id == SPELL_COMMAND_THE_SHAFT)
            CommandMissed();
    }

    // RV5: a kick (or anything else that broke the bar) on the Command is the Backfire. The surge bar cannot be
    // interrupted; if it fails anyway its markers go (rule 15).
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (!spell || !_engaged || !me->IsAlive())
            return;     // a death interrupts the bar before JustDied: no Backfire on the corpse
        if (spell->Id == SPELL_COMMAND_THE_SHAFT && _commanding)
        {
            _commanding = false;
            ++_kicked;
            StartBackfire();
        }
        else if (spell->Id == SPELL_WILD_SURGE && _surging)
        {
            LogRv("surge-failed", Acore::StringFormat("colors={}", ColorsText(_surgeColors)));
            EndSurge(false);
        }
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_SURGE:
                _surgeAt = _clock;
                break;
            case ACTION_TEST_SURGE_BLUE:
                ForceSurge(BitOf(Color::Blue));
                break;
            case ACTION_TEST_SURGE_GOLD:
                ForceSurge(BitOf(Color::Gold));
                break;
            case ACTION_TEST_SURGE_RED:
                ForceSurge(BitOf(Color::Red));
                break;
            case ACTION_TEST_SURGE_ALL:
                ForceSurge(kAllColors);
                break;
            case ACTION_TEST_COMMAND:
                _commandAt = _clock;
                break;
            case ACTION_TEST_OVERCHARGE:
                SetOvercharged("test");
                break;
            case ACTION_TEST_SHAFT:
                _shaftAt = _now;
                break;
            case ACTION_TEST_BOLT:
                _boltAt = _now;
                break;
            case ACTION_TEST_SPARK:
                for (uint32 i = 0; i < kColorCount; ++i)
                    SpawnSpark(static_cast<Color>(i));
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        switch (id)
        {
            case DATA_TEST_ENGAGED:
                return _engaged ? 1 : 0;
            case DATA_TEST_SURGES:
                return _surges;
            case DATA_TEST_COMMANDS:
                return _commands;
            case DATA_TEST_KICKED:
                return _kicked;
            case DATA_TEST_SHAFTS:
                return _shafts;
            case DATA_TEST_SPARKS:
                return uint32(_sparks.size());
            default:
                return 0;
        }
    }

    // `.dbtest uldaman revelosh state`.
    std::string DescribeState() const
    {
        return Acore::StringFormat("engaged={} heroic={} now={} clock={} | surge in {} command in {} shaft in {} bolt "
            "in {} | last={} overcharged={} frog={} shaft-phase={} | surges={} commands={} kicked={} shafts={} arcs={} "
            "sparks={} (made {})", _engaged ? 1 : 0, _heroic ? 1 : 0, _now, _clock, Until(_surgeAt, _clock),
            Until(_commandAt, _clock), Until(_shaftAt, _now), Until(_boltAt, _now), ColorsText(_lastColors),
            _overcharged ? 1 : 0, _frogUntil ? 1 : 0, uint32(_phase), _surges, _commands, _kicked, _shafts, _arcs,
            _sparks.size(), _sparksMade);
    }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        // The fight clock, the sparks and the Shaft move every tick, cast bar or not (L8).
        _now += diff;
        UpdateSparks(diff);
        if (_phase != ShaftPhase::None)
        {
            UpdateShaft();
            return;     // Empty-handed: no casts, no melee; the surge and Command clock stands still
        }
        _clock += diff;
        UpdateBackfire();
        ResolveSurgeOnTime();
        CheckBars();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (_frogUntil)
            return;     // RV5 Backfire: a frog casts nothing and does not bite (SP "pacify and silence")
        if (_surging)
        {
            DoMeleeAttackIfReady();     // the bar ended a moment before the registry's 3 s: the surge lands first
            return;
        }
        if (_now >= _shaftAt)
        {
            StartShaft();
            return;
        }
        if (_clock >= _surgeAt && StartSurge())
            return;
        if (_clock >= _commandAt && StartCommand())
            return;
        if (_now >= _boltAt)
            CastBolt();
        DoMeleeAttackIfReady();
    }

private:
    enum class ShaftPhase : uint8
    {
        None = 0,
        Throw = 1,
        Stunned = 2,
        Walking = 3,
    };

    struct Spark
    {
        ObjectGuid guid;
        Color color;
        MechanicHandle zone;
        uint32 legAt = 0;
    };

    // ---- picks ---------------------------------------------------------------------------------------------------

    // The players of the fight: alive, not GMs, in combat with him, in his hall (rule 5: a corpse runner the combat
    // pulse pulled in is never picked or struck).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player)
                && _room.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    static GuidSet GuidsOf(std::vector<Player*> const& players)
    {
        GuidSet out;
        for (Player* p : players)
            out.insert(p->GetGUID());
        return out;
    }

    // A floor point from `from` toward `bearing`, up to `yd`, stopped `wallMargin` short of a wall the engine's
    // collision probe meets (section 7 #26 (a)); `reached` is how far it got. Nullopt off his hall (rule 5) or off
    // the floor.
    std::optional<Position> ProbeFloor(WorldObject const* from, float bearing, float yd, float& reached,
        float wallMargin) const
    {
        reached = 0.f;
        float const x0 = from->GetPositionX();
        float const y0 = from->GetPositionY();
        float const z0 = from->GetPositionZ();
        float x = x0 + std::cos(bearing) * yd;
        float y = y0 + std::sin(bearing) * yd;
        float z = z0;
        from->GetMap()->CanReachPositionAndGetValidCoords(from, x, y, z, false, false);
        float dist = std::hypot(x - x0, y - y0);
        if (dist < yd - 0.5f)
            dist = std::max(0.f, dist - wallMargin);    // a wall stopped it: land short of it
        dist = std::min(dist, yd);
        x = x0 + std::cos(bearing) * dist;
        y = y0 + std::sin(bearing) * dist;
        z = from->GetMapHeight(x, y, z0 + 2.f);
        if (z <= INVALID_HEIGHT || std::fabs(z - z0) > 4.f)
            return std::nullopt;
        if (!_room.Contains({ x, y }, z))
            return std::nullopt;
        reached = dist;
        return Position(x, y, z, bearing);
    }

    // A random floor point between `minYd` and `maxYd` from `from`, in his hall.
    std::optional<Position> RandomFloorPoint(WorldObject const* from, float minYd, float maxYd) const
    {
        for (uint32 i = 0; i < Tune::kPointTries; ++i)
        {
            float reached = 0.f;
            std::optional<Position> p = ProbeFloor(from, frand(0.f, DungeonKit::kTwoPi), frand(minYd, maxYd),
                reached, 1.f);
            if (p && reached >= minYd)
                return p;
        }
        return std::nullopt;
    }

    // ---- RV1 Wild Bolt ---------------------------------------------------------------------------------------------

    void CastBolt()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return;
        uint32 locked = 0;
        for (uint32 mask : kBoltSchoolMasks)
            if (me->GetSpellHistory()->IsSchoolLocked(SpellSchoolMask(mask)))
                locked |= mask;
        std::optional<std::size_t> const pick = PickBoltSchool(locked, urand(0, 1000));
        if (!pick)
        {
            _boltAt = _now + Tune::kBoltRetryMs;
            return;
        }
        uint32 const amount = _heroic ? DungeonKit::RefFlatOn(me, victim, Tune::kBoltHeroicTankPct)
            : urand(Tune::kBoltNormalMin, Tune::kBoltNormalMax);
        CastSpellExtraArgs args;
        args.AddSpellBP0(int32(amount));
        SpellCastResult const result = me->CastSpell(victim, kBoltSpells[*pick], args);
        if (result != SPELL_CAST_OK)
        {
            _boltAt = _now + Tune::kBoltRetryMs;    // rule 15: a refused cast is retried
            return;
        }
        _boltAt = _now + urand(Tune::kBoltEveryMinMs, Tune::kBoltEveryMaxMs);
        LogRv("wild-bolt", Acore::StringFormat("school={} amount={} locked=0x{:x} target={}", kBoltSchoolNames[*pick],
            amount, locked, victim->GetName()));
    }

    // ---- RV2-RV4 Wild Surge ----------------------------------------------------------------------------------------

    void ForceSurge(uint8 colors)
    {
        _forcedColors = colors;
        _surgeAt = _clock;
    }

    bool StartSurge()
    {
        uint8 const colors = _forcedColors ? _forcedColors
            : PickSurgeColors(_lastColors, SurgeColorCount(_overcharged, _heroic), urand(0, 0xFFFF));
        SpellCastResult const result = me->CastSpell(me, SPELL_WILD_SURGE, false);
        if (result != SPELL_CAST_OK)
        {
            _surgeAt = _clock + Tune::kBarRetryMs;      // rule 15
            LogRv("surge-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        bool const wasOvercharged = _overcharged;
        _forcedColors = 0;
        if (_overcharged)
        {
            _overcharged = false;
            me->RemoveAurasDueToSpell(SPELL_OVERCHARGED);
        }
        _surgeAt = NextDue(_surgeAt, Tune::kSurgeEveryMs(_heroic), _clock);
        ++_surges;
        _surging = true;
        _surgeBarDone = false;
        _surgeColors = colors;
        _surgeStartedAt = _now;

        std::vector<Player*> const players = FightPlayers();
        for (uint32 i = 0; i < kColorCount; ++i)
        {
            if (!(colors & (1u << i)))
                continue;
            Color const color = static_cast<Color>(i);
            ColorKit const kit = KitOf(color);
            Talk(kit.emote);
            me->CastSpell(me, kit.glow, true);
            switch (color)
            {
                case Color::Blue:
                {
                    // The bots spread for the arcs meanwhile (no damage of its own: the script strikes the pairs).
                    MechanicRef ref = Mechanic::Spread(me, Tune::kBlueYd, Ms(Tune::kSurgeCastMs));
                    ref.Within(_bounds).Tag(TAG_BLUE);
                    TrackSurge(ref.Handle());
                    break;
                }
                case Color::Gold:
                {
                    float const pct = Tune::kGoldPct(_heroic);
                    for (Player* player : players)
                    {
                        Position const at = player->GetPosition();
                        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kGoldYd,
                            Ms(Tune::kSurgeCastMs));
                        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_ARCANE).Spell(SPELL_RUNE_FLOOR_HIT)
                            .Weakened().Within(_bounds).Tag(TAG_GOLD);
                        TrackSurge(ref.Handle());
                        if (TempSummon* rune = me->SummonCreature(NPC_WILD_SPARK, at, TEMPSUMMON_TIMED_DESPAWN,
                            Tune::kRuneLookMs))
                            rune->CastSpell(rune, SPELL_RUNE_FLOOR_LOOK, true);
                    }
                    break;
                }
                default:
                {
                    float const pct = Tune::kRedPct(_heroic);
                    MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kRedYd,
                        Ms(Tune::kSurgeCastMs));
                    ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_RECOIL_HIT)
                        .Within(_bounds).Tag(TAG_RED);
                    TrackSurge(ref.Handle());
                    break;
                }
            }
        }
        LogRv("surge", Acore::StringFormat("count={} colors={} overcharged={} players={} next_in={}", _surges,
            ColorsText(colors), wasOvercharged ? 1 : 0, players.size(), _surgeAt - _clock));
        return true;
    }

    // R-1-S1A m2: the surge strikes at the registry's 3 s, not at the bar's end (a cast-time slow stretches the bar,
    // while the Gold and Red zones and the bots' Spread end at 3 s). A bar still running, or one that already ended,
    // strikes; a bar gone with neither callback is CheckBars' (lost).
    void ResolveSurgeOnTime()
    {
        if (!_surging || _now < _surgeStartedAt + Tune::kSurgeCastMs)
            return;
        if (_surgeBarDone || me->FindCurrentSpellBySpellId(SPELL_WILD_SURGE))
            ResolveSurge();
    }

    // The 3 s are up: the Blue arcs, the Red self-hit, the heroic sparks. The Gold and Red zones resolve themselves.
    void ResolveSurge()
    {
        if (!_surging)
            return;
        uint8 const colors = _surgeColors;
        if (colors & BitOf(Color::Blue))
            StrikeArcs();
        if (colors & BitOf(Color::Red))
        {
            uint32 const self = std::min<uint32>(uint32(me->CountPctFromMaxHealth(Tune::kRedSelfPct)),
                me->GetHealth() > 1 ? me->GetHealth() - 1 : 0);
            if (self)
                me->ModifyHealth(-int32(self));
            LogRv("recoil-self", Acore::StringFormat("damage={}", self));
        }
        if (_heroic)
            for (uint32 i = 0; i < kColorCount; ++i)
                if (colors & (1u << i))
                    SpawnSpark(static_cast<Color>(i));
        EndSurge(true);
    }

    // RV2: an arc between every two players within 7 yd of each other, to both, Weakened per arc.
    void StrikeArcs()
    {
        std::vector<Player*> const players = FightPlayers();
        std::vector<Vec2> points;
        points.reserve(players.size());
        for (Player* p : players)
            points.push_back(DungeonKit::PlaneOf(p));
        auto const pairs = ArcPairs(points, Tune::kBlueYd);
        float const pct = Tune::kBluePct(_heroic);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_ARC_LATTICE_HIT;
        spec.weakened = true;       // SP RV2 Penalty: Weakened per arc
        spec.tag = TAG_BLUE;
        std::string names;
        for (auto const& [a, b] : pairs)
        {
            Player* pa = players[a];
            Player* pb = players[b];
            Track(DungeonKit::RegistryHit(me, GuidSet{ pa->GetGUID() }, spec));
            Track(DungeonKit::RegistryHit(me, GuidSet{ pb->GetGUID() }, spec));
            if (TempSummon* beam = me->SummonCreature(NPC_WILD_SPARK, pa->GetPosition(), TEMPSUMMON_TIMED_DESPAWN,
                Tune::kArcBeamMs))
                beam->CastSpell(pb, SPELL_ARC_LATTICE_BEAM, true);
            names += Acore::StringFormat(" {}-{}", pa->GetName(), pb->GetName());
        }
        LogRv("arc-lattice", Acore::StringFormat("arcs={} pct={:.1f}:{}", pairs.size(), pct, names));
    }

    void EndSurge(bool landed)
    {
        for (uint32 i = 0; i < kColorCount; ++i)
            me->RemoveAurasDueToSpell(KitOf(static_cast<Color>(i)).glow);
        if (!landed)
            for (MechanicHandle const& h : _surgeHandles)
                Mechanic::Cancel(me, h);
        _surgeHandles.clear();
        if (landed)
            _lastColors = _surgeColors;
        _surging = false;
        _surgeBarDone = false;
        _surgeColors = 0;
    }

    void TrackSurge(MechanicHandle handle)
    {
        if (!handle)
            return;
        _surgeHandles.push_back(handle);
        Track(handle);
    }

    // A bar gone with neither callback (LESSONS A.2 #5): its markers go, nothing lands.
    void CheckBars()
    {
        if (_surging && !me->FindCurrentSpellBySpellId(SPELL_WILD_SURGE)
            && _now >= _surgeStartedAt + Tune::kSurgeCastMs + Tune::kSurgeLostGraceMs)
        {
            LogRv("surge-lost", Acore::StringFormat("colors={}", ColorsText(_surgeColors)));
            EndSurge(false);
        }
        if (_commanding && !me->FindCurrentSpellBySpellId(SPELL_COMMAND_THE_SHAFT)
            && _now >= _commandStartedAt + Tune::kCommandCastMs + Tune::kSurgeLostGraceMs)
        {
            LogRv("command-lost");
            _commanding = false;
        }
    }

    // ---- RV5 Command the Shaft -------------------------------------------------------------------------------------

    bool StartCommand()
    {
        SpellCastResult const result = me->CastSpell(me, SPELL_COMMAND_THE_SHAFT, false);
        if (result != SPELL_CAST_OK)
        {
            _commandAt = _clock + Tune::kBarRetryMs;    // a Shadow lockout or a silence: again in a second (rule 15)
            LogRv("command-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _commandAt = NextDue(_commandAt, Tune::kCommandEveryMs(_heroic), _clock);
        ++_commands;
        _commanding = true;
        _commandStartedAt = _now;
        Talk(EMOTE_COMMAND);
        Mechanic::NoteNextCastIn(me, SPELL_COMMAND_THE_SHAFT, Ms(_commandAt - _clock));
        LogRv("command", Acore::StringFormat("count={} next_in={}", _commands, _commandAt - _clock));
        return true;
    }

    void CommandMissed()
    {
        if (!_commanding)
            return;
        _commanding = false;
        SetOvercharged("missed");
    }

    void SetOvercharged(char const* why)
    {
        bool const already = _overcharged;
        _overcharged = true;
        ++_overcharges;
        if (!already)
            me->CastSpell(me, SPELL_OVERCHARGED, true);
        Talk(EMOTE_OVERCHARGED);
        uint32 pulsed = 0;
        if (_heroic)
        {
            // Heroic: 25% Arcane to everyone at once (unavoidable; the penalty of a missed kick).
            std::vector<Player*> const players = FightPlayers();
            DungeonKit::RegistryHitSpec spec;
            spec.pct = Tune::kOverchargedPulsePct;
            spec.tankPct = Tune::kOverchargedPulsePct;
            spec.school = SPELL_SCHOOL_ARCANE;
            spec.spellId = SPELL_OVERCHARGED_PULSE;
            spec.weakened = false;
            spec.tag = TAG_OVERCHARGED_PULSE;
            Track(DungeonKit::RegistryHit(me, GuidsOf(players), spec));
            pulsed = uint32(players.size());
        }
        LogRv("overcharged", Acore::StringFormat("why={} already={} pulse={}", why, already ? 1 : 0, pulsed));
    }

    void StartBackfire()
    {
        me->SetDisplayId(kFrogDisplay, Tune::kFrogDisplayScale);
        me->CastSpell(me, SPELL_BACKFIRE, true);
        me->CastSpell(me, SPELL_BACKLASH_LOOK, true);
        Talk(SAY_BACKFIRE);
        _frogUntil = _now + Tune::kBackfireMs;
        LogRv("backfire", Acore::StringFormat("kicked={} until={}", _kicked, _frogUntil));
    }

    void UpdateBackfire()
    {
        if (_frogUntil && _now >= _frogUntil)
            EndBackfire();
    }

    void EndBackfire()
    {
        if (!_frogUntil)
            return;
        _frogUntil = 0;
        me->RemoveAurasDueToSpell(SPELL_BACKFIRE);
        me->RestoreDisplayId();
    }

    // ---- RV6 the Grounded Shaft ------------------------------------------------------------------------------------

    void StartShaft()
    {
        _shaftAt = NextDue(_shaftAt, Tune::kShaftEveryMs, _now);
        float const facing = me->GetOrientation();
        float reached = 0.f;
        Position plant = me->GetPosition();
        if (std::optional<Position> p = ProbeFloor(me, facing, Tune::kShaftPlantAheadYd, reached, 0.f))
            plant = *p;
        TempSummon* shaft = me->SummonCreature(NPC_GROUNDED_SHAFT, plant, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kShaftDespawnMs);
        if (!shaft)
        {
            LogRv("shaft-refused", "the Grounded Shaft did not summon");
            return;
        }
        ++_shafts;
        shaft->CastSpell(shaft, SPELL_SHAFT_GLOW_BLUE, true);
        _shaft = shaft->GetGUID();
        _shaftPos = plant;

        Talk(SAY_SHAFT);
        Talk(EMOTE_SHAFT);
        me->CastSpell(me, SPELL_BACKLASH_LOOK, true);
        me->CastSpell(me, SPELL_EMPTY_HANDED, true);
        me->SetReactState(REACT_PASSIVE);
        me->AttackStop();
        me->SetCombatMovement(false);
        me->StopMoving();
        me->GetMotionMaster()->Clear();

        // The bots' Soak on the Shaft: one body, heroic the fewest Static stacks first (capped at 3).
        MechanicRef ref = Mechanic::Soak(me, BossMechanics::Anchor(shaft), Tune::kShaftSoakYd, 1,
            Ms(Tune::kShaftArcEveryMs));
        ref.Persistent(Ms(Tune::kShaftMaxMs - Tune::kShaftArcEveryMs), Ms(Tune::kShaftArcEveryMs)).Within(_bounds)
            .Tag(TAG_SHAFT);
        if (_heroic)
        {
            BossMechanics::Ordering fewest;
            fewest.auraSpell = SPELL_STATIC;
            fewest.ascending = true;
            fewest.capStacks = Tune::kStaticClaimCap;
            ref.Order(fewest);
        }
        _shaftSoak = ref.Handle();     // lasting: cancelled by name (PullOut, Cleanup), not through _live
        _arcAt = _now + Tune::kShaftArcEveryMs;

        // Section 7 #26 (a): the open bearing nearest "away from the Shaft" (behind him), up to 12 yd.
        float const away = std::fmod(facing + DungeonKit::kPi, DungeonKit::kTwoPi);
        std::vector<ThrowCandidate> candidates;
        std::vector<Position> landings;
        for (uint32 i = 0; i < Tune::kThrowBearings; ++i)
        {
            float const bearing = DungeonKit::kTwoPi * float(i) / float(Tune::kThrowBearings);
            float reach = 0.f;
            std::optional<Position> p = ProbeFloor(me, bearing, Tune::kThrowYd, reach, Tune::kThrowWallMarginYd);
            candidates.push_back({ bearing, p ? reach : 0.f });
            landings.push_back(p ? *p : me->GetPosition());
        }
        std::optional<std::size_t> const pick = PickThrow(away, candidates, Tune::kThrowYd, Tune::kThrowMinYd);
        _phaseAt = _now;
        _landed = false;
        _arrived = false;
        if (pick)
        {
            _phase = ShaftPhase::Throw;
            Position const& land = landings[*pick];
            float const dist = me->GetExactDist2d(land.GetPositionX(), land.GetPositionY());
            float const speedZ = std::max(Tune::kThrowMinSpeedZ,
                float(dist / Tune::kThrowSpeedXY * 0.5 * Movement::gravity));
            me->GetMotionMaster()->MoveJump(land.GetPositionX(), land.GetPositionY(), land.GetPositionZ(),
                Tune::kThrowSpeedXY, speedZ, kPointThrow);
            LogRv("shaft", Acore::StringFormat("count={} plant=({:.1f},{:.1f}) throw={:.1f} bearing={:.0f} away={:.0f} "
                "next_in={}", _shafts, plant.GetPositionX(), plant.GetPositionY(), dist,
                candidates[*pick].bearing * 180.f / DungeonKit::kPi, away * 180.f / DungeonKit::kPi, _shaftAt - _now));
        }
        else
        {
            StartStun();
            LogRv("shaft", Acore::StringFormat("count={} plant=({:.1f},{:.1f}) throw=none (no floor behind him) "
                "next_in={}", _shafts, plant.GetPositionX(), plant.GetPositionY(), _shaftAt - _now));
        }
    }

    void StartStun()
    {
        _phase = ShaftPhase::Stunned;
        _phaseAt = _now;
        me->StopMoving();
        me->SetControlled(true, UNIT_STATE_STUNNED);    // rule 8: scripted through his stun immunity
        me->CastSpell(me, SPELL_SHAFT_STUN, true);
    }

    void UpdateShaft()
    {
        Creature* shaft = _shaft.IsEmpty() ? nullptr : me->GetMap()->GetCreature(_shaft);
        if (!shaft || !shaft->IsAlive())
        {
            PullOut("shaft-gone");
            return;
        }
        if (_now >= _arcAt)
        {
            _arcAt += Tune::kShaftArcEveryMs;
            ShaftArc(shaft);
        }
        switch (_phase)
        {
            case ShaftPhase::Throw:
                if (_landed || _now >= _phaseAt + Tune::kThrowLandMs)
                    StartStun();
                break;
            case ShaftPhase::Stunned:
                if (_now >= _phaseAt + Tune::kStunMs)
                {
                    me->SetControlled(false, UNIT_STATE_STUNNED);
                    me->RemoveAurasDueToSpell(SPELL_SHAFT_STUN);
                    _phase = ShaftPhase::Walking;
                    _phaseAt = _now;
                    _arrived = false;
                    WalkBack();
                }
                break;
            case ShaftPhase::Walking:
                if (_arrived || me->GetExactDist2d(&_shaftPos) <= Tune::kPullOutYd)
                    PullOut("arrived");
                else if (_now >= _phaseAt + Tune::kWalkBackMaxMs)
                    PullOut("deadline");    // RB-4: a walk that does not arrive ends where he stands
                else if (me->movespline->Finalized())
                    WalkBack();     // something stopped the walk: on again
                break;
            default:
                break;
        }
    }

    void WalkBack()
    {
        me->GetMotionMaster()->MovePoint(kPointShaft, _shaftPos, FORCED_MOVEMENT_WALK, Tune::kWalkBackSpeed, true);
    }

    // RV6: the arc of a 2 s beat: the nearest player within 10 yd of the Shaft, else everyone. Heroic: the target's
    // Static raises it 50% a stack, then the arc adds one.
    void ShaftArc(Creature* shaft)
    {
        std::vector<Player*> const players = FightPlayers();
        if (players.empty())
            return;
        std::vector<Vec2> points;
        points.reserve(players.size());
        for (Player* p : players)
            points.push_back(DungeonKit::PlaneOf(p));
        Vec2 const at = DungeonKit::PlaneOf(shaft);
        std::vector<std::size_t> const targets = ShaftArcTargets(at, points, Tune::kShaftSoakYd);
        bool const soaked = targets.size() == 1 && DungeonKit::Distance(at, points[targets.front()])
            <= Tune::kShaftSoakYd;
        float const base = Tune::kShaftArcPct(_heroic);
        std::string names;
        for (std::size_t i : targets)
        {
            Player* target = players[i];
            uint32 const stacks = _heroic ? DungeonKit::Stacks(target, SPELL_STATIC, me->GetGUID()) : 0;
            float const pct = ShaftArcPct(base, stacks);
            DungeonKit::RegistryHitSpec spec;
            spec.pct = pct;
            spec.tankPct = pct;
            spec.school = SPELL_SCHOOL_NATURE;
            spec.spellId = SPELL_SHAFT_ARC_HIT;
            spec.weakened = false;      // a soak; unsoaked is a group failure capped by the walk (SP RV6)
            spec.tag = TAG_SHAFT;
            Track(DungeonKit::RegistryHit(me, GuidSet{ target->GetGUID() }, spec));
            if (_heroic)
                DungeonKit::AddStacks(target, SPELL_STATIC, 1, me, Tune::kStaticStackLimit);
            shaft->CastSpell(target, SPELL_SHAFT_ARC_LOOK, true);
            names += Acore::StringFormat(" {}:{:.1f}", target->GetName(), pct);
        }
        ++_arcs;
        LogRv("shaft-arc", Acore::StringFormat("soaked={} base={:.1f}:{}", soaked ? 1 : 0, base, names));
    }

    void PullOut(char const* why)
    {
        if (Creature* shaft = _shaft.IsEmpty() ? nullptr : me->GetMap()->GetCreature(_shaft))
            shaft->DespawnOrUnsummon();
        _shaft.Clear();
        if (_shaftSoak)
            Mechanic::Cancel(me, _shaftSoak);
        _shaftSoak = {};
        if (_phase == ShaftPhase::Stunned)
            me->SetControlled(false, UNIT_STATE_STUNNED);
        me->RemoveAurasDueToSpell(SPELL_SHAFT_STUN);
        me->RemoveAurasDueToSpell(SPELL_EMPTY_HANDED);
        uint32 const phaseMs = _now - _phaseAt;
        ShaftPhase const was = _phase;
        _phase = ShaftPhase::None;
        _landed = false;
        _arrived = false;
        me->GetMotionMaster()->Clear();
        me->SetCombatMovement(true);
        me->SetReactState(REACT_AGGRESSIVE);
        if (Unit* victim = me->SelectVictim())
            AttackStart(victim);
        _boltAt = std::max(_boltAt, _now + Tune::kBoltFirstMaxMs);
        // The Command's clock stood still while the Shaft was in the floor: the bots' hint again (R-1-S1A n2).
        Mechanic::NoteNextCastIn(me, SPELL_COMMAND_THE_SHAFT, Ms(_commandAt > _clock ? _commandAt - _clock : 0));
        LogRv("shaft-pulled", Acore::StringFormat("why={} phase={} phase_ms={} arcs={}", why, uint32(was), phaseMs,
            _arcs));
    }

    // ---- RV8 Wild Sparks (heroic) ----------------------------------------------------------------------------------

    void SpawnSpark(Color color)
    {
        if (!SparkCanSpawn(uint32(_sparks.size())))
        {
            if (!_ceilingLogged)
                LogRv("spark-ceiling", Acore::StringFormat("live={} (rule 44: a safety net, not a design cap)",
                    _sparks.size()));
            _ceilingLogged = true;
            return;
        }
        std::optional<Position> at = RandomFloorPoint(me, Tune::kSparkSpawnMinYd, Tune::kSparkSpawnMaxYd);
        bool const underHim = !at;
        if (!at)
            at = me->GetPosition();     // no floor found around him: under him (logged)
        TempSummon* spark = me->SummonCreature(NPC_WILD_SPARK, *at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!spark)
            return;
        ColorKit const kit = KitOf(color);
        spark->CastSpell(spark, kit.glow, true);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(spark), Tune::kSparkYd, Ms(Tune::kSparkWarnMs));
        ref.Persistent(Ms(Tune::kSparkLifeMs), Ms(Tune::kSparkTickMs)).Damage(Tune::kSparkPct)
            .TankDamage(Tune::kSparkPct).School(kit.school).Spell(kit.touch).Weakened().Within(_bounds)
            .Tag(TAG_SPARK);
        Spark s{ spark->GetGUID(), color, ref.Handle(), _now + Tune::kSparkWarnMs };
        _sparks.push_back(s);   // its lasting zone is cancelled by name (UpdateSparks, Cleanup), not through _live
        ++_sparksMade;
        LogRv("spark", Acore::StringFormat("color={} at=({:.1f},{:.1f}) under_him={} live={}", NameOf(color),
            at->GetPositionX(), at->GetPositionY(), underHim ? 1 : 0, _sparks.size()));
    }

    // Each spark drifts in legs of 4 to 10 yd at 2.5 yd/s on the hall's floor (rule 32: MovePoint legs).
    void UpdateSparks(uint32 diff)
    {
        _sparkPoll += diff;
        if (_sparkPoll < Tune::kSparkPollMs || _sparks.empty())
            return;
        _sparkPoll = 0;
        for (auto it = _sparks.begin(); it != _sparks.end();)
        {
            Creature* spark = me->GetMap()->GetCreature(it->guid);
            if (!spark || !spark->IsAlive())
            {
                if (it->zone)
                    Mechanic::Cancel(me, it->zone);
                it = _sparks.erase(it);
                continue;
            }
            if (_now >= it->legAt && spark->movespline->Finalized())
            {
                if (std::optional<Position> to = RandomFloorPoint(spark, Tune::kSparkLegMinYd, Tune::kSparkLegMaxYd))
                    spark->GetMotionMaster()->MovePoint(1, *to, FORCED_MOVEMENT_NONE, Tune::kSparkSpeed, true);
                it->legAt = _now + Tune::kSparkPollMs;
            }
            ++it;
        }
    }

    // ---- descriptor, bookkeeping, cleanup --------------------------------------------------------------------------

    // Boss data (SP "Boss data"; the kick and dispel table): Command the Shaft is the interrupt (Shadow, his only
    // Shadow cast; caster 0: the heroic copy has another entry, LESSONS A.3 #1). Wild Bolt and Wild Surge cannot be
    // interrupted. Nothing is dispelled (Static is not dispellable; Backfire, Empty-handed and Overcharged are boss
    // auras, not purgeable).
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.interrupts.emplace_back(0u, uint32(SPELL_COMMAND_THE_SHAFT), Tune::kCommandKickPriority,
            Ms(Tune::kCommandEveryMs(_heroic)));
        Mechanic::Describe(me, std::move(d));
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        if (_live.size() >= kLiveHandleCap)
            _live.erase(_live.begin());
        _live.push_back(handle);
    }

    // RB-1: everything of the pull, in one place: the registry handles, the sparks, the Shaft and the look stalkers
    // (his summons), his auras and display, the stun, react state and combat movement, every player's Static, the
    // clocks and counters, the leash.
    void Cleanup(char const* why)
    {
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        for (MechanicHandle const& handle : _surgeHandles)
            Mechanic::Cancel(me, handle);
        _surgeHandles.clear();
        for (Spark const& spark : _sparks)
            if (spark.zone)
                Mechanic::Cancel(me, spark.zone);
        _sparks.clear();
        if (_shaftSoak)
            Mechanic::Cancel(me, _shaftSoak);
        _shaftSoak = {};
        _shaft.Clear();
        summons.DespawnAll();
        for (uint32 spell : { uint32(SPELL_SHAFT_GLOW_BLUE), uint32(SPELL_SHAFT_GLOW_GOLD),
            uint32(SPELL_SHAFT_GLOW_RED), uint32(SPELL_BACKFIRE), uint32(SPELL_OVERCHARGED),
            uint32(SPELL_SHAFT_STUN), uint32(SPELL_EMPTY_HANDED) })
            me->RemoveAurasDueToSpell(spell);
        if (_frogUntil)
            me->RestoreDisplayId();
        if (_phase == ShaftPhase::Stunned)
            me->SetControlled(false, UNIT_STATE_STUNNED);
        if (me->IsAlive())
        {
            me->SetReactState(REACT_AGGRESSIVE);
            me->SetCombatMovement(true);
        }
        uint32 cleared = 0;
        if (Map* map = me->FindMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                    if (player->HasAura(SPELL_STATIC))
                    {
                        player->RemoveAurasDueToSpell(SPELL_STATIC);
                        ++cleared;
                    }
        bool const was = _engaged;
        _engaged = false;
        _phase = ShaftPhase::None;
        _landed = false;
        _arrived = false;
        _surging = false;
        _surgeBarDone = false;
        _commanding = false;
        _overcharged = false;
        _ceilingLogged = false;
        _surgeColors = 0;
        _lastColors = 0;
        _forcedColors = 0;
        _now = 0;
        _clock = 0;
        _boltAt = 0;
        _surgeAt = 0;
        _commandAt = 0;
        _shaftAt = 0;
        _arcAt = 0;
        _phaseAt = 0;
        _frogUntil = 0;
        _surgeStartedAt = 0;
        _commandStartedAt = 0;
        _sparkPoll = 0;
        _surges = 0;
        _commands = 0;
        _kicked = 0;
        _overcharges = 0;
        _shafts = 0;
        _arcs = 0;
        _sparksMade = 0;
        _arena.Reset();
        if (was || cleared)
            LogRv("cleanup", Acore::StringFormat("why={} static-cleared={}", why, cleared));
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    std::vector<MechanicHandle> _live;
    std::vector<MechanicHandle> _surgeHandles;
    std::vector<Spark> _sparks;
    MechanicHandle _shaftSoak;
    ObjectGuid _shaft;
    Position _shaftPos;
    ShaftPhase _phase = ShaftPhase::None;
    uint32 _now = 0;            // the fight clock
    uint32 _clock = 0;          // the surge and Command clock: stands still while the Shaft is in the floor
    uint32 _boltAt = 0;
    uint32 _surgeAt = 0;
    uint32 _commandAt = 0;
    uint32 _shaftAt = 0;
    uint32 _arcAt = 0;
    uint32 _phaseAt = 0;
    uint32 _frogUntil = 0;
    uint32 _surgeStartedAt = 0;
    uint32 _commandStartedAt = 0;
    uint32 _sparkPoll = 0;
    uint32 _surges = 0;
    uint32 _commands = 0;
    uint32 _kicked = 0;
    uint32 _overcharges = 0;
    uint32 _shafts = 0;
    uint32 _arcs = 0;
    uint32 _sparksMade = 0;
    uint8 _surgeColors = 0;
    uint8 _lastColors = 0;
    uint8 _forcedColors = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _surging = false;
    bool _surgeBarDone = false;     // the surge's bar ended (it strikes at the registry's 3 s all the same)
    bool _commanding = false;
    bool _overcharged = false;
    bool _landed = false;
    bool _arrived = false;
    bool _ceilingLogged = false;
};

namespace
{
    boss_revelosh_rework* ReveloshAI(ChatHandler* handler)
    {
        Creature* boss = UldamanTest::FindBoss(handler, NPC_REVELOSH);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_revelosh_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Revelosh does not run boss_revelosh_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_revelosh_rework* ai = ReveloshAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Revelosh is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("revelosh {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return UldamanTest::ShowBossInfo(handler, NPC_REVELOSH, BOSS_REVELOSH);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_revelosh_rework* ai = ReveloshAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("revelosh: {}", ai->DescribeState());
        return true;
    }

    bool HandleSurge(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SURGE, "surge"); }
    bool HandleBlue(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SURGE_BLUE, "blue"); }
    bool HandleGold(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SURGE_GOLD, "gold"); }
    bool HandleRed(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SURGE_RED, "red"); }
    bool HandleAll(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SURGE_ALL, "all"); }
    bool HandleCommand(ChatHandler* handler) { return Fire(handler, ACTION_TEST_COMMAND, "command"); }
    bool HandleOvercharge(ChatHandler* handler) { return Fire(handler, ACTION_TEST_OVERCHARGE, "overcharge"); }
    bool HandleShaft(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SHAFT, "shaft"); }
    bool HandleBolt(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BOLT, "bolt"); }
    bool HandleSpark(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SPARK, "spark"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",       HandleInfo,       SEC_GAMEMASTER, Console::No },
            { "state",      HandleState,      SEC_GAMEMASTER, Console::No },
            { "surge",      HandleSurge,      SEC_GAMEMASTER, Console::No },
            { "blue",       HandleBlue,       SEC_GAMEMASTER, Console::No },
            { "gold",       HandleGold,       SEC_GAMEMASTER, Console::No },
            { "red",        HandleRed,        SEC_GAMEMASTER, Console::No },
            { "all",        HandleAll,        SEC_GAMEMASTER, Console::No },
            { "command",    HandleCommand,    SEC_GAMEMASTER, Console::No },
            { "overcharge", HandleOvercharge, SEC_GAMEMASTER, Console::No },
            { "shaft",      HandleShaft,      SEC_GAMEMASTER, Console::No },
            { "bolt",       HandleBolt,       SEC_GAMEMASTER, Console::No },
            { "spark",      HandleSpark,      SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_revelosh_rework()
{
    RegisterDungeonReworkCreatureAI(boss_revelosh_rework, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("revelosh", TestCommands());
}
