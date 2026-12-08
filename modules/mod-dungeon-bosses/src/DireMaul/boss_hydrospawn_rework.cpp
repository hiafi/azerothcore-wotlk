/*
 * mod-dungeon-bosses, Dire Maul D2: Hydrospawn (13280), "Ride the Geyser" (hub rulings 17-21, 130). Build spec
 * docs/dungeons/dire-maul-1-east.md "Hydrospawn" (HS1-HS8, Build spec 408-460); handoff section 3.5 D2 digest, 3.6,
 * 3.8 (his cavern, NAVMESH East 2), 3.9 row 2, section 7 #12 and #23 A, section 10. Bound by apps/dbc-tools
 * source/npcs/dire_maul/hydrospawn.py (SmartAI off on 13280, 14350 and 14122); this WP's rev drops their SmartAI
 * rows (Riptide 22419, Submersion 22420, Summon Hydroling 22714, Massive Geyser 22421, the geyser's Water 22422, the
 * Hydroling's attack start), stops his wander and adds his texts. Pure rules and numbers: HydrospawnLogic.h.
 *
 *   HS1 Flash Flood at 20 s, then every 30 s: boss emote 0 and a 5 s bar; the wave rolls out of him at 5 s and
 *       strikes every player of the fight on the ground within 60 yd (nobody outruns it in a 40 yd leash): 75% Frost
 *       and a 15 yd sweep away from him. Heroic (Wave After Wave): a self channel; the n-th cast has n waves 4 s
 *       apart (no design cap, technical ceiling 12, logged), each lethal; the next cast 25 s after the last wave. The
 *       flood is the script's (no registry shape: a 60 yd zone nobody can leave would walk bots out of the leash).
 *   HS2 Waterspouts with every wave: normal 3 spouts of 2 seats, heroic 5 of 1; 4 yd circles on ground with a whole
 *       circle of clearance (s7 #23 A), 8 to 15 yd from the group, 8 yd apart (the fallback: any ground in the leash,
 *       logged). The first players on a spout claim its seats (polled every 250 ms); a full spout turns white
 *       (the boss's own marker; its Soak keeps one id for its life, so the bots' claims hold). 0.5 s before the wave
 *       the claimers still on it are thrown straight up (10% Frost, 10 yd, 2 s, Riding the Spout): the wave passes
 *       under them. Heroic: set k+1 rises as wave k lands, each spout 6 to 10 yd from one of the last set (emote 1).
 *   HS3 Massive Geyser at 8 s, then every 12 s (through the flood): 2 red 5 yd circles under random players on ground
 *       (tank included, never on a spout), 2 s, then 50% / 70% Frost and a 12 yd launch straight up.
 *   HS4 Thirsty Hydroling (14350, 1,200 / 1,300): one per set, surfacing on ground 15 to 25 yd from a spout (as far
 *       as it can run before the erupt), emote 2. It walks to its spout and drinks it dry on arrival (the spout is
 *       gone). Kill order: first while the flood casts. A survivor goes for the next heroic set and melees after the
 *       flood.
 *   HS5 Riptide at 12 s, then every 15 s, never during a flood (nor a bar that would run into one): a 2 s bar, then
 *       50% / 70% Frost and a 15 yd knockback to everyone within 10 yd of him, the tank included.
 *   HS6 Submersion 8 s before each flood: one random player, a Magic slow of 30% / 70% for 10 s (a dispel).
 *   HS7 Water Bolt: a random player every 3 s outside his bars, 10% / 15% Frost.
 *
 * Every firing logs one INFO line "dire-maul-build hydrospawn <mechanic> ... hp=<pct> t=<s>"; `.dbtest diremaul
 * hydrospawn info|state|flood|geyser|riptide|submersion|bolt|hydroling` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was SmartAI rows).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "BossMechanicsConfig.h"
#include "Chat.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitWalls.h"
#include "HydrospawnLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MechanicMath.h"
#include "MechanicTelegraph.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulHydrospawn;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "hydrospawn";
    uint8 constexpr kSchoolFrost = 4;          // SPELL_SCHOOL_FROST
    float constexpr kCavernFloorZ = -58.f;     // the fallback floor (NAVMESH: the floor runs -58.6 to -56.8)
    uint32 constexpr kLookMs = 3000;           // a look stalker's life
    uint32 constexpr kHydrolingPoint = 1;      // the Hydroling's MovePoint id

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    std::size_t RandomIndex(std::size_t n)
    {
        return n > 1 ? std::size_t(urand(0, uint32(n - 1))) : 0;
    }

    // The floor under (x, y) inside his cavern's band (rule 51), else the cavern floor.
    float FloorZ(WorldObject const* o, Vec2 p)
    {
        if (!o || !o->GetMap())
            return kCavernFloorZ;
        float const z = o->GetMap()->GetHeight(o->GetPhaseMask(), p.x, p.y, Tune::kArenaZMax, true,
            Tune::kArenaZMax - Tune::kArenaZMin);
        return InLeashBand(z) ? z : kCavernFloorZ;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Hydroling (14350, HS4): while it walks to a spout it is passive and ignores attacks (it keeps walking under hits; a
// slow, root or stun holds it, which is the counter); Hydrospawn steers it and releases it to melee after the flood.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_hydroling_rework : public ScriptedAI
{
    explicit npc_hydroling_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        _walking = false;
        _repathMs = 0;
        me->SetReactState(REACT_AGGRESSIVE);
    }

    // Hydrospawn: walk to `to` (a spout's center), deaf to everything on the way.
    void WalkTo(Position const& to)
    {
        _walking = true;
        _to = to;
        _repathMs = 0;
        me->SetReactState(REACT_PASSIVE);
        me->AttackStop();
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MovePoint(kHydrolingPoint, to);
    }

    // Hydrospawn: stand on the drunk spout until the next set or the release.
    void Hold()
    {
        _walking = true;
        _to = me->GetPosition();
        me->GetMotionMaster()->Clear();
        me->StopMoving();
    }

    // Hydrospawn: the flood is over; melee `target` (his tank first, else the nearest player).
    void Release(Unit* target)
    {
        _walking = false;
        me->SetReactState(REACT_AGGRESSIVE);
        me->GetMotionMaster()->Clear();
        if (target)
        {
            me->AddThreat(target, 1.f);
            AttackStart(target);
        }
    }

    bool Walking() const { return _walking; }

    void AttackStart(Unit* who) override
    {
        if (_walking)
            return;
        ScriptedAI::AttackStart(who);
    }

    void MoveInLineOfSight(Unit* /*who*/) override { }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_walking)
            return;     // Hydrospawn's to despawn (his cleanup)
        ScriptedAI::EnterEvadeMode(why);
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29: every boss add, every tick
        if (_walking)
        {
            // A path that ended short (a knockback, a control that wore off): walk on, unless held.
            _repathMs += diff;
            if (_repathMs < Tune::kHydrolingRepathMs)
                return;
            _repathMs = 0;
            if (me->HasUnitState(UNIT_STATE_CONTROLLED | UNIT_STATE_ROOT))
                return;
            if (me->GetExactDist2d(_to.GetPositionX(), _to.GetPositionY()) <= Tune::kDrinkReachYd * 0.5f)
                return;
            if (me->GetMotionMaster()->GetCurrentMovementGeneratorType() != POINT_MOTION_TYPE)
                me->GetMotionMaster()->MovePoint(kHydrolingPoint, _to);
            return;
        }
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }

private:
    Position _to;
    uint32 _repathMs = 0;
    bool _walking = false;
};

struct boss_hydrospawn_rework : public BossAI
{
    explicit boss_hydrospawn_rework(Creature* creature)
        : BossAI(creature, BOSS_HYDROSPAWN), _arena(HydrospawnArena(), LeashOptions(kKey)),
        _cavern(HydrospawnArena()), _bounds(BoundsOf(HydrospawnArena()))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        Cleanup("reset");
        _Reset();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        _engaged = true;
        _floodAt = Tune::kFloodFirstMs;
        _submersionAt = Tune::kFloodFirstMs - Tune::kSubmersionLeadMs;
        _geyserAt = Tune::kGeyserFirstMs;
        _riptideAt = Tune::kRiptideFirstMs;
        _boltAt = Tune::kBoltEveryMs;
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_HYDROSPAWN;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _arena.Engage(me);
        Log("engage", Acore::StringFormat("heroic={} who={}", _heroic ? 1 : 0, who ? who->GetName() : "-"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Log("evade", Acore::StringFormat("reason={} floods={} waves={} rides={} drunk={}", uint32(why), _floods,
            _waves, _rides, _drunk));
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Log("death", Acore::StringFormat("killer={} floods={} waves={} rides={} struck={} drunk={} hydrolings={} "
            "geysers={} riptides={}", killer ? killer->GetName() : "-", _floods, _waves, _rides, _struck, _drunk,
            _hydrolings, _geysers, _riptides));
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // The Hydrolings are his to zone into combat; the spouts and the looks are scenery.
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
        if (summon->GetEntry() == NPC_HYDROLING && me->IsEngaged())
            DoZoneInCombat(summon);
    }

    // Rule 15: a Riptide bar that ended without its cast leaves nothing behind.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (spell && spell->Id == SPELL_RIPTIDE && _riptideZone)
        {
            Mechanic::Cancel(me, _riptideZone);
            _riptideZone = {};
            Log("riptide-stopped", "the bar ended without the cast");
        }
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_FLOOD:
                if (!_flood.running)
                    _floodAt = _now;
                break;
            case ACTION_TEST_GEYSER:
                _geyserAt = _now;
                break;
            case ACTION_TEST_RIPTIDE:
                if (!_flood.running)
                    StartRiptide(true);
                break;
            case ACTION_TEST_SUBMERSION:
                CastSubmersion();
                break;
            case ACTION_TEST_BOLT:
                _boltAt = _now;
                break;
            case ACTION_TEST_HYDROLING:
                SummonHydroling(true);
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        return id == DATA_TEST_ENGAGED ? (_engaged ? 1 : 0) : 0;
    }

    // `.dbtest diremaul hydrospawn state`.
    std::string DescribeState() const
    {
        return Acore::StringFormat("engaged={} heroic={} t={}s hp={:.1f} | flood {} (cast {} waves {}/{}) in {} | "
            "submersion in {} geyser in {} riptide in {} bolt in {} | spouts up={} hydrolings={} | floods={} "
            "waves={} rides={} struck={} drunk={} geysers={} riptides={} bolts={}", _engaged ? 1 : 0,
            _heroic ? 1 : 0, _now / 1000, me->GetHealthPct(), _flood.running ? "running" : "idle", _floods,
            _flood.landed, _flood.waves, Until(_floodAt), _submersionAt ? Until(_submersionAt) : "-",
            Until(_geyserAt), Until(_riptideAt), Until(_boltAt), LiveSpouts(), LiveHydrolings(), _floods, _waves,
            _rides, _struck, _drunk, _geysers, _riptides, _bolts);
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his cavern, or nobody in it for 10 s: evading
        if (!_engaged)
            return;

        // The fight clock, the flood's beat, the seats, the Hydrolings and the looks move every tick, bar or not.
        _now += diff;
        UpdateFlood();
        UpdateClaims(diff);
        UpdateHydrolings();
        UpdateLooks();
        if (_submersionAt && _now >= _submersionAt)
        {
            _submersionAt = 0;
            CastSubmersion();
        }
        if (_now >= _geyserAt)
            StartGeysers();     // registry circles: never wait on a bar
        if (me->HasUnitState(UNIT_STATE_CASTING) || _flood.running)
            return;

        if (_now >= _floodAt && StartFlood())
            return;
        if (_now >= _riptideAt && StartRiptide(false))
            return;
        if (_now >= _boltAt)
            CastBolt();
        DoMeleeAttackIfReady();
    }

private:
    struct Spout
    {
        Vec2 at;
        float z = kCavernFloorZ;
        ObjectGuid stalker;
        MechanicHandle soak;
        SpoutSeats seats;
        SpoutLook look;                     // Blue with a seat free, White when full (the boss's marker)
        std::vector<ObjectGuid> marks;      // that marker's pieces
        uint32 registrations = 0;           // its Soak's registrations: 1 for its life (logged at each flip)
        bool drunk = false;
    };

    struct Thirst
    {
        ObjectGuid guid;
        int32 spout = -1;       // index into _set.spouts, -1: none
        bool drank = false;
    };

    struct Flood
    {
        bool running = false;
        uint32 start = 0;
        uint32 waves = 0;
        uint32 landed = 0;      // waves landed so far
        uint32 erupted = 0;     // sets erupted so far
        uint32 risen = 0;       // sets risen so far
    };

    struct Look
    {
        Vec2 at;
        float z = kCavernFloorZ;
        uint32 spell = 0;
        uint32 when = 0;
    };

    struct LiveGeyser
    {
        Vec2 at;
        uint32 until = 0;
    };

    // ---- the players ------------------------------------------------------------------------------------------------

    // The players of the fight: alive, not GMs, in combat with him, in his cavern (rule 5).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player)
                && _cavern.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    // HS1: everyone the wave reaches (60 yd of him, his fight, on his floor: the band, or airborne over it).
    std::vector<Player*> FloodPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!CountsAsPlayer(player) || !me->IsInCombatWith(player)
                || me->GetExactDist2d(player) > Tune::kFloodRangeYd)
                continue;
            float const z = player->GetPositionZ();
            float const ground = InLeashBand(z) ? z
                : player->GetMapHeight(player->GetPositionX(), player->GetPositionY(), z);
            if (WaveReaches(z, ground))
                out.push_back(player);
        }
        return out;
    }

    // ---- HS1 Flash Flood ----------------------------------------------------------------------------------------

    bool StartFlood()
    {
        uint32 const castIndex = _floods;
        uint32 const waves = WaveCount(_heroic, castIndex);
        SpellCastResult const result = me->CastSpell(me, _heroic ? SPELL_FLASH_FLOOD_WAVES : SPELL_FLASH_FLOOD,
            false);
        if (result != SPELL_CAST_OK)
        {
            _floodAt = _now + Tune::kRetryMs;   // rule 15
            Log("flood-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        if (WaveCeilingReached(_heroic, castIndex))
            Log("wave-ceiling", Acore::StringFormat("cast={} waves={} (rule 48: technical, not a design cap)",
                castIndex + 1, waves));
        _flood = {};
        _flood.running = true;
        _flood.start = _now;
        _flood.waves = waves;
        ++_floods;
        Talk(EMOTE_FLASH_FLOOD);
        Mechanic::SetPhase(me, PHASE_FLOOD);
        RaiseSet(0);
        Log("flood", Acore::StringFormat("cast={} waves={} length={}", _floods, waves, CastLengthMs(waves)));
        return true;
    }

    void UpdateFlood()
    {
        if (!_flood.running)
            return;
        uint32 const t = _now - _flood.start;
        if (_flood.erupted < _flood.waves && _flood.erupted < _flood.risen && t >= EruptMs(_flood.erupted))
        {
            EruptSet(_flood.erupted);
            ++_flood.erupted;
        }
        if (_flood.landed < _flood.waves && t >= WaveLandMs(_flood.landed))
        {
            LandWave(_flood.landed);
            ++_flood.landed;
            if (_flood.landed < _flood.waves)
            {
                Talk(EMOTE_ANOTHER_WAVE);
                RaiseSet(_flood.landed);    // the riders are in the air: the next set rises under them
            }
            else
                EndFlood();
        }
    }

    void LandWave(uint32 wave)
    {
        ++_waves;
        SummonLook(DungeonKit::PlaneOf(me), me->GetPositionZ(), SPELL_FLOOD_WAVE_LOOK, 0);
        uint32 hit = 0;
        uint32 spared = 0;
        uint32 killed = 0;
        std::string names;
        float const sweepXY = DungeonKit::PushSpeedXY(Tune::kSweepYd, Tune::kSweepSpeedZ);
        for (Player* player : FloodPlayers())
        {
            if (player->HasAura(SPELL_RIDING_THE_SPOUT))
            {
                ++spared;
                continue;
            }
            ++hit;
            ++_struck;
            names += Acore::StringFormat(" {}", player->GetName());
            if (_heroic)
            {
                int32 const amount = int32(DungeonKit::RefFlatOn(me, player, 100.f));
                me->CastCustomSpell(player, SPELL_FLOOD_WAVE, &amount, nullptr, nullptr, true);
                if (player->IsAlive())
                    DungeonKit::FinishLethalStrike(me, player);     // F-2: the heroic wave is an outright kill
                if (!player->IsAlive())
                    ++killed;
                continue;
            }
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, Tune::kFloodPctNormal));
            me->CastCustomSpell(player, SPELL_FLOOD_WAVE, &amount, nullptr, nullptr, true);
            if (player->IsAlive())
                player->KnockbackFrom(me->GetPositionX(), me->GetPositionY(), sweepXY, Tune::kSweepSpeedZ);
        }
        // Rule 18 / DC: the hits are the drill's tags 487 (normal) and 491 (heroic), read from this line.
        Log("wave", Acore::StringFormat("cast={} wave={}/{} tag={} hit={} spared={} killed={}:{}", _floods, wave + 1,
            _flood.waves, _heroic ? TAG_FLOOD_WAVE : TAG_FLOOD, hit, spared, killed, names));
    }

    void EndFlood()
    {
        _flood.running = false;
        if (_heroic)
            me->InterruptSpell(CURRENT_CHANNELED_SPELL);
        Mechanic::SetPhase(me, PHASE_NONE);
        RemoveSet("flood-end");
        ReleaseHydrolings();
        _floodAt = NextFloodMs(_heroic, _flood.start, _flood.waves);
        _submersionAt = _floodAt > Tune::kSubmersionLeadMs ? _floodAt - Tune::kSubmersionLeadMs : _now;
        _riptideAt = std::max(_riptideAt, _now + Tune::kRiptideAfterFloodMs);
        Log("flood-end", Acore::StringFormat("cast={} waves={} next_in={}", _floods, _flood.waves, _floodAt - _now));
    }

    // ---- HS2 Waterspouts ----------------------------------------------------------------------------------------

    std::vector<Keepout> GeyserKeepouts() const
    {
        std::vector<Keepout> out;
        for (LiveGeyser const& g : _liveGeysers)
            if (g.until > _now)
                out.push_back({ g.at, Tune::kGeyserRadiusYd });
        return out;
    }

    std::vector<Vec2> SpoutSpots() const
    {
        std::vector<Vec2> out;
        for (Spout const& s : _set)
            if (!s.drunk)
                out.push_back(s.at);
        return out;
    }

    void RaiseSet(uint32 wave)
    {
        std::vector<Vec2> const previous = [this]
        {
            std::vector<Vec2> out;
            for (Spout const& s : _set)
                out.push_back(s.at);
            return out;
        }();
        RemoveSet("next-set");
        for (Thirst& t : _thirsty)
        {
            t.spout = -1;       // the old set's indices are gone: the survivors are retargeted below
            t.drank = false;
        }
        uint32 const count = Tune::kSpoutCount(_heroic);
        std::vector<Keepout> const keepouts = GeyserKeepouts();
        SpoutPlan plan;
        Vec2 group = DungeonKit::PlaneOf(me);
        if (wave == 0 || previous.empty())
        {
            std::vector<Vec2> positions;
            for (Player* player : FightPlayers())
                positions.push_back(DungeonKit::PlaneOf(player));
            if (std::optional<Vec2> const center = GroupCenter(positions))
                group = *center;
            plan = PlaceFirstSet(group, count, keepouts, RandomIndex);
        }
        else
            plan = PlaceNextSet(previous, count, keepouts, RandomIndex);
        ++_flood.risen;

        uint32 const eruptIn = EruptMs(wave) - SetRiseMs(wave);
        uint8 const seats = Tune::kSpoutSeats(_heroic);
        for (Vec2 const& at : plan.spots)
        {
            Spout spout;
            spout.at = at;
            spout.z = FloorZ(me, at);
            spout.seats.seats = seats;
            if (TempSummon* stalker = me->SummonCreature(NPC_WATERSPOUT, Position(at.x, at.y, spout.z, 0.f),
                TEMPSUMMON_TIMED_DESPAWN, eruptIn + kLookMs))
            {
                stalker->SetReactState(REACT_PASSIVE);
                stalker->CastSpell(stalker, SPELL_WATERSPOUT, true);
                spout.stalker = stalker->GetGUID();
            }
            _set.push_back(spout);
            RegisterSoak(_set.size() - 1, eruptIn);
        }
        _setEruptAt = _flood.start + EruptMs(wave);
        for (Spout& spout : _set)
            DrawSpoutLook(spout);     // Blue: every seat free
        Log("spouts", Acore::StringFormat("cast={} set={} count={} placed={} seats={} widened={} "
            "group=({:.1f}, {:.1f}) erupt_in={}", _floods, wave + 1, count, plan.spots.size(), uint32(seats),
            plan.widened, group.x, group.y, eruptIn));
        if (plan.widened > 0)
            Log("spouts-widened", Acore::StringFormat("set={} widened={} (s7 #23 A fallback: any ground in the leash)",
                wave + 1, plan.widened));
        for (uint32 i = 0; i < Tune::kHydrolingsPerWave; ++i)
            SummonHydroling(false);
        RetargetHydrolings();
    }

    // The spout's Soak (STAGE-CLEAR1 Failure 1): registered once when its set rises, its seat count, and kept under
    // one id until the erupt, a drink or the set's removal (the bots' claims live on that id). It draws nothing: the
    // spout's Blue / White look is the boss's own marker (DrawSpoutLook), redrawn on each taken / open flip.
    void RegisterSoak(std::size_t k, uint32 warnMs)
    {
        Spout& spout = _set[k];
        if (spout.soak)
            Mechanic::Cancel(me, spout.soak);
        spout.soak = {};
        if (warnMs == 0 || spout.drunk)
            return;
        Position const at(spout.at.x, spout.at.y, spout.z, 0.f);
        spout.soak = Mechanic::Soak(me, BossMechanics::Anchor(at), Tune::kSpoutRadiusYd, spout.seats.seats, Ms(warnMs))
            .OneClaimPerBot().MissedSoak(BossMechanics::MissedSoakMode::Never).Within(_bounds).NoTelegraph()
            .Color(BossMechanics::Color::Blue).Tag(_heroic ? TAG_SPOUT_WAVE : TAG_SPOUT).Handle();
        ++spout.registrations;
    }

    // The spout's look: BM's own outline of a circle of its radius (the pieces and scale the registry would draw), in
    // Blue (a seat free) or White (full), lifted as BM lifts its markers. Each piece is a BM marker creature that
    // despawns by itself after the erupt (a backstop: ClearSpoutLook removes it first).
    void DrawSpoutLook(Spout& spout)
    {
        ClearSpoutLook(spout);
        if (spout.drunk || _setEruptAt <= _now)
            return;
        uint8 const color = uint8(spout.look.white ? BossMechanics::Color::White : BossMechanics::Color::Blue);
        BossMechanics::VisualPick const pick = BossMechanics::PickVisual(
            BossMechanics::Shape::Circle(Tune::kSpoutRadiusYd), color, BossMechanics::MarkerLayer::Outline);
        float const lift = BossMechanics::GetConfig().lift;
        for (BossMechanics::VisualPiece const& piece : pick.pieces)
        {
            Position const at(spout.at.x + piece.forward * std::cos(piece.facingOffset),
                spout.at.y + piece.forward * std::sin(piece.facingOffset), (piece.hasZ ? piece.z : spout.z) + lift,
                piece.facingOffset);
            if (Creature* mark = BossMechanics::Telegraph::SummonMarker(me->GetMap(), at, me, piece.display,
                piece.scale))
            {
                mark->DespawnOrUnsummon(Ms(_setEruptAt - _now + kLookMs));
                spout.marks.push_back(mark->GetGUID());
            }
        }
    }

    void ClearSpoutLook(Spout& spout)
    {
        for (ObjectGuid const& g : spout.marks)
            if (Creature* mark = me->GetMap()->GetCreature(g))
                mark->DespawnOrUnsummon();
        spout.marks.clear();
    }

    // Every 250 ms: who stands on each spout (2D within 4 yd, within 3 yd of its floor), nearest first; the first N
    // claim, one seat each across the set.
    void UpdateClaims(uint32 diff)
    {
        if (_set.empty() || _now >= _setEruptAt)
            return;
        _claimPollMs += diff;
        if (_claimPollMs < Tune::kClaimPollMs)
            return;
        _claimPollMs = 0;
        ClaimPass(false);
    }

    // One claim pass. `atErupt`: the erupt's own pass (R-1-E MINOR-5: a player who stepped onto a free seat in the
    // last poll interval still rides); the soaks and looks go with the erupt, so no redraw.
    void ClaimPass(bool atErupt)
    {
        std::vector<Player*> const players = FightPlayers();
        for (std::size_t k = 0; k < _set.size(); ++k)
        {
            Spout& spout = _set[k];
            if (spout.drunk)
                continue;
            std::vector<std::pair<float, uint64>> on;
            for (Player* player : players)
            {
                float const d = player->GetExactDist2d(spout.at.x, spout.at.y);
                if (d <= Tune::kSpoutRadiusYd && std::fabs(player->GetPositionZ() - spout.z) <= Tune::kSpoutZBandYd)
                    on.emplace_back(d, player->GetGUID().GetRawValue());
            }
            std::sort(on.begin(), on.end());
            std::vector<uint64> onNow;
            for (auto const& [d, g] : on)
                onNow.push_back(g);
            std::vector<uint64> elsewhere;
            for (std::size_t j = 0; j < _set.size(); ++j)
                if (j != k)
                    elsewhere.insert(elsewhere.end(), _set[j].seats.claimers.begin(), _set[j].seats.claimers.end());
            if (!spout.seats.Update(onNow, elsewhere))
                continue;
            // STAGE-CLEAR1 Failure 1: a taken / open flip redraws the look only; the Soak keeps its id.
            if (spout.look.Update(spout.seats))
            {
                if (!atErupt)
                    DrawSpoutLook(spout);
                Log(spout.look.white ? "spout-taken" : "spout-open", Acore::StringFormat("spout={} claimers={} "
                    "soak-registrations={}", k + 1, spout.seats.claimers.size(), spout.registrations));
            }
        }
    }

    // 0.5 s before the wave: every claimer still on a spout rides it; the spouts go.
    void EruptSet(uint32 wave)
    {
        if (!_set.empty())
            ClaimPass(true);
        uint32 riders = 0;
        uint32 empty = 0;
        int32 lifted = 0;
        for (Spout& spout : _set)
        {
            if (spout.soak)
                Mechanic::Cancel(me, spout.soak);
            spout.soak = {};
            ClearSpoutLook(spout);
            if (spout.drunk)
                continue;
            if (Creature* stalker = spout.stalker.IsEmpty() ? nullptr : me->GetMap()->GetCreature(spout.stalker))
            {
                stalker->RemoveAurasDueToSpell(SPELL_WATERSPOUT);
                stalker->CastSpell(stalker, SPELL_SPOUT_ERUPT, true);
                stalker->DespawnOrUnsummon(Ms(kLookMs));
            }
            spout.stalker.Clear();
            uint32 onThis = 0;
            for (uint64 raw : spout.seats.claimers)
            {
                Player* player = ObjectAccessor::GetPlayer(*me, ObjectGuid(raw));
                if (!CountsAsPlayer(player) || player->GetExactDist2d(spout.at.x, spout.at.y) > Tune::kSpoutRadiusYd)
                    continue;
                me->CastSpell(player, SPELL_RIDING_THE_SPOUT, true);
                lifted = int32(DungeonKit::RefFlatOn(me, player, Tune::kLiftPct));
                me->CastCustomSpell(player, SPELL_SPOUT_LIFT, &lifted, nullptr, nullptr, true);
                if (player->IsAlive())
                    player->KnockbackFrom(player->GetPositionX(), player->GetPositionY(), 0.f, Tune::kLiftSpeedZ);
                ++onThis;
                ++_rides;
            }
            riders += onThis;
            if (onThis == 0)
                ++empty;
        }
        Log("erupt", Acore::StringFormat("cast={} set={} tag={} riders={} empty-spouts={} drunk={}", _floods,
            wave + 1, _heroic ? TAG_SPOUT_WAVE : TAG_SPOUT, riders, empty,
            std::count_if(_set.begin(), _set.end(), [](Spout const& s) { return s.drunk; })));
        // The set stays listed (the Hydrolings' targets) until the next rises or the flood ends.
        for (Spout& spout : _set)
            spout.drunk = true;
    }

    void RemoveSet(char const* why)
    {
        uint32 removed = 0;
        for (Spout& spout : _set)
        {
            if (spout.soak)
                Mechanic::Cancel(me, spout.soak);
            ClearSpoutLook(spout);
            if (Creature* stalker = spout.stalker.IsEmpty() ? nullptr : me->GetMap()->GetCreature(spout.stalker))
            {
                stalker->DespawnOrUnsummon();
                ++removed;
            }
        }
        _set.clear();
        _setEruptAt = 0;
        _claimPollMs = 0;
        if (removed)
            Log("spouts-removed", Acore::StringFormat("why={} count={}", why, removed));
    }

    uint32 LiveSpouts() const
    {
        return uint32(std::count_if(_set.begin(), _set.end(), [](Spout const& s) { return !s.drunk; }));
    }

    // ---- HS4 Thirsty Hydroling ----------------------------------------------------------------------------------

    std::vector<uint32> SpoutLoads() const
    {
        std::vector<uint32> load(_set.size(), 0);
        for (Thirst const& t : _thirsty)
            if (t.spout >= 0 && std::size_t(t.spout) < load.size())
                ++load[t.spout];
        return load;
    }

    npc_hydroling_rework* HydrolingAI(ObjectGuid guid) const
    {
        Creature* hydroling = guid.IsEmpty() ? nullptr : me->GetMap()->GetCreature(guid);
        if (!hydroling || !hydroling->IsAlive() || !hydroling->IsAIEnabled)
            return nullptr;
        return dynamic_cast<npc_hydroling_rework*>(hydroling->AI());
    }

    uint32 LiveHydrolings() const
    {
        uint32 n = 0;
        for (Thirst const& t : _thirsty)
            if (HydrolingAI(t.guid))
                ++n;
        return n;
    }

    // One Hydroling for the set that is up (or, with `test` and no set, one that melees at once).
    void SummonHydroling(bool test)
    {
        if (LiveHydrolings() >= Tune::kHydrolingCeiling)
        {
            Log("hydroling-ceiling", Acore::StringFormat("live={} (rule 48: technical, not a design cap)",
                LiveHydrolings()));
            return;
        }
        std::vector<Vec2> const spots = SpoutSpots();
        std::vector<uint32> const load = SpoutLoads();
        Vec2 const boss = DungeonKit::PlaneOf(me);
        std::optional<std::size_t> const pick = SpoutForHydroling(boss, spots, load);
        Vec2 at;
        int32 spoutIndex = -1;
        if (pick && _setEruptAt > _now)
        {
            // Map back to the set's index (spots skips drunk ones).
            std::size_t live = 0;
            for (std::size_t k = 0; k < _set.size(); ++k)
            {
                if (_set[k].drunk)
                    continue;
                if (live == *pick)
                {
                    spoutIndex = int32(k);
                    break;
                }
                ++live;
            }
            float const maxYd = SurfaceMaxYd(_setEruptAt - _now);
            at = HydrolingSurface(spots[*pick], Tune::kSurfaceMinYd, maxYd, boss, RandomIndex);
        }
        else
        {
            if (!test)
                return;
            at = HydrolingSurface(boss, Tune::kSurfaceMinYd, Tune::kSurfaceMaxYd, boss, RandomIndex);
        }
        TempSummon* hydroling = me->SummonCreature(NPC_HYDROLING, Position(at.x, at.y, FloorZ(me, at), 0.f),
            TEMPSUMMON_CORPSE_TIMED_DESPAWN, 10000);
        if (!hydroling)
            return;
        ++_hydrolings;
        Thirst thirst;
        thirst.guid = hydroling->GetGUID();
        thirst.spout = spoutIndex;
        _thirsty.push_back(thirst);
        Talk(EMOTE_HYDROLING);
        if (npc_hydroling_rework* ai = HydrolingAI(thirst.guid))
        {
            if (spoutIndex >= 0)
            {
                Spout const& spout = _set[spoutIndex];
                ai->WalkTo(Position(spout.at.x, spout.at.y, spout.z, 0.f));
            }
            else
                ai->Release(me->GetVictim());
        }
        Log("hydroling", Acore::StringFormat("count={} at=({:.1f}, {:.1f}) spout={} dist={:.1f} test={}", _hydrolings,
            at.x, at.y, spoutIndex + 1, spoutIndex >= 0 ? DungeonKit::Distance(at, _set[spoutIndex].at) : 0.f,
            test ? 1 : 0));
    }

    // Heroic: the survivors of the last set go for the new one.
    void RetargetHydrolings()
    {
        std::vector<uint32> load(_set.size(), 0);
        for (Thirst& t : _thirsty)
        {
            npc_hydroling_rework* ai = HydrolingAI(t.guid);
            if (!ai || !ai->Walking() || t.spout >= 0)
            {
                if (t.spout >= 0 && std::size_t(t.spout) < load.size())
                    ++load[t.spout];
                continue;
            }
            Creature* hydroling = me->GetMap()->GetCreature(t.guid);
            std::optional<std::size_t> const pick = SpoutForHydroling(DungeonKit::PlaneOf(hydroling), SpoutSpots(),
                load);
            if (!pick || *pick >= _set.size())
                continue;
            t.spout = int32(*pick);
            t.drank = false;
            ++load[*pick];
            Spout const& spout = _set[*pick];
            ai->WalkTo(Position(spout.at.x, spout.at.y, spout.z, 0.f));
        }
    }

    // A Hydroling within 2 yd of its spout drinks it dry.
    void UpdateHydrolings()
    {
        _thirsty.erase(std::remove_if(_thirsty.begin(), _thirsty.end(),
            [this](Thirst const& t) { return !HydrolingAI(t.guid); }), _thirsty.end());
        if (_set.empty() || _now >= _setEruptAt)
            return;
        for (Thirst& t : _thirsty)
        {
            if (t.drank || t.spout < 0 || std::size_t(t.spout) >= _set.size())
                continue;
            Spout& spout = _set[t.spout];
            Creature* hydroling = me->GetMap()->GetCreature(t.guid);
            if (!hydroling || spout.drunk
                || hydroling->GetExactDist2d(spout.at.x, spout.at.y) > Tune::kDrinkReachYd)
                continue;
            t.drank = true;
            spout.drunk = true;
            ++_drunk;
            if (spout.soak)
                Mechanic::Cancel(me, spout.soak);
            spout.soak = {};
            ClearSpoutLook(spout);
            if (Creature* stalker = spout.stalker.IsEmpty() ? nullptr : me->GetMap()->GetCreature(spout.stalker))
                stalker->DespawnOrUnsummon();
            spout.stalker.Clear();
            hydroling->CastSpell(hydroling, SPELL_DRINK_THE_SPOUT, true);
            Log("drink", Acore::StringFormat("spout={} claimers-lost={} live-spouts={}", t.spout + 1,
                spout.seats.claimers.size(), LiveSpouts()));
            spout.seats.claimers.clear();
            if (npc_hydroling_rework* ai = HydrolingAI(t.guid))
                ai->Hold();
        }
    }

    // The flood is over: every Hydroling melees (his tank first, else the nearest player).
    void ReleaseHydrolings()
    {
        for (Thirst const& t : _thirsty)
        {
            npc_hydroling_rework* ai = HydrolingAI(t.guid);
            if (!ai || !ai->Walking())
                continue;
            Creature* hydroling = me->GetMap()->GetCreature(t.guid);
            Unit* target = me->GetVictim();
            if (!target || !target->IsAlive())
            {
                float best = -1.f;
                for (Player* player : FightPlayers())
                    if (float const d = hydroling->GetExactDist2d(player); best < 0.f || d < best)
                    {
                        best = d;
                        target = player;
                    }
            }
            ai->Release(target);
        }
        for (Thirst& t : _thirsty)
            t.spout = -1;
    }

    // ---- HS3 Massive Geyser -------------------------------------------------------------------------------------

    void StartGeysers()
    {
        _geyserAt = NextDue(_geyserAt, Tune::kGeyserEveryMs, _now);
        std::vector<Vec2> const spouts = SpoutSpots();
        std::vector<std::pair<Player*, Vec2>> fresh;
        std::vector<std::pair<Player*, Vec2>> marked;
        for (Player* player : FightPlayers())
            if (std::optional<Vec2> const center = GeyserCenter(DungeonKit::PlaneOf(player), spouts))
                (_lastGeyserAims.count(player->GetGUID()) ? marked : fresh).emplace_back(player, *center);
        std::shuffle(fresh.begin(), fresh.end(), RandomEngine::Instance());
        std::shuffle(marked.begin(), marked.end(), RandomEngine::Instance());
        fresh.insert(fresh.end(), marked.begin(), marked.end());     // rule 46: last volley's aims go last
        _lastGeyserAims.clear();
        float const pct = Tune::kGeyserPct(_heroic);
        float const speedZ = LaunchSpeedZ(Tune::kGeyserLaunchYd);
        std::string names;
        uint32 placed = 0;
        for (auto const& [player, center] : fresh)
        {
            if (placed >= Tune::kGeyserCount)
                break;
            float const z = FloorZ(me, center);
            Position const at(center.x, center.y, z, 0.f);
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kGeyserRadiusYd,
                Ms(Tune::kGeyserWarnMs));
            ref.Damage(pct).TankDamage(pct).School(kSchoolFrost).Spell(SPELL_GEYSER_HIT)
                .Color(BossMechanics::Color::Red).Within(_bounds).Tag(TAG_GEYSER)
                .OnHit([speedZ](Unit* hit)
                {
                    if (Player* p = hit ? hit->ToPlayer() : nullptr)
                        if (p->IsAlive())
                            p->KnockbackFrom(p->GetPositionX(), p->GetPositionY(), 0.f, speedZ);
                });
            Track(ref.Handle());
            _liveGeysers.push_back({ center, _now + Tune::kGeyserWarnMs });
            SummonLook(center, z, SPELL_GEYSER_LOOK, _now + Tune::kGeyserWarnMs);
            _lastGeyserAims.insert(player->GetGUID());
            names += Acore::StringFormat(" {}", player->GetName());
            ++placed;
            ++_geysers;
        }
        _liveGeysers.erase(std::remove_if(_liveGeysers.begin(), _liveGeysers.end(),
            [this](LiveGeyser const& g) { return g.until <= _now; }), _liveGeysers.end());
        Log("geyser", Acore::StringFormat("count={} pct={:.0f} candidates={} next_in={}:{}", placed, pct, fresh.size(),
            _geyserAt - _now, names));
    }

    // ---- HS5 Riptide --------------------------------------------------------------------------------------------

    bool StartRiptide(bool test)
    {
        if (!test && !RiptideMayStart(_now, _floodAt, _flood.running))
        {
            _riptideAt = _floodAt;      // held through the flood; its end sets the restart (rule 42)
            return false;
        }
        SpellCastResult const result = me->CastSpell(me, SPELL_RIPTIDE, false);
        if (result != SPELL_CAST_OK)
        {
            _riptideAt = _now + Tune::kRetryMs;     // rule 15
            Log("riptide-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _riptideAt = NextDue(_riptideAt, Tune::kRiptideEveryMs, _now);
        ++_riptides;
        float const pct = Tune::kRiptidePct(_heroic);
        float const cx = me->GetPositionX();
        float const cy = me->GetPositionY();
        float const speedXY = DungeonKit::PushSpeedXY(Tune::kRiptideKnockYd, Tune::kRiptideKnockSpeedZ);
        float const speedZ = Tune::kRiptideKnockSpeedZ;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kRiptideRadiusYd,
            Ms(Tune::kRiptideCastMs));
        ref.Damage(pct).TankDamage(pct).School(kSchoolFrost).Spell(SPELL_RIPTIDE_HIT)
            .Color(BossMechanics::Color::Red).Within(_bounds).Tag(TAG_RIPTIDE)
            .OnHit([cx, cy, speedXY, speedZ](Unit* hit)
            {
                if (Player* p = hit ? hit->ToPlayer() : nullptr)
                    if (p->IsAlive())
                        p->KnockbackFrom(cx, cy, speedXY, speedZ);
            });
        _riptideZone = ref.Handle();
        Track(_riptideZone);
        Log("riptide", Acore::StringFormat("count={} pct={:.0f} next_in={} test={}", _riptides, pct,
            _riptideAt - _now, test ? 1 : 0));
        return true;
    }

    // ---- HS6 Submersion, HS7 Water Bolt --------------------------------------------------------------------------

    void CastSubmersion()
    {
        std::vector<Player*> const players = FightPlayers();
        if (players.empty())
            return;
        Player* target = players[RandomIndex(players.size())];
        int32 const slow = -Tune::kSubmersionSlowPct(_heroic);
        me->CastCustomSpell(target, SPELL_SUBMERSION, &slow, nullptr, nullptr, true);
        Log("submersion", Acore::StringFormat("target={} slow={}% flood_in={}", target->GetName(), -slow,
            Until(_floodAt)));
    }

    void CastBolt()
    {
        _boltAt = NextDue(_boltAt, Tune::kBoltEveryMs, _now);
        std::vector<Player*> const players = FightPlayers();
        if (players.empty())
            return;
        Player* target = players[RandomIndex(players.size())];
        int32 const amount = int32(DungeonKit::RefFlatOn(me, target, Tune::kBoltPct(_heroic)));
        me->CastCustomSpell(target, SPELL_WATER_BOLT, &amount, nullptr, nullptr, true);
        ++_bolts;
    }

    // ---- looks --------------------------------------------------------------------------------------------------

    // A look at `at` now (when == 0) or at `when` on the fight clock.
    void SummonLook(Vec2 at, float z, uint32 spell, uint32 when)
    {
        if (when > _now)
        {
            _looks.push_back({ at, z, spell, when });
            return;
        }
        if (TempSummon* stalker = me->SummonCreature(NPC_WATER_STALKER, Position(at.x, at.y, z, 0.f),
            TEMPSUMMON_TIMED_DESPAWN, kLookMs))
        {
            stalker->SetReactState(REACT_PASSIVE);
            stalker->CastSpell(stalker, spell, true);
        }
    }

    void UpdateLooks()
    {
        for (auto it = _looks.begin(); it != _looks.end();)
        {
            if (_now < it->when)
            {
                ++it;
                continue;
            }
            Look const look = *it;
            it = _looks.erase(it);
            SummonLook(look.at, look.z, look.spell, 0);
        }
    }

    // ---- descriptor, bookkeeping, cleanup -----------------------------------------------------------------------

    // Boss data (spec "Boss data"): the Hydroling first while the flood casts, before him after it; Submersion a
    // dispel; the Hydroling's walk worth a slow, a root or a stun while the flood casts.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(NPC_HYDROLING, kKillHydrolingInFlood, BossMechanics::Who::Dps,
            BossMechanics::Condition::Phase(PHASE_FLOOD));
        d.targets.emplace_back(NPC_HYDROLING, kKillHydroling, BossMechanics::Who::Dps);
        d.dispels.emplace_back(SPELL_SUBMERSION, kSubmersionDispelPriority);
        d.controls.push_back(BossMechanics::ControlEntry::Kinds(NPC_HYDROLING,
            uint8(BossMechanics::ControlBit(BossMechanics::ControlKind::Slow)
                | BossMechanics::ControlBit(BossMechanics::ControlKind::Root)
                | BossMechanics::ControlBit(BossMechanics::ControlKind::Stun)),
            BossMechanics::kControlFull, BossMechanics::Condition::Phase(PHASE_FLOOD)));
        Mechanic::Describe(me, std::move(d));
    }

    void Track(MechanicHandle handle)
    {
        if (handle)
            _live.push_back(handle);
    }

    std::string Until(uint32 at) const
    {
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    void Log(char const* mechanic, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("{}{}hp={:.1f} t={:.1f}", detail,
            detail.empty() ? "" : " ", me->GetHealthPct(), float(_now) / 1000.f));
    }

    // RB-1: everything of the pull in one place: the registry handles, the spouts, the Hydrolings and looks (his
    // summons), his bars, the players' Riding and Submersion, the clocks and counters, the leash. Safe twice.
    void Cleanup(char const* why)
    {
        bool const was = _engaged;
        _engaged = false;
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        _riptideZone = {};
        RemoveSet(why);
        _thirsty.clear();
        _looks.clear();
        _liveGeysers.clear();
        _lastGeyserAims.clear();
        summons.DespawnAll();
        if (me->IsAlive())
            me->InterruptNonMeleeSpells(false);
        uint32 cleared = 0;
        if (Map* map = me->FindMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                    if (player->HasAura(SPELL_RIDING_THE_SPOUT) || player->HasAura(SPELL_SUBMERSION))
                    {
                        player->RemoveAurasDueToSpell(SPELL_RIDING_THE_SPOUT);
                        player->RemoveAurasDueToSpell(SPELL_SUBMERSION);
                        ++cleared;
                    }
        _flood = {};
        _now = 0;
        _floodAt = 0;
        _submersionAt = 0;
        _geyserAt = 0;
        _riptideAt = 0;
        _boltAt = 0;
        _floods = 0;
        _waves = 0;
        _rides = 0;
        _struck = 0;
        _drunk = 0;
        _hydrolings = 0;
        _geysers = 0;
        _riptides = 0;
        _bolts = 0;
        _arena.Reset();
        if (was || cleared)
            Log("cleanup", Acore::StringFormat("why={} players-cleared={}", why, cleared));
    }

    DungeonKit::ArenaGuard _arena;
    Arena _cavern;
    BossMechanics::SpotBounds _bounds;
    std::vector<MechanicHandle> _live;
    MechanicHandle _riptideZone;
    std::vector<Spout> _set;
    std::vector<Thirst> _thirsty;
    std::vector<Look> _looks;
    std::vector<LiveGeyser> _liveGeysers;
    GuidSet _lastGeyserAims;
    Flood _flood;
    uint32 _setEruptAt = 0;
    uint32 _claimPollMs = 0;
    uint32 _now = 0;
    uint32 _floodAt = 0;
    uint32 _submersionAt = 0;
    uint32 _geyserAt = 0;
    uint32 _riptideAt = 0;
    uint32 _boltAt = 0;
    uint32 _floods = 0;
    uint32 _waves = 0;
    uint32 _rides = 0;
    uint32 _struck = 0;
    uint32 _drunk = 0;
    uint32 _hydrolings = 0;
    uint32 _geysers = 0;
    uint32 _riptides = 0;
    uint32 _bolts = 0;
    bool _heroic = false;
    bool _engaged = false;
};

namespace
{
    boss_hydrospawn_rework* HydrospawnAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_HYDROSPAWN);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_hydrospawn_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Hydrospawn is not running boss_hydrospawn_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_hydrospawn_rework* ai = HydrospawnAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("{}", "Hydrospawn is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("hydrospawn {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_HYDROSPAWN, BOSS_HYDROSPAWN);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_hydrospawn_rework* ai = HydrospawnAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("hydrospawn: {}", ai->DescribeState());
        return true;
    }

    bool HandleFlood(ChatHandler* handler) { return Fire(handler, ACTION_TEST_FLOOD, "flood"); }
    bool HandleGeyser(ChatHandler* handler) { return Fire(handler, ACTION_TEST_GEYSER, "geyser"); }
    bool HandleRiptide(ChatHandler* handler) { return Fire(handler, ACTION_TEST_RIPTIDE, "riptide"); }
    bool HandleSubmersion(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SUBMERSION, "submersion"); }
    bool HandleBolt(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BOLT, "bolt"); }
    bool HandleHydroling(ChatHandler* handler) { return Fire(handler, ACTION_TEST_HYDROLING, "hydroling"); }

    ChatCommandTable const& HydrospawnTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",       HandleInfo,       SEC_GAMEMASTER, Console::No },
            { "state",      HandleState,      SEC_GAMEMASTER, Console::No },
            { "flood",      HandleFlood,      SEC_GAMEMASTER, Console::No },
            { "geyser",     HandleGeyser,     SEC_GAMEMASTER, Console::No },
            { "riptide",    HandleRiptide,    SEC_GAMEMASTER, Console::No },
            { "submersion", HandleSubmersion, SEC_GAMEMASTER, Console::No },
            { "bolt",       HandleBolt,       SEC_GAMEMASTER, Console::No },
            { "hydroling",  HandleHydroling,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_hydrospawn_rework()
{
    RegisterDungeonReworkCreatureAI(boss_hydrospawn_rework, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_hydroling_rework, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss("hydrospawn", HydrospawnTestCommands());
}
