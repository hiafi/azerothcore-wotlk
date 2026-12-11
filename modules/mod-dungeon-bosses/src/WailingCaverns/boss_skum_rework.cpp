/*
 * mod-dungeon-bosses, Wailing Caverns D5: Skum (3674), section 2 (The Winding Chasm), slot 4 (encounter 589), normal at
 * 20 and heroic at 60. Not a dream fight. Build spec: docs/dungeons/wailing-caverns-rework.md "Skum" (S:1049-1201,
 * Build spec 1162-1185), rulings 40-43; HANDOFF s3.5 D5 and its kick, dispel and immunity table, s3.6, s3.8, s3.9 row
 * 6, s7 #19 A (lanes clipped at the wall), #28 A (Chained Bolt kickable), s10. Replaces SmartAI 3674 row 0 (Chained
 * Bolt 6254 on his victim, dropped by rev_skeleton_wailing_caverns.sql; the bolt is re-made as a copy in the slice,
 * rule 84). Bound by apps/dbc-tools source/npcs/wailing_caverns/skum.py (S0's binding extended); numbers in
 * SkumLogic.h, health in WailingCavernsRework.h Health::kSkum; the stalagmite GOs in rev_skum_wailing_caverns.sql.
 *
 *   Static     every player's yards on the room's floor (250 ms samples, DungeonKitStatic.h) as the stack count of
 *              SPELL_STATIC, from 5 s after the pull: normal drains 2 a second standing still, heroic never. At 20 a
 *              discharge: 30% (heroic 50%) and Weakened on the carrier; normal 15% to every player within 8 yd of
 *              them, heroic a bolt jumping 8 yd from the carrier with no limit (25%, each jump 25% more). His own meter
 *              (SPELL_SKUM_STATIC) counts the yards he is dragged (never a Stampede): at 20 he discharges on the room,
 *              15% (heroic 25%), at most once each 15 s on normal. The descriptor's move cost: Static above 12
 *              (normal only, R-C8 B).
 *   Stampede   first at 15 s, every 20 s (10 s under 25%; R-C9 B), a random player on the floor (tank
 *              included), a 2.5 s Physical bar (the paw), the 8 yd lane from him through that player toward the wall
 *              (clipped there, s7 #19 A; at most 15 yd, R-C9 A), fixed at the bar's start; he charges out (18 yd/s),
 *              stops 1 s at the lane's end and runs
 *              back to where he started. A tracked registry Line, out and back: 40% (heroic 60%) and Weakened, once
 *              per pass. Heroic: a stalagmite in his way breaks; the wall impact drops two new ones (U6 B) on 2 s
 *              markers.
 *   Pool       first at 5 s, every 10 s: a 4 yd circle under a random player (one not already in a live pool when
 *              there is one, rule 46) on a 2 s marker: 20% (heroic 50%) and Weakened, then 20 s at 5% (heroic 20%) a
 *              second under a lightning disc. At most 2 live: a third ends the oldest.
 *   Bolt       Chained Bolt: first at 8 s, every 12 s, a 1.8 s Nature cast at a random player (kickable, s7 #28 A;
 *              the descriptor's interrupt), a registry Spread of 8 yd while it casts; it lands on the target and jumps
 *              to the nearest player within 8 yd of the last, 2 jumps (heroic no limit, each 25% more), 15% (30%).
 *   Heroic     Charged: every discharge (a player's or his own) is a stack on him, no cap: +5% damage (the aura on
 *              his melee, the multiplier on every registry hit) and each period 5% shorter. Stalagmites: 3 at the pull,
 *              each holds 60 Static and drains 5 a second within 3 yd (him too); bots above 12 take a drain trip (a
 *              Stack on the nearest clean one, till 2), the bot tank parks him at one (a ParkTogether circle). The Live
 *              Floor: first at 20 s, every 40 s (R-C10 A), three axis-aligned quarters from the room's center on a
 *              4 s warning (the safe quarter drawn blue, never the last one), 60% and Weakened going live, then 30% a
 *              second for 6 s. No Stampede starts while the floor warns or burns; the floor waits for a Stampede
 *              that runs.
 *
 * Every firing logs one INFO line "wailing-caverns-build skum <mechanic> hp=<pct> t=<s> ..."; `.dbtest wailing skum
 * <mechanic>` fires one (stampede, pool, bolt, static, skumstatic, floor, stalactite, charged) and `state` prints the
 * fight.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SkumLogic.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WailingCavernsKit.h"
#include "WailingCavernsRework.h"
#include "WailingCavernsTestCommand.h"
#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace WailingCavernsRework;
using namespace WailingSkum;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char const* const kKey = "skum";
    std::uint32_t constexpr kStalkerLookMs = 3000;
    std::uint32_t constexpr kEmotePaw = 474;    // STATE_READYSPELLOMNI (V: the paw, RISKY on a lizard)
    uint32 constexpr kStalagmiteGoLifeSec = 1800;   // the GO's own timer; the script removes it first

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    Position At(Vec2 p, float z, float o = 0.f)
    {
        return Position(p.x, p.y, z, o);
    }

    uint32 RandomIndex(std::size_t n)
    {
        return n == 0 ? 0 : urand(0, uint32(n - 1));
    }
}

// Skum 3674
struct boss_skum_rework : public BossAI
{
    explicit boss_skum_rework(Creature* creature)
        : BossAI(creature, BOSS_SKUM), _arena(SkumArena(), LeashOptions(kKey)), _bounds(FloorBounds(BOSS_SKUM))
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
        _stampedeAt = Tune::kStampedeFirstMs;
        _poolAt = Tune::kPoolFirstMs;
        _boltAt = Tune::kBoltFirstMs;
        _floorAt = Tune::kFloorFirstMs;
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_SKUM;
        Mechanic::BeginEncounter(me, options);
        Describe();
        Mechanic::NoteNextCastIn(me, SPELL_CHAINED_BOLT, Ms(Tune::kBoltFirstMs));
        _arena.Engage(me);
        if (_heroic)
            PlacePullStalagmites();
        Log("engage", Acore::StringFormat("heroic={} who={}", _heroic ? 1 : 0, who ? who->GetName() : "-"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Log("evade", Acore::StringFormat("reason={} charged={}", uint32(why), _charged));
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71): every reworked boss resets to full on evade
    }

    void JustDied(Unit* killer) override
    {
        Log("death", Acore::StringFormat("killer={} stampedes={} pools={} bolts={} kicked={} discharges={} "
            "skum-discharges={} charged={} floors={}", killer ? killer->GetName() : "-", _stampedes, _pools, _bolts,
            _kicked, _discharges, _skumDischarges, _charged, _floors));
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // The look helpers are scenery: never zoned into the fight (BossAI::JustSummoned would).
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        // Acted on in the next tick, outside the motion master's own update (RB-19).
        if (type != POINT_MOTION_TYPE)
            return;
        bool const out = id == kPointLaneEnd && _run.phase == RunPhase::Out;
        bool const back = id == kPointLaneHome && _run.phase == RunPhase::Back;
        if (out || back)
            _run.arrived = true;
    }

    // Chained Bolt's bar finished: it lands on its target and jumps.
    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (spell && spell->Id == SPELL_CHAINED_BOLT)
            ResolveBolt();
    }

    // A kick (the reward: no hit), or anything else that ended the bar.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell)
            return;
        if (spell->Id == SPELL_CHAINED_BOLT && !_boltTarget.IsEmpty())
        {
            ++_kicked;
            Log("bolt-stopped", Acore::StringFormat("target={} kicked={}", _boltName, _kicked));
            EndBoltBar();
        }
        // The paw cannot be kicked (InterruptFlags 0); a stun or a silence that still ends it: he charges anyway
        // (rule 15: the lane is drawn, so it lands).
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_STAMPEDE:
                _stampedeAt = _now;
                break;
            case ACTION_TEST_POOL:
                _poolAt = _now;
                break;
            case ACTION_TEST_BOLT:
                _boltAt = _now;
                break;
            case ACTION_TEST_STATIC:
                for (auto& [guid, charge] : _static)
                    charge.Set(DungeonKit::StaticMeter::Tune::kDischargeAt - 1.f);
                break;
            case ACTION_TEST_SKUM_STATIC:
                _skumStatic.Set(DungeonKit::StaticMeter::Tune::kDischargeAt - 1.f);
                _skumDischargeAt = 0;
                _skumDischargedOnce = false;
                break;
            case ACTION_TEST_FLOOR:
                if (_heroic)
                    _floorAt = _now;
                break;
            case ACTION_TEST_STALACTITE:
                if (_heroic)
                    DropStalactite("test");
                break;
            case ACTION_TEST_CHARGED:
                if (_heroic)
                    AddCharged("test");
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
            case DATA_TEST_STAMPEDES:
                return _stampedes;
            case DATA_TEST_POOLS:
                return _pools;
            case DATA_TEST_BOLTS:
                return _bolts;
            case DATA_TEST_KICKED:
                return _kicked;
            case DATA_TEST_DISCHARGES:
                return _discharges + _skumDischarges;
            case DATA_TEST_CHARGED:
                return _charged;
            case DATA_TEST_STALAGMITES:
                return uint32(_stalagmites.size());
            default:
                return 0;
        }
    }

    // `.dbtest wailing skum state`.
    std::string DescribeState() const
    {
        return Acore::StringFormat("engaged={} heroic={} now={} run={} | stampede in {} pool in {} bolt in {} "
            "floor in {} ({}) | stampedes={} pools={} live-pools={} bolts={} kicked={} discharges={} "
            "skum-discharges={} skum-static={} charged={} stalagmites={} falling={} trips={} carriers={} "
            "trip-no-clean={}",
            _engaged ? 1 : 0,
            _heroic ? 1 : 0, _now, uint32(_run.phase), Until(_stampedeAt), Until(_poolAt), Until(_boltAt),
            _heroic ? Until(_floorAt) : std::string("-"), FloorPhaseName(), _stampedes, _pools, _poolRecs.size(),
            _bolts, _kicked, _discharges, _skumDischarges, _skumStatic.Shown(), _charged, _stalagmites.size(),
            _falling.size(), _onTrip.size(), StaticCarriers(), _tripNoClean);
    }

    void UpdateAI(uint32 diff) override
    {
        WailingCavernsRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his room, or nobody in it for 10 s: evading
        if (!_engaged)
            return;

        // The fight clock, the meters, the run and the lasting shapes move every tick, cast bar or not.
        _now += diff;
        CheckCornered();
        UpdateStatic(diff);
        UpdateRun();
        UpdatePools();
        if (_heroic)
        {
            UpdateFalling();
            UpdateFloor();
            UpdateTripsAndPark(diff);
            ReassertCharged(diff);
        }
        CheckBoltBar();
        if (_run.phase != RunPhase::None)
            return;     // the paw and the runs are his: no bolt, no swing
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;

        if (_now >= _stampedeAt && StampedeMayStart(FloorActive()) && StartStampede(nullptr))
            return;
        if (_now >= _boltAt && StartBolt(nullptr))
            return;
        DoMeleeAttackIfReady();
    }

private:
    enum class RunPhase : uint8
    {
        None = 0,
        Paw = 1,
        Out = 2,
        Wall = 3,
        Back = 4,
    };

    enum class FloorPhase : uint8
    {
        None = 0,
        Warn = 1,
        Live = 2,
    };

    struct Run
    {
        RunPhase phase = RunPhase::None;
        Lane lane;
        float fromZ = 0.f;
        float endZ = 0.f;
        uint32 phaseEndAt = 0;      // the paw's end, the wall's end, or a run's watchdog
        bool arrived = false;
        std::string target;
        MechanicHandle line;
    };

    struct PoolRec
    {
        Vec2 at;
        float z = 0.f;
        uint32 landAt = 0;
        uint32 endAt = 0;
        bool landed = false;
        MechanicHandle land;
        MechanicHandle linger;
        ObjectGuid disc;
    };

    struct Stalagmite
    {
        Vec2 at;
        float z = 0.f;
        float left = Tune::kStalagmiteHolds;
        ObjectGuid go;
        MechanicHandle drain;
        GuidSet carriers;
        uint32 drainAt = 0;         // when its Stack was registered (re-registered before its life runs out)
    };

    struct Falling
    {
        Vec2 at;
        float z = 0.f;
        uint32 landAt = 0;
        MechanicHandle marker;
        ObjectGuid ceiling;
    };

    // ---- logs ------------------------------------------------------------------------------------------------------

    void Log(char const* mechanic, std::string const& detail = {}) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("hp={:.0f} t={:.1f} {}",
            me->GetHealthPct(), float(_now) / 1000.f, detail));
    }

    std::string Until(uint32 at) const
    {
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    char const* FloorPhaseName() const
    {
        switch (_floor)
        {
            case FloorPhase::Warn:
                return "floor-warn";
            case FloorPhase::Live:
                return "floor-live";
            default:
                return "floor-off";
        }
    }

    // ---- picks (rule 5: on the room's floor, in its z band; s7 #30 h: the tank included) ---------------------------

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

    std::vector<Player*> FloorPlayers() const
    {
        std::vector<Player*> out;
        for (Player* player : FightPlayers())
            if (OnRoomFloor(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        return out;
    }

    Player* RandomFloorPlayer() const
    {
        std::vector<Player*> const pool = FloorPlayers();
        return pool.empty() ? nullptr : pool[RandomIndex(pool.size())];
    }

    float Multiplier() const
    {
        return _heroic ? ChargedMultiplier(_charged) : 1.f;
    }

    uint32 Period(uint32 baseMs)
    {
        if (!_heroic)
            return baseMs;
        if (!_periodFloorLogged && ChargedPeriodFloored(baseMs, _charged))
        {
            _periodFloorLogged = true;
            Log("charged-period-floor", Acore::StringFormat("charged={} base={} floor={} (rule 48: technical)",
                _charged, baseMs, Tune::kChargedPeriodFloorMs));
        }
        return ChargedPeriod(baseMs, _charged);
    }

    std::optional<float> FloorZ(Vec2 p) const
    {
        static DungeonKit::Arena const arena = SkumArena();
        float const z = me->GetMap()->GetHeight(me->GetPhaseMask(), p.x, p.y, arena.ZMax(), true,
            arena.ZMax() - arena.ZMin());
        if (z <= INVALID_HEIGHT + 1.f || !OnRoomFloor(p, z))
            return std::nullopt;
        return z;
    }

    // Rule 82: the room's floor cells with `clearYd`, kept to those with a vmap floor in the z band (read once a pull).
    std::vector<Vec2> const& ValidCells(float clearYd)
    {
        std::vector<Vec2>& cache = clearYd >= Tune::kStalactiteYd ? _cells4 : _cells3;
        if (cache.empty())
        {
            uint32 dropped = 0;
            for (Vec2 const& c : FloorCells(clearYd))
            {
                if (FloorZ(c))
                    cache.push_back(c);
                else
                    ++dropped;
            }
            Log("floor-cells", Acore::StringFormat("clear={:.0f} cells={} no-floor={}", clearYd, cache.size(),
                dropped));
        }
        return cache;
    }

    std::vector<Vec2> StalagmiteSpots(bool withFalling) const
    {
        std::vector<Vec2> out;
        for (Stalagmite const& s : _stalagmites)
            out.push_back(s.at);
        if (withFalling)
            for (Falling const& f : _falling)
                out.push_back(f.at);
        return out;
    }

    // ---- Static -----------------------------------------------------------------------------------------------------

    void UpdateStatic(uint32 diff)
    {
        if (_now < Tune::kStaticGraceMs)
            return;     // walking in and taking a spot is free
        _staticElapsed += diff;
        if (_staticElapsed < Tune::kStaticSampleMs)
            return;
        uint32 const sample = _staticElapsed;
        _staticElapsed = 0;
        DungeonKit::StaticMeter::Rules const rules = StaticRules(_heroic);

        std::vector<Player*> const players = FightPlayers();
        for (auto it = _static.begin(); it != _static.end();)
        {
            bool const present = std::any_of(players.begin(), players.end(),
                [&it](Player const* p) { return p->GetGUID() == it->first; });
            if (present)
            {
                ++it;
                continue;
            }
            if (Player* gone = ObjectAccessor::GetPlayer(*me, it->first))
                gone->RemoveAurasDueToSpell(SPELL_STATIC, me->GetGUID());
            _onTrip.erase(it->first);
            it = _static.erase(it);
        }
        std::vector<std::pair<Player*, uint32>> discharged;     // with the meter shown before the sample
        for (Player* player : players)
        {
            DungeonKit::StaticMeter::Charge& charge = _static[player->GetGUID()];
            Vec2 const at = DungeonKit::PlaneOf(player);
            uint32 const before = charge.Shown();
            if (!OnRoomFloor(at, player->GetPositionZ()))
                charge.Forget();    // off the floor the meter holds; the first sample back starts where they stand
            else if (charge.Step(at, sample, rules))
                discharged.emplace_back(player, before);
            else if (_heroic)
                DrainAt(charge, at, Tune::kDrainYd, sample);
            ShowStatic(player, charge.Shown());
        }
        for (auto const& [player, before] : discharged)
            PlayerDischarge(player, before);

        // His own: the yards he is dragged, never a Stampede (the run is skipped and forgotten).
        if (_run.phase != RunPhase::None)
            _skumStatic.Forget();
        else if (_skumStatic.Step(DungeonKit::PlaneOf(me), sample, rules))
            SkumDischarge();
        else if (_heroic)
            DrainAt(_skumStatic, DungeonKit::PlaneOf(me), Tune::kDrainYd + Tune::kSkumBoundingYd, sample);
        ShowSkumStatic();
        CrumbleSpent();
    }

    // Heroic: the nearest live stalagmite within `reachYd` takes its share of the meter.
    void DrainAt(DungeonKit::StaticMeter::Charge& charge, Vec2 at, float reachYd, uint32 sample)
    {
        if (charge.Value() <= 0.f || _stalagmites.empty())
            return;
        std::optional<std::size_t> const near = NearestWithin(StalagmiteSpots(false), at, reachYd);
        if (!near)
            return;
        Stalagmite& s = _stalagmites[*near];
        float const take = DungeonKit::StaticMeter::DrainSpotTake(s.left, charge.Value(), Tune::kDrainPerSec, sample);
        charge.Drain(take);
        s.left -= take;
    }

    // Rule 25: the count on the player is the meter's, every sample; the aura's short life is refreshed while it shows.
    void ShowStatic(Player* player, uint32 shown)
    {
        uint32 const have = DungeonKit::Stacks(player, SPELL_STATIC, me->GetGUID());
        if (have != shown)
            DungeonKit::AddStacks(player, SPELL_STATIC, int32(shown) - int32(have), me, Tune::kStackLimit);
        else if (shown > 0)
            if (Aura* aura = player->GetAura(SPELL_STATIC, me->GetGUID()))
                if (aura->GetDuration() < aura->GetMaxDuration() / 2)
                    aura->RefreshDuration();
    }

    void ShowSkumStatic()
    {
        uint32 const shown = _skumStatic.Shown();
        uint32 const have = DungeonKit::Stacks(me, SPELL_SKUM_STATIC, me->GetGUID());
        if (have != shown)
            DungeonKit::AddStacks(me, SPELL_SKUM_STATIC, int32(shown) - int32(have), me, Tune::kStackLimit);
    }

    void LookAt(Vec2 p, float z, uint32 spellId)
    {
        if (TempSummon* stalker = me->SummonCreature(NPC_SKUM_STALKER, At(p, z), TEMPSUMMON_TIMED_DESPAWN,
            kStalkerLookMs))
        {
            stalker->SetReactState(REACT_PASSIVE);
            stalker->CastSpell(stalker, spellId, true);
        }
    }

    DungeonKit::RegistryHitSpec HitSpec(float pct, uint32 spellId, uint32 tag, bool weakened) const
    {
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;         // rule 17: the tank row on the tank
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = spellId;
        spec.weakened = weakened;
        spec.tag = tag;
        return spec;
    }

    // A player's discharge: the carrier (Weakened) and the bolt (DischargeBolt: normal 8 yd round them, heroic the
    // chain from them). `staticBefore`: the carrier's meter before the sample that set it off (the log only).
    void PlayerDischarge(Player* carrier, uint32 staticBefore)
    {
        ++_discharges;
        std::vector<Player*> const players = FloorPlayers();
        std::vector<ChainNode> nodes;
        std::size_t carrierIndex = players.size();
        for (std::size_t i = 0; i < players.size(); ++i)
        {
            nodes.push_back({ players[i]->GetGUID().GetRawValue(), DungeonKit::PlaneOf(players[i]) });
            if (players[i] == carrier)
                carrierIndex = i;
        }
        float const mult = Multiplier();
        float const pct = Tune::kDischargePct(_heroic) * mult;
        Track(DungeonKit::RegistryHit(me, GuidSet{ carrier->GetGUID() }, HitSpec(pct, SPELL_DISCHARGE_HIT,
            TAG_DISCHARGE, true)));
        std::string names;
        for (BoltHit const& b : DischargeBolt(nodes, carrierIndex, _heroic))
        {
            Player* struck = players[b.node];
            Track(DungeonKit::RegistryHit(me, GuidSet{ struck->GetGUID() }, HitSpec(b.pct * mult,
                SPELL_DISCHARGE_BOLT_HIT, TAG_DISCHARGE, false)));
            names += Acore::StringFormat(" {}:{:.1f}", struck->GetName(), b.pct * mult);
        }
        LookAt(DungeonKit::PlaneOf(carrier), carrier->GetPositionZ(), SPELL_DISCHARGE_LOOK);
        Log("discharge", Acore::StringFormat("carrier={} static={} trip={} pct={:.1f} count={} bolt:{}",
            carrier->GetName(), staticBefore, _onTrip.count(carrier->GetGUID()) ? 1 : 0, pct, _discharges,
            names.empty() ? std::string(" -") : names));
        if (_heroic)
            AddCharged("discharge");
    }

    // His own discharge: the room (a group failure, capped on normal).
    void SkumDischarge()
    {
        if (!SkumDischargeAllowed(_heroic, _now, _skumDischargeAt, _skumDischargedOnce))
        {
            Log("skum-discharge-capped", Acore::StringFormat("last={} (rule 81: normal group failures capped)",
                _skumDischargeAt));
            return;
        }
        ++_skumDischarges;
        _skumDischargeAt = _now;
        _skumDischargedOnce = true;
        float const pct = Tune::kSkumDischargePct(_heroic) * Multiplier();
        GuidSet all;
        for (Player* player : FightPlayers())
            all.insert(player->GetGUID());
        if (!all.empty())
            Track(DungeonKit::RegistryHit(me, all, HitSpec(pct, SPELL_SKUM_DISCHARGE_HIT, TAG_SKUM_DISCHARGE, false)));
        LookAt(DungeonKit::PlaneOf(me), me->GetPositionZ(), SPELL_DISCHARGE_LOOK);
        Log("skum-discharge", Acore::StringFormat("pct={:.1f} players={} count={}", pct, all.size(),
            _skumDischarges));
        if (_heroic)
            AddCharged("skum-discharge");
    }

    uint32 StaticCarriers() const
    {
        uint32 n = 0;
        for (auto const& [guid, charge] : _static)
            if (charge.Shown() > 0)
                ++n;
        return n;
    }

    // ---- Charged (heroic) -------------------------------------------------------------------------------------------

    void AddCharged(char const* why)
    {
        ++_charged;
        if (_charged == Tune::kStackLimit)
            Log("charged-ceiling", "the client's counter shows 255; the multiplier keeps counting (rule 48)");
        _chargedReassertMs = 0;
        ReassertCharged(0);
        Log("charged", Acore::StringFormat("why={} stacks={} mult={:.2f}", why, _charged, Multiplier()));
    }

    // Rule 25: his Charged stacks are the count (capped at the client's 255), every second and on every change.
    void ReassertCharged(uint32 diff)
    {
        _chargedReassertMs += diff;
        if (diff > 0 && _chargedReassertMs < Tune::kReassertMs)
            return;
        _chargedReassertMs = 0;
        uint32 const want = std::min(_charged, Tune::kStackLimit);
        uint32 const have = DungeonKit::Stacks(me, SPELL_CHARGED, me->GetGUID());
        if (have != want)
            DungeonKit::AddStacks(me, SPELL_CHARGED, int32(want) - int32(have), me, Tune::kStackLimit);
    }

    // ---- Stampede ---------------------------------------------------------------------------------------------------

    bool StartStampede(Player* forced)
    {
        Player* target = forced ? forced : RandomFloorPlayer();
        if (!target)
        {
            _stampedeAt = _now + Tune::kBarRetryMs;
            return false;
        }
        Vec2 const from = DungeonKit::PlaneOf(me);
        std::optional<Lane> lane = PlanLane(from, DungeonKit::PlaneOf(target), me->GetOrientation());
        if (lane)
        {
            // The vmap's first collision on the way (a rock the hull missed): the lane stops there (s7 #19 A).
            float const rel = lane->bearing - me->GetOrientation();
            Position const hit = me->GetFirstCollisionPosition(lane->length, rel);
            lane = ClipLane(*lane, me->GetExactDist2d(hit.GetPositionX(), hit.GetPositionY()));
            if (lane->length < Tune::kLaneMinYd)
                lane.reset();
        }
        if (!lane)
        {
            _stampedeAt = _now + Tune::kBarRetryMs;
            if (!_noLaneLogged)     // R-1-S m6: once a cycle, not every retry
                Log("stampede-no-lane", Acore::StringFormat("target={} (retried each second, logged once)",
                    target->GetName()));
            _noLaneLogged = true;
            return false;
        }
        me->StopMoving();
        SpellCastResult const result = me->CastSpell(me, SPELL_STAMPEDE_PAW, false);
        if (result != SPELL_CAST_OK)
        {
            _stampedeAt = _now + Tune::kBarRetryMs;     // rule 15: a refused bar is retried
            Log("stampede-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _stampedeAt = NextDue(_stampedeAt, Period(StampedePeriod(_heroic, me->GetHealthPct(), 0)), _now);
        _noLaneLogged = false;
        ++_stampedes;
        me->SetCombatMovement(false);
        me->GetMotionMaster()->Clear();
        me->SetFacingTo(lane->bearing);
        me->SetUInt32Value(UNIT_NPC_EMOTESTATE, kEmotePaw);
        me->CastSpell(me, SPELL_DUST_LOOK, true);

        _run = Run();
        _run.phase = RunPhase::Paw;
        _run.lane = *lane;
        _run.fromZ = me->GetPositionZ();
        _run.endZ = FloorZ(lane->end).value_or(me->GetPositionZ());
        _run.phaseEndAt = _now + Tune::kPawMs;
        _run.target = target->GetName();

        float const pct = Tune::kStampedePct(_heroic) * Multiplier();
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(At(lane->from, _run.fromZ, lane->bearing)),
            BossMechanics::Anchor(At(lane->end, _run.endZ, lane->bearing)), Tune::kLaneWidthYd, Ms(Tune::kPawMs));
        ref.Projectile(Tune::kChargeSpeed).ProjectileUnit(me).OutAndBack(Ms(Tune::kWallPauseMs)).Damage(pct)
            .TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_STAMPEDE_HIT).Weakened().Within(_bounds)
            .Tag(TAG_STAMPEDE);
        _run.line = ref.Handle();
        Track(_run.line);
        Log("stampede", Acore::StringFormat("count={} target={} tank={} lane={:.1f} bearing={:.2f} pct={:.1f} "
            "next_in={}", _stampedes, _run.target, target == me->GetVictim() ? 1 : 0, lane->length, lane->bearing,
            pct, _stampedeAt - _now));
        return true;
    }

    void UpdateRun()
    {
        switch (_run.phase)
        {
            case RunPhase::None:
                return;
            case RunPhase::Paw:
                if (_now < _run.phaseEndAt || me->FindCurrentSpellBySpellId(SPELL_STAMPEDE_PAW))
                    return;
                me->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0);
                StartLeg(RunPhase::Out);
                return;
            case RunPhase::Out:
            case RunPhase::Back:
                BreakInLane();
                if (!_run.arrived && _now < _run.phaseEndAt)
                    return;
                if (!_run.arrived)
                    FinishLegByTeleport();
                _run.arrived = false;
                if (_run.phase == RunPhase::Out)
                    AtTheWall();
                else
                    EndStampede("home");
                return;
            case RunPhase::Wall:
                if (_now >= _run.phaseEndAt)
                    StartLeg(RunPhase::Back);
                return;
        }
    }

    void StartLeg(RunPhase leg)
    {
        bool const out = leg == RunPhase::Out;
        Vec2 const dest = out ? _run.lane.end : _run.lane.from;
        float const destZ = out ? _run.endZ : _run.fromZ;
        float const yd = DungeonKit::Distance(DungeonKit::PlaneOf(me), dest);
        _run.phase = leg;
        _run.arrived = false;
        _run.phaseEndAt = _now + RunMs(yd) + Tune::kRunSlackMs;
        me->CastSpell(me, SPELL_STAMPEDE_LOOK, true);
        me->GetMotionMaster()->MoveCharge(dest.x, dest.y, destZ, Tune::kChargeSpeed, out ? kPointLaneEnd
            : kPointLaneHome);
    }

    // LESSONS A.2 #11: a run that does not arrive is finished by a teleport (logged).
    void FinishLegByTeleport()
    {
        bool const out = _run.phase == RunPhase::Out;
        Vec2 const dest = out ? _run.lane.end : _run.lane.from;
        float const z = out ? _run.endZ : _run.fromZ;
        Log("stampede-teleport", Acore::StringFormat("leg={} off={:.1f}", out ? "out" : "back",
            DungeonKit::Distance(DungeonKit::PlaneOf(me), dest)));
        me->GetMotionMaster()->Clear();
        me->NearTeleportTo(dest.x, dest.y, z, _run.lane.bearing);
    }

    void AtTheWall()
    {
        me->StopMoving();
        _run.phase = RunPhase::Wall;
        _run.phaseEndAt = _now + Tune::kWallPauseMs;
        me->CastSpell(me, SPELL_DUST_LOOK, true);
        Log("stampede-wall", Acore::StringFormat("at=({:.1f}, {:.1f})", me->GetPositionX(), me->GetPositionY()));
        if (_heroic)
            for (uint32 n = 0; n < Tune::kStalactitesPerImpact; ++n)
                DropStalactite("wall");     // U6 B: two per impact, each 6 yd from the live and falling ones
    }

    // R-1-S m3: Cornered takes hold on the first tick under 25%, not at the next scheduling (a Stampede already due a
    // full 20 s out is pulled in to one Cornered period), once a pull.
    void CheckCornered()
    {
        if (_cornered || me->GetHealthPct() >= Tune::kCorneredBelowPct)
            return;
        _cornered = true;
        uint32 const was = _stampedeAt;
        _stampedeAt = CorneredDue(_stampedeAt, _now, Period(StampedePeriod(_heroic, me->GetHealthPct(), 0)));
        Log("cornered", Acore::StringFormat("stampede_in={} (was {})", Until(_stampedeAt), Until(was)));
    }

    void EndStampede(char const* why)
    {
        if (_run.phase == RunPhase::None)
            return;
        me->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0);
        _run.phase = RunPhase::None;
        _run.arrived = false;
        _skumStatic.Forget();       // the run never counts: the next sample starts where he stands
        me->SetCombatMovement(true);
        if (Unit* victim = me->GetVictim())
            me->GetMotionMaster()->MoveChase(victim);
        Log("stampede-end", why);
    }

    // Heroic: a stalagmite his body reaches inside the lane shatters (either pass).
    void BreakInLane()
    {
        if (!_heroic || _stalagmites.empty())
            return;
        float const along = AlongLane(_run.lane, DungeonKit::PlaneOf(me));
        for (std::size_t i = _stalagmites.size(); i-- > 0;)
            if (BreaksStalagmite(_run.lane, _stalagmites[i].at, along))
                RemoveStalagmite(i, "trampled");
    }

    // ---- Sparking Pool ----------------------------------------------------------------------------------------------

    void UpdatePools()
    {
        if (_now >= _poolAt)
            StartPool(nullptr);
        for (std::size_t i = _poolRecs.size(); i-- > 0;)
        {
            PoolRec& rec = _poolRecs[i];
            if (!rec.landed && _now >= rec.landAt)
                LandPool(rec);
            if (rec.landed && _now >= rec.endAt)
            {
                EndPool(rec);
                _poolRecs.erase(_poolRecs.begin() + i);
            }
        }
    }

    // Rule 46: a player standing in no live pool first; none such, anyone on the floor.
    Player* PoolTarget() const
    {
        std::vector<Player*> const all = FloorPlayers();
        std::vector<Player*> clear;
        for (Player* p : all)
        {
            bool inPool = false;
            for (PoolRec const& rec : _poolRecs)
                if (DungeonKit::Distance(rec.at, DungeonKit::PlaneOf(p)) <= Tune::kPoolRadiusYd)
                    inPool = true;
            if (!inPool)
                clear.push_back(p);
        }
        std::vector<Player*> const& from = clear.empty() ? all : clear;
        return from.empty() ? nullptr : from[RandomIndex(from.size())];
    }

    void StartPool(Player* forced)
    {
        Player* target = forced ? forced : PoolTarget();
        _poolAt = NextDue(_poolAt, Period(Tune::kPoolEveryMs), _now);
        if (!target)
            return;
        while (_poolRecs.size() >= Tune::kPoolMaxLive)
        {
            EndPool(_poolRecs.front());
            _poolRecs.erase(_poolRecs.begin());
            Log("pool-oldest-ended", Acore::StringFormat("max={}", Tune::kPoolMaxLive));
        }
        ++_pools;
        PoolRec rec;
        rec.at = DungeonKit::PlaneOf(target);
        rec.z = target->GetPositionZ();
        rec.landAt = _now + Tune::kPoolWarnMs;
        rec.endAt = rec.landAt + Tune::kPoolLifeMs;
        float const pct = Tune::kPoolPct(_heroic) * Multiplier();
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(At(rec.at, rec.z)), Tune::kPoolRadiusYd,
            Ms(Tune::kPoolWarnMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_POOL_HIT).Weakened().Within(_bounds)
            .Tag(TAG_SPARKING_POOL);
        rec.land = ref.Handle();
        Track(rec.land);
        _poolRecs.push_back(rec);
        Log("pool", Acore::StringFormat("count={} under={} pct={:.1f} live={}", _pools, target->GetName(), pct,
            _poolRecs.size()));
    }

    void LandPool(PoolRec& rec)
    {
        rec.landed = true;
        float const pct = Tune::kPoolTickPct(_heroic) * Multiplier();
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(At(rec.at, rec.z)), Tune::kPoolRadiusYd,
            Ms(Tune::kPoolTickMs));
        ref.Persistent(Ms(Tune::kPoolLifeMs - Tune::kPoolTickMs), Ms(Tune::kPoolTickMs)).Damage(pct).TankDamage(pct)
            .School(SPELL_SCHOOL_NATURE).Spell(SPELL_POOL_LINGER).NoFillTimer().Within(_bounds).Tag(TAG_SPARKING_POOL);
        rec.linger = ref.Handle();
        Track(rec.linger);
        if (TempSummon* disc = me->SummonCreature(NPC_SPARK_DISC, At(rec.at, rec.z), TEMPSUMMON_TIMED_DESPAWN,
            Tune::kPoolLifeMs + 500))
        {
            disc->SetReactState(REACT_PASSIVE);
            rec.disc = disc->GetGUID();
        }
    }

    void EndPool(PoolRec const& rec)
    {
        if (rec.land)
            Mechanic::Cancel(me, rec.land);
        if (rec.linger)
            Mechanic::Cancel(me, rec.linger);
        if (Creature* disc = ObjectAccessor::GetCreature(*me, rec.disc))
            disc->DespawnOrUnsummon();
    }

    // ---- Chained Bolt -----------------------------------------------------------------------------------------------

    bool StartBolt(Player* forced)
    {
        Player* target = forced ? forced : RandomFloorPlayer();
        if (!target)
        {
            _boltAt = _now + Tune::kBarRetryMs;
            return false;
        }
        SpellCastResult const result = me->CastSpell(target, SPELL_CHAINED_BOLT, false);
        if (result != SPELL_CAST_OK)
        {
            _boltAt = _now + Tune::kBarRetryMs;     // a Nature lockout or a silence: again in a second (rule 15)
            Log("bolt-refused", Acore::StringFormat("target={} result={}", target->GetName(), uint32(result)));
            return false;
        }
        _boltAt = NextDue(_boltAt, Period(Tune::kBoltEveryMs), _now);
        ++_bolts;
        _boltTarget = target->GetGUID();
        _boltName = target->GetName();
        MechanicRef ref = Mechanic::Spread(me, Tune::kBoltJumpYd, Ms(Tune::kBoltCastMs));
        ref.Within(_bounds).Tag(TAG_CHAINED_BOLT);
        _boltSpread = ref.Handle();
        Track(_boltSpread);
        Mechanic::NoteNextCastIn(me, SPELL_CHAINED_BOLT, Ms(_boltAt - _now));
        Log("bolt", Acore::StringFormat("count={} target={} tank={} next_in={}", _bolts, _boltName,
            target == me->GetVictim() ? 1 : 0, _boltAt - _now));
        return true;
    }

    // The bar ended with neither callback (LESSONS A.2 #5): the spread goes, nothing lands.
    void CheckBoltBar()
    {
        if (_boltTarget.IsEmpty() || me->FindCurrentSpellBySpellId(SPELL_CHAINED_BOLT))
            return;
        Log("bolt-lost", Acore::StringFormat("target={} (the bar ended without landing)", _boltName));
        EndBoltBar();
    }

    void EndBoltBar()
    {
        if (_boltSpread)
            Mechanic::Cancel(me, _boltSpread);
        _boltSpread = {};
        _boltTarget.Clear();
    }

    void ResolveBolt()
    {
        Unit* first = _boltTarget.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*me, _boltTarget);
        std::string const firstName = _boltName;
        EndBoltBar();
        Player* target = first ? first->ToPlayer() : nullptr;
        if (!CountsAsPlayer(target))
        {
            Log("bolt-fizzled", Acore::StringFormat("target={} (gone before the bar ended)", firstName));
            return;
        }
        std::vector<Player*> players{ target };
        for (Player* player : FloorPlayers())
            if (player != target)
                players.push_back(player);
        std::vector<ChainNode> nodes;
        for (Player* player : players)
            nodes.push_back({ player->GetGUID().GetRawValue(), DungeonKit::PlaneOf(player) });
        std::vector<std::size_t> const order = ChainOrder(nodes, 0, Tune::kBoltJumpYd, Tune::kBoltMaxJumps(_heroic));
        float const mult = Multiplier();
        std::string names;
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            Player* struck = players[order[i]];
            float const pct = ChainHitPct(i, Tune::kBoltPct(_heroic), Tune::kBoltGrowth(_heroic)) * mult;
            Track(DungeonKit::RegistryHit(me, GuidSet{ struck->GetGUID() }, HitSpec(pct, SPELL_CHAINED_BOLT_HIT,
                TAG_CHAINED_BOLT, false)));
            names += Acore::StringFormat(" {}:{:.1f}", struck->GetName(), pct);
        }
        Log("bolt-landed", Acore::StringFormat("target={} jumps={}:{}", firstName,
            order.empty() ? 0 : order.size() - 1, names));
    }

    // ---- Heroic stalagmites -----------------------------------------------------------------------------------------

    void PlacePullStalagmites()
    {
        Vec2 const skum = DungeonKit::PlaneOf(me);
        std::vector<Vec2> const& cells = ValidCells(Tune::kDrainYd);
        for (uint32 n = 0; n < Tune::kStalagmitesAtPull; ++n)
        {
            std::vector<Vec2> const placed = StalagmiteSpots(false);
            std::optional<Vec2> const at = PickCell(cells, [&](Vec2 c)
            {
                return DungeonKit::Distance(c, skum) >= Tune::kPullFromSkumYd
                    && ApartFromAll(c, placed, Tune::kPullApartYd);
            }, RandomIndex);
            if (!at)
            {
                Log("stalagmite-no-spot", Acore::StringFormat("pull n={}", n));
                continue;
            }
            SpawnStalagmite(*at, "pull");
        }
    }

    void SpawnStalagmite(Vec2 at, char const* why)
    {
        Stalagmite s;
        s.at = at;
        s.z = FloorZ(at).value_or(me->GetPositionZ());
        if (GameObject* go = me->SummonGameObject(GO_STALAGMITE, at.x, at.y, s.z, frand(0.f, DungeonKit::kTwoPi),
            0.f, 0.f, 0.f, 0.f, kStalagmiteGoLifeSec))
            s.go = go->GetGUID();
        _stalagmites.push_back(s);
        Log("stalagmite", Acore::StringFormat("why={} at=({:.1f}, {:.1f}) live={}", why, at.x, at.y,
            _stalagmites.size()));
    }

    void RemoveStalagmite(std::size_t i, char const* why)
    {
        Stalagmite& s = _stalagmites[i];
        if (s.drain)
            Mechanic::Cancel(me, s.drain);
        if (GameObject* go = ObjectAccessor::GetGameObject(*me, s.go))
            go->DespawnOrUnsummon();
        LookAt(s.at, s.z, SPELL_DUST_LOOK);
        Log("stalagmite-gone", Acore::StringFormat("why={} at=({:.1f}, {:.1f}) left={:.0f} live={}", why, s.at.x,
            s.at.y, s.left, _stalagmites.size() - 1));
        bool const parked = _parkAt && DungeonKit::Distance(*_parkAt, s.at) < 0.1f;
        _stalagmites.erase(_stalagmites.begin() + i);
        if (parked)
            CancelPark();
    }

    void CrumbleSpent()
    {
        for (std::size_t i = _stalagmites.size(); i-- > 0;)
            if (_stalagmites[i].left <= 0.01f)
                RemoveStalagmite(i, "spent");
    }

    // One new stalagmite at a marked spot (a wall impact calls it twice, U6 B; rule 82: uniform over floor cells with
    // 4 yd clear, 6 yd from the live and falling ones; a fallback over any floor cell is logged).
    void DropStalactite(char const* why)
    {
        if (_stalagmites.size() + _falling.size() >= Tune::kStalagmiteCeiling)
        {
            Log("stalactite-ceiling", Acore::StringFormat("live={} falling={} (rule 48: technical)",
                _stalagmites.size(), _falling.size()));
            return;
        }
        std::vector<Vec2> const others = StalagmiteSpots(true);
        auto apart = [&others](Vec2 c) { return ApartFromAll(c, others, Tune::kNewApartYd); };
        std::optional<Vec2> at = PickCell(ValidCells(Tune::kStalactiteYd), apart, RandomIndex);
        if (!at)
        {
            at = PickCell(ValidCells(Tune::kDrainYd), [](Vec2) { return true; }, RandomIndex);
            Log("stalactite-fallback", "no cell 6 yd from the others: any floor cell");
        }
        if (!at)
            return;
        Falling f;
        f.at = *at;
        f.z = FloorZ(*at).value_or(me->GetPositionZ());
        f.landAt = _now + Tune::kStalactiteWarnMs;
        float const pct = Tune::kStalactitePct * Multiplier();
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(At(f.at, f.z)), Tune::kStalactiteYd,
            Ms(Tune::kStalactiteWarnMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_STALACTITE_HIT).Weakened()
            .Within(_bounds).Tag(TAG_FALLING_STALACTITE);
        f.marker = ref.Handle();
        Track(f.marker);
        if (GameObject* go = me->SummonGameObject(GO_FALLING_STALACTITE, f.at.x, f.at.y,
            f.z + Tune::kStalactiteShowHeightYd, frand(0.f, DungeonKit::kTwoPi), 0.f, 0.f, 0.f, 0.f,
            Tune::kStalactiteWarnMs / 1000 + 2))
            f.ceiling = go->GetGUID();
        _falling.push_back(f);
        Log("stalactite", Acore::StringFormat("why={} at=({:.1f}, {:.1f}) pct={:.1f}", why, f.at.x, f.at.y, pct));
    }

    void UpdateFalling()
    {
        for (std::size_t i = _falling.size(); i-- > 0;)
        {
            Falling const f = _falling[i];
            if (_now < f.landAt)
                continue;
            _falling.erase(_falling.begin() + i);
            if (GameObject* go = ObjectAccessor::GetGameObject(*me, f.ceiling))
                go->DespawnOrUnsummon();
            LookAt(f.at, f.z, SPELL_STALACTITE_LOOK);
            SpawnStalagmite(f.at, "fell");
        }
    }

    // What covers a stalagmite for a trip now: the floor's lit quarters, pools, stalactite markers, the Stampede.
    TripCovers Covers() const
    {
        TripCovers covers;
        if (FloorActive())
            covers.safeQuarter = _safeQuarter;
        for (PoolRec const& rec : _poolRecs)
            covers.pools.push_back(rec.at);
        for (Falling const& f : _falling)
            covers.falling.push_back(f.at);
        if (_run.phase != RunPhase::None)
            covers.lane = _run.lane;
        return covers;
    }

    // Every second: the drain trips (a Stack on each player's nearest clean stalagmite, above 12 till 2; none clean:
    // no Stack that second, the trip holds) and the tank's park beside one (bots only; G1-B's drill row 6).
    void UpdateTripsAndPark(uint32 diff)
    {
        _tripCheckMs += diff;
        if (_tripCheckMs < Tune::kTripCheckMs)
            return;
        _tripCheckMs = 0;
        std::vector<Vec2> const spots = StalagmiteSpots(false);
        TripCovers const covers = Covers();
        std::vector<GuidSet> carriers(_stalagmites.size());
        for (Player* player : FloorPlayers())
        {
            ObjectGuid const guid = player->GetGUID();
            auto it = _static.find(guid);
            uint32 const shown = it == _static.end() ? 0 : it->second.Shown();
            auto trip = _onTrip.find(guid);
            bool const was = trip != _onTrip.end();
            bool on = was;
            if (on && (TripEnds(shown) || spots.empty()))
                on = false;
            else if (!on && TripStarts(shown, _heroic) && !spots.empty())
                on = true;
            if (!on)
            {
                if (was)
                {
                    Log("trip-end", Acore::StringFormat("{} static={} took={:.1f}", player->GetName(), shown,
                        float(_now - trip->second) / 1000.f));
                    _onTrip.erase(trip);
                }
                continue;
            }
            Vec2 const at = DungeonKit::PlaneOf(player);
            float const reach = _heroic ? TripReachYd(shown) : std::numeric_limits<float>::max();     // R-C3 D
            std::optional<std::size_t> const near = NearestClean(spots, at, covers, reach);
            if (!was)
            {
                _onTrip.emplace(guid, _now);
                Log("trip-start", near ? Acore::StringFormat("{} static={} stal=({:.1f}, {:.1f}) d={:.1f}",
                    player->GetName(), shown, spots[*near].x, spots[*near].y, DungeonKit::Distance(spots[*near], at))
                    : Acore::StringFormat("{} static={} stal=none reach={:.1f}", player->GetName(), shown,
                        _heroic ? TripReachYd(shown) : -1.f));
            }
            if (near)
                carriers[*near].insert(guid);
            else
                ++_tripNoClean;
        }
        for (std::size_t i = 0; i < _stalagmites.size(); ++i)
        {
            Stalagmite& s = _stalagmites[i];
            bool const expiring = s.drain && _now + 2000 >= s.drainAt + Tune::kTripStackLifeMs;
            if (carriers[i] == s.carriers && !expiring)
                continue;
            if (s.drain)
                Mechanic::Cancel(me, s.drain);
            s.drain = {};
            s.carriers = carriers[i];
            if (s.carriers.empty())
                continue;
            BossMechanics::Eligibility who;
            who.carriers = s.carriers;
            MechanicRef ref = Mechanic::Stack(me, BossMechanics::Anchor(At(s.at, s.z)), Tune::kDrainYd,
                Ms(Tune::kTripStackWarnMs));
            ref.Persistent(Ms(Tune::kTripStackLifeMs), Ms(Tune::kTripCheckMs)).Eligible(who).NoFillTimer()
                .Color(BossMechanics::Color::Blue).Within(_bounds).Tag(TAG_DRAIN);
            s.drain = ref.Handle();
            s.drainAt = _now;
            Track(s.drain);
            Log("drain-trip", Acore::StringFormat("at=({:.1f}, {:.1f}) carriers={} left={:.0f}", s.at.x, s.at.y,
                s.carriers.size(), s.left));
        }
        UpdatePark();
    }

    // The tank parks him beside the stalagmite nearest him (one in the safe quarter while the floor warns or burns).
    // R-1-S M2: while he paws, runs or stands at the wall, the spot is measured from where the run comes home
    // (lane.from), not from his body, so the tank holds its place and never follows the run. CLEAR6 bug 4: the park
    // holds while its stalagmite lives and is eligible, unless another is kParkSwitchGainYd nearer (ParkSwitches).
    void UpdatePark()
    {
        Vec2 const skum = _run.phase != RunPhase::None ? _run.lane.from : DungeonKit::PlaneOf(me);
        std::optional<Vec2> best;
        float bestD = 0.f;
        std::optional<float> currentD;
        for (Stalagmite const& s : _stalagmites)
        {
            if (FloorActive() && QuarterOf(s.at) != _safeQuarter)
                continue;
            float const d = DungeonKit::Distance(skum, s.at);
            if (_parkAt && DungeonKit::Distance(*_parkAt, s.at) < 0.1f)
                currentD = d;
            if (!best || d < bestD)
            {
                best = s.at;
                bestD = d;
            }
        }
        if (!best)
        {
            CancelPark();
            return;
        }
        if (!ParkSwitches(currentD, bestD))
        {
            best = *_parkAt;
            bestD = *currentD;
        }
        bool const expiring = _park && _now + 2000 >= _parkRegisteredAt + Tune::kParkLifeMs;
        if (_parkAt && DungeonKit::Distance(*_parkAt, *best) < 0.1f && !expiring)
            return;
        CancelPark();
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        float const z = FloorZ(*best).value_or(me->GetPositionZ());
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(At(*best, z)), Tune::kParkYd,
            Ms(Tune::kParkLifeMs));
        // ParkTogether (CP-21): the tank stands in the circle with him, so its own trip can take this stalagmite.
        ref.ParkTogether(me).NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(TAG_PARK);
        _park = ref.Handle();
        _parkAt = *best;
        _parkRegisteredAt = _now;
        Log("park", Acore::StringFormat("at=({:.1f}, {:.1f}) from={:.1f}", best->x, best->y, bestD));
    }

    void CancelPark()
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = {};
        _parkAt.reset();
    }

    // ---- Heroic Live Floor ------------------------------------------------------------------------------------------

    bool FloorActive() const
    {
        return _floor != FloorPhase::None;
    }

    void UpdateFloor()
    {
        switch (_floor)
        {
            case FloorPhase::None:
                if (_now >= _floorAt && FloorMayStart(_run.phase != RunPhase::None))
                    StartFloor();
                return;
            case FloorPhase::Warn:
                if (_now >= _floorLiveAt)
                    FloorGoesLive();
                return;
            case FloorPhase::Live:
                if (_now >= _floorEndAt)
                {
                    _floor = FloorPhase::None;
                    Log("floor-end", Acore::StringFormat("safe={}", _safeQuarter));
                }
                return;
        }
    }

    Position QuarterApex(std::uint32_t quarter) const
    {
        float const z = FloorZ(kRoomCenter).value_or(me->GetPositionZ());
        return At(kRoomCenter, z, QuarterBearing(quarter));
    }

    void StartFloor()
    {
        ++_floors;
        _floorAt = NextDue(_floorAt, Period(Tune::kFloorEveryMs), _now);
        _safeQuarter = NextSafeQuarter(_lastSafe, RandomIndex);
        _lastSafe = _safeQuarter;
        _floor = FloorPhase::Warn;
        _floorLiveAt = _now + Tune::kFloorWarnMs;
        _floorEndAt = _floorLiveAt + Tune::kFloorLiveMs;
        float const length = FloorConeLength();
        float const pct = Tune::kFloorPct * Multiplier();
        for (std::uint32_t q = 0; q < kQuarters; ++q)
        {
            BossMechanics::ZoneSpec const cone = BossMechanics::Shapes::Cone(BossMechanics::Anchor(QuarterApex(q)),
                90.f, length);
            MechanicRef ref = Mechanic::Zone(me, cone, Ms(Tune::kFloorWarnMs));
            if (q == _safeQuarter)
                ref.Decoy().Color(BossMechanics::Color::Blue);     // drawn only: the way to go (bots never see it)
            else
                ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_LIVE_FLOOR_HIT).Weakened()
                    .Within(_bounds).Tag(TAG_LIVE_FLOOR);
            Track(ref.Handle());
        }
        Log("floor", Acore::StringFormat("count={} safe={} pct={:.1f} next_in={}", _floors, _safeQuarter, pct,
            _floorAt - _now));
    }

    void FloorGoesLive()
    {
        _floor = FloorPhase::Live;
        float const length = FloorConeLength();
        float const pct = Tune::kFloorTickPct * Multiplier();
        for (std::uint32_t q = 0; q < kQuarters; ++q)
        {
            if (q == _safeQuarter)
                continue;
            BossMechanics::ZoneSpec const cone = BossMechanics::Shapes::Cone(BossMechanics::Anchor(QuarterApex(q)),
                90.f, length);
            MechanicRef ref = Mechanic::Zone(me, cone, Ms(Tune::kFloorTickMs));
            ref.Persistent(Ms(Tune::kFloorLiveMs - Tune::kFloorTickMs), Ms(Tune::kFloorTickMs)).Damage(pct)
                .TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_LIVE_FLOOR_BURN).NoFillTimer()
                .Within(_bounds).Tag(TAG_LIVE_FLOOR);
            Track(ref.Handle());
        }
        Log("floor-live", Acore::StringFormat("safe={} pct={:.1f}", _safeQuarter, pct));
    }

    // ---- descriptor, bookkeeping, cleanup ---------------------------------------------------------------------------

    // Boss data (S "Boss data"; the kick table): Chained Bolt is the interrupt (a reward on normal, expected on
    // heroic; caster 0: the heroic copy has another entry). Nothing is dispelled (Static cannot be). The move cost:
    // Static above 12 on normal (S "Move cost: Static above 12"); none on heroic (R-C8 B).
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.interrupts.emplace_back(0u, uint32(SPELL_CHAINED_BOLT), Tune::kBoltKickPriority, Ms(Tune::kBoltEveryMs));
        if (Tune::kMoveCostOn(_heroic))
            d.moveCosts.emplace_back(uint32(SPELL_STATIC), Tune::kMoveCostAbove);
        Mechanic::Describe(me, std::move(d));
    }

    void Track(MechanicHandle handle)
    {
        if (handle)
            _live.push_back(handle);
    }

    // RB-1: everything of the pull in one place: the registry handles, the run and its movement, the pools and their
    // discs, the stalagmites, the falling pieces, the floor, every player's Static, his meter and Charged, the
    // clocks, the counters and the leash.
    void Cleanup(char const* why)
    {
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        bool const was = _engaged;
        if (_run.phase != RunPhase::None)
        {
            me->GetMotionMaster()->Clear();
            me->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0);
        }
        _run = Run();
        me->SetCombatMovement(true);
        for (PoolRec const& rec : _poolRecs)
            EndPool(rec);
        _poolRecs.clear();
        for (Stalagmite const& s : _stalagmites)
            if (GameObject* go = ObjectAccessor::GetGameObject(*me, s.go))
                go->DespawnOrUnsummon();
        _stalagmites.clear();
        for (Falling const& f : _falling)
            if (GameObject* go = ObjectAccessor::GetGameObject(*me, f.ceiling))
                go->DespawnOrUnsummon();
        _falling.clear();
        _park = {};
        _parkAt.reset();
        _parkRegisteredAt = 0;
        _onTrip.clear();
        _tripCheckMs = 0;
        _tripNoClean = 0;
        _boltSpread = {};
        _boltTarget.Clear();
        _boltName.clear();
        uint32 cleared = 0;
        if (Map* map = me->FindMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                    if (player->HasAura(SPELL_STATIC))
                    {
                        player->RemoveAurasDueToSpell(SPELL_STATIC);
                        ++cleared;
                    }
        me->RemoveAurasDueToSpell(SPELL_SKUM_STATIC);
        me->RemoveAurasDueToSpell(SPELL_CHARGED);
        _static.clear();
        _skumStatic = DungeonKit::StaticMeter::Charge();
        _staticElapsed = 0;
        _cells3.clear();
        _cells4.clear();
        _floor = FloorPhase::None;
        _floorLiveAt = 0;
        _floorEndAt = 0;
        _safeQuarter = kQuarters;
        _lastSafe = kQuarters;
        _engaged = false;
        _now = 0;
        _stampedeAt = 0;
        _poolAt = 0;
        _boltAt = 0;
        _floorAt = 0;
        _charged = 0;
        _chargedReassertMs = 0;
        _periodFloorLogged = false;
        _cornered = false;
        _noLaneLogged = false;
        _skumDischargeAt = 0;
        _skumDischargedOnce = false;
        _stampedes = 0;
        _pools = 0;
        _bolts = 0;
        _kicked = 0;
        _discharges = 0;
        _skumDischarges = 0;
        _floors = 0;
        _arena.Reset();
        summons.DespawnAll();
        if (was || cleared)
            Log("cleanup", Acore::StringFormat("why={} static-cleared={}", why, cleared));
    }

    DungeonKit::ArenaGuard _arena;
    BossMechanics::SpotBounds _bounds;
    std::vector<MechanicHandle> _live;
    std::unordered_map<ObjectGuid, DungeonKit::StaticMeter::Charge> _static;
    DungeonKit::StaticMeter::Charge _skumStatic;
    Run _run;
    std::vector<PoolRec> _poolRecs;
    std::vector<Stalagmite> _stalagmites;
    std::vector<Falling> _falling;
    std::vector<Vec2> _cells3;
    std::vector<Vec2> _cells4;
    std::unordered_map<ObjectGuid, uint32> _onTrip;     // the players on a drain trip, by its start (_now)
    MechanicHandle _park;
    std::optional<Vec2> _parkAt;
    MechanicHandle _boltSpread;
    ObjectGuid _boltTarget;
    std::string _boltName;
    FloorPhase _floor = FloorPhase::None;
    std::uint32_t _safeQuarter = kQuarters;
    std::uint32_t _lastSafe = kQuarters;
    uint32 _floorLiveAt = 0;
    uint32 _floorEndAt = 0;
    uint32 _parkRegisteredAt = 0;
    uint32 _tripCheckMs = 0;
    uint32 _tripNoClean = 0;        // player-seconds on a trip with no clean stalagmite (the state line)
    uint32 _now = 0;
    uint32 _stampedeAt = 0;
    uint32 _poolAt = 0;
    uint32 _boltAt = 0;
    uint32 _floorAt = 0;
    uint32 _staticElapsed = 0;
    uint32 _charged = 0;
    uint32 _chargedReassertMs = 0;
    uint32 _skumDischargeAt = 0;
    uint32 _stampedes = 0;
    uint32 _pools = 0;
    uint32 _bolts = 0;
    uint32 _kicked = 0;
    uint32 _discharges = 0;
    uint32 _skumDischarges = 0;
    uint32 _floors = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _skumDischargedOnce = false;
    bool _periodFloorLogged = false;
    bool _cornered = false;
    bool _noLaneLogged = false;
};

namespace
{
    boss_skum_rework* SkumAI(ChatHandler* handler)
    {
        Creature* boss = WailingCavernsTest::FindBoss(handler, NPC_SKUM);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_skum_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Skum does not run boss_skum_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_skum_rework* ai = SkumAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Skum is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("skum {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return WailingCavernsTest::ShowBossInfo(handler, NPC_SKUM, BOSS_SKUM);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_skum_rework* ai = SkumAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("skum: {}", ai->DescribeState());
        return true;
    }

    bool HandleStampede(ChatHandler* handler) { return Fire(handler, ACTION_TEST_STAMPEDE, "stampede"); }
    bool HandlePool(ChatHandler* handler) { return Fire(handler, ACTION_TEST_POOL, "pool"); }
    bool HandleBolt(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BOLT, "bolt"); }
    bool HandleStatic(ChatHandler* handler) { return Fire(handler, ACTION_TEST_STATIC, "static"); }
    bool HandleSkumStatic(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SKUM_STATIC, "skumstatic"); }
    bool HandleFloor(ChatHandler* handler) { return Fire(handler, ACTION_TEST_FLOOR, "floor (heroic)"); }
    bool HandleStalactite(ChatHandler* handler) { return Fire(handler, ACTION_TEST_STALACTITE, "stalactite (heroic)"); }
    bool HandleCharged(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CHARGED, "charged (heroic)"); }

    ChatCommandTable const& SkumTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",       HandleInfo,       SEC_GAMEMASTER, Console::No },
            { "state",      HandleState,      SEC_GAMEMASTER, Console::No },
            { "stampede",   HandleStampede,   SEC_GAMEMASTER, Console::No },
            { "pool",       HandlePool,       SEC_GAMEMASTER, Console::No },
            { "bolt",       HandleBolt,       SEC_GAMEMASTER, Console::No },
            { "static",     HandleStatic,     SEC_GAMEMASTER, Console::No },
            { "skumstatic", HandleSkumStatic, SEC_GAMEMASTER, Console::No },
            { "floor",      HandleFloor,      SEC_GAMEMASTER, Console::No },
            { "stalactite", HandleStalactite, SEC_GAMEMASTER, Console::No },
            { "charged",    HandleCharged,    SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_skum_rework()
{
    RegisterDungeonReworkCreatureAI(boss_skum_rework, WailingCavernsRework::kInstanceScriptName);
    WailingCavernsTest::RegisterBoss("skum", SkumTestCommands());
}
