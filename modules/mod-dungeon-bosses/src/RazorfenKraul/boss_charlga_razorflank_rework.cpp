/*
 * mod-dungeon-bosses, Razorfen Kraul D8: Charlga Razorflank (4421), slot 4 (encounter 443, the run's end), normal at
 * 27, heroic at 60, and the hard mode's host (CharlgaFight.h; the package is D8H's charlga_hard_mode.cpp). Build spec:
 * docs/dungeons/razorfen-kraul-rework.md "Charlga Razorflank" (S:974-1171), rulings 27-30; HANDOFF s3.5 D8 and its kick
 * table, s3.6, s3.8, s3.9 rows 9 and 10, s7 #7, #8, #20, #31, #32, #35. Bound by apps/dbc-tools
 * source/npcs/razorfen_kraul/charlga_razorflank.py (S0's binding, her spells, the pool 301891 and the stain stalker
 * 301892); numbers and rules in CharlgaLogic.h; health RazorfenKraulRework.h Health::kCharlga.
 *
 *   Pull        s7 #20 A: she walks down from her platform to the ramp's foot (S0's Walker, her own speed, no casts on
 *               the way) and never goes back; the arena is the hall and the ramp.
 *   Pools       Blood of Agamaggan: a wave every 15 s from 10 s (one pool, two from 50%) rising over 3 s 20 to 35 yd
 *               from her on the hall floor (rules 82, 88; one CleanSpot). A standing pool is a held Soak (the kit's
 *               DwellSoaks: 3 s, count 1, fewest Boar God's Blood first, tag 830, healers within tank reach). She
 *               walks to the nearest standing pool at 5 yd/s (Thirst on her: the bots' slow window) and drinks for 2 s
 *               (a bar that must land). Her drink: Swollen +1 (cap 5 normal, none heroic), Renew 5% / 8% (Magic: the
 *               purge reward), the yell. A player's drink (the dwell): Boar God's Blood +1 for the fight.
 *   Burn        every 3 s each player's blood burns 1.5% / 2.5% a stack (unavoidable).
 *   Chain Bolt  a 2.5 s Nature bar at the player nearest a standing pool (else a random player, the tank included),
 *               every 10 s from 6 s: 20% / 40% to the target, then up to 2 jumps (one more every 2 Swollen) to the
 *               nearest players within 8 yd for 20% / 40% and Weakened (tag 835); the bots spread 8 yd from the target
 *               during the cast (tag 834). Kickable: the reward. A stack makes a player take 25% more.
 *   Purity      every 25 s from 20 s (5 s later when nobody has drunk), a 3 s Holy bar and the yell: a 6 yd flare on
 *               every drinker (a registry Spread, SelfTrigger on the blood: 30% / 60% and Weakened to others, tags
 *               831 / 843), the drinker's price 5% / 8% a stack at the landing.
 *   Heroic      every drink leaves a 3 yd stain (one PuddleField, players only, 20% a second, tag 840; not a Risen's
 *               tainted drink); Stir the Blood every 20 s from 15 s, a 2 s bar: a 5 yd splash on every stain (50%
 *               and Weakened, tag 842); a Purity flare touching a stain splashes it at once (tag 841). The tank's
 *               park leads her out of a stain (836). The one field also holds D8H's Plague patches (AddFloorPatch)
 *               and grows the stains in its stage 3 (GrowStains): the park, the splash and the CleanSpot read it.
 *   Hard mode   the instance's DATA_HARD_MODE_PULL: D8H's package (CharlgaFight.h), 520,000 health, the LethalGuard
 *               fall and the rise.
 *
 * Every firing logs one INFO line "razorfen-kraul-build charlga <mechanic> hp=<pct> t=<s> ..."; `.dbtest kraul charlga
 * <mechanic>` fires one (pool, bolt, purity, stir, seek, blood) and `state` prints the fight. Mirrored stock code
 * (AGENTS.md credit rule): none.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "CharlgaFight.h"
#include "CharlgaLogic.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "DungeonKitSoaks.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;
using namespace RazorfenKraulCharlga;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "charlga";

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    uint32 RandomIndex(std::size_t n)
    {
        return n == 0 ? 0 : urand(0, uint32(n - 1));
    }

    // The Dire Maul hard mode health set (taragaman_hard_mode precedent): Reset's SelectLevel undoes it.
    void SetCreatureHealth(Creature* creature, uint32 health)
    {
        if (!creature || !health || !creature->IsAlive())
            return;
        creature->SetCreateHealth(health);
        creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
        creature->UpdateMaxHealth();
        creature->SetHealth(creature->GetMaxHealth());
    }

    DungeonKit::BarSpec constexpr kBoltBar{ .spell = SPELL_CHAIN_BOLT, .tag = BAR_CHAIN_BOLT, .name = "chain-bolt",
        .kickable = true, .retryMs = Tune::kBarRetryMs };
    DungeonKit::BarSpec constexpr kPurityBar{ .spell = SPELL_PURITY, .tag = BAR_PURITY, .name = "purity",
        .retryMs = Tune::kBarRetryMs };
    DungeonKit::BarSpec constexpr kDrinkBar{ .spell = SPELL_DRINK, .tag = BAR_DRINK, .name = "drink",
        .retryMs = Tune::kBarRetryMs };
    DungeonKit::BarSpec constexpr kStirBar{ .spell = SPELL_STIR, .tag = BAR_STIR, .name = "stir",
        .retryMs = Tune::kBarRetryMs };
}

// Charlga Razorflank 4421
struct boss_charlga_razorflank_rework : public BossAI, public CharlgaFight
{
    explicit boss_charlga_razorflank_rework(Creature* creature)
        : BossAI(creature, BOSS_CHARLGA), _arena(CharlgaArena(), LeashOptions(kKey)),
          _bounds(FloorBounds(BOSS_CHARLGA)), _clean(BOSS_CHARLGA), _stainField(Ms(Tune::kStainTickMs)),
          _bars(kLogDungeon, kKey), _numbers(NumbersFor(false))
    {
    }

    // The AI of `boss` when it runs this script (lambdas keep the boss's guid only).
    static boss_charlga_razorflank_rework* From(WorldObject const* ref, ObjectGuid boss)
    {
        if (!ref)
            return nullptr;
        Creature* creature = ObjectAccessor::GetCreature(*ref, boss);
        if (!creature || !creature->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_charlga_razorflank_rework*>(creature->AI());
    }

    // FindCharlgaFight: the fight is live from her pull to the encounter's end.
    bool Live() const
    {
        return _engaged;
    }

    void Reset() override
    {
        Cleanup("reset", false);
        _Reset();
        _arena.Reset();
        RestoreBody();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull", false);     // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _numbers = NumbersFor(_heroic);
        _engaged = true;
        _poolAt = Tune::kPoolFirstMs;
        _boltAt = Tune::kBoltFirstMs;
        _purityAt = Tune::kPurityFirstMs;
        _stirAt = _heroic ? Tune::kStirFirstMs : 0;
        _burnAt = Tune::kBurnEveryMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_CHARLGA;
        Mechanic::BeginEncounter(me, options);

        // The instance decided at slot 4 IN_PROGRESS (BossAI's engage above) whether this pull is the hard mode and
        // lit the loot bit; D8 builds D8H's package here (s3.7).
        bool const armed = instance && instance->GetData(DATA_HARD_MODE_PULL) != 0;
        if (armed)
        {
            _package = CreateCharlgaHardMode(*this);
            if (_package)
            {
                SetCreatureHealth(me, Health::kOurNewAllies);
                _bodyChanged = true;
                _guard.Reset();
                _guard.Arm();
                _thresholds = _package->HealthThresholds();
            }
            else
                DungeonKit::LogMechanic(kLogDungeon, "allies", "no-package", "the pull is the plain heroic");
        }
        Describe();
        Mechanic::NoteNextCastIn(me, SPELL_CHAIN_BOLT, Ms(Tune::kBoltFirstMs));
        _arena.Engage(me);
        OnBossPull(me, kKey, armed);
        Talk(TEXT_AGGRO);
        StartDescent();
        Log("engage", Acore::StringFormat("heroic={} hardmode={} who={} descending={}", _heroic ? 1 : 0,
            _package ? 1 : 0, who ? who->GetName() : "-", _descending ? 1 : 0));
        if (_package)
            _package->OnEngage(*this);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Log("evade", Acore::StringFormat("reason={} pools={} drinks={}/{} swollen={} kicked={}", uint32(why),
            _poolsRisen, _playerDrinks, _bossDrinks, _swollen, _kicked));
        Cleanup("evade", false);
        _arena.Reset();
        RestoreBody();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(TEXT_DEATH);
        Log("death", Acore::StringFormat("killer={} pools={} drinks={}/{}/{} swollen={} bolts={} kicked={} "
            "purities={} stirs={} stains={} risen={}", killer ? killer->GetName() : "-", _poolsRisen, _playerDrinks,
            _bossDrinks, _addDrinks, _swollen, _bolts, _kicked, _purities, _stirs, _stains.size(), _risen ? 1 : 0));
        _arena.Reset();
        _bars.Reset();
        BossAI::JustDied(killer);
        Cleanup("death", true);
    }

    void KilledUnit(Unit* victim) override
    {
        if (victim && victim->IsPlayer() && _now >= _killLineAt)
        {
            Talk(TEXT_KILL);
            _killLineAt = _now + Tune::kKillLineCooldownMs;
        }
    }

    // The pools and stalkers are scenery: never zoned into the fight (BossAI::JustSummoned would); the SummonSet keeps
    // them (rule 87). The package's adds are zoned by Summon.
    void JustSummoned(Creature* /*summon*/) override
    {
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (summon)
            _stalkers.Remove(summon->GetGUID());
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

    // The hard mode's fall (s7 #7 A): the guard clamps the first lethal hit and every later one until Rise; the fall
    // itself runs at the next tick (never inside the damage path).
    void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (!_package || !_engaged)
            return;
        if (_fallen)
        {
            damage = 0;
            return;
        }
        _guard.Intercept(me, damage, [this]() { _fallPending = true; });
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_POOL:
                _poolAt = _now;
                break;
            case ACTION_TEST_BOLT:
                _boltAt = _now;
                break;
            case ACTION_TEST_PURITY:
                _purityAt = _now;
                break;
            case ACTION_TEST_STIR:
                if (_heroic)
                    _stirAt = _now;
                break;
            case ACTION_TEST_SEEK:
                TrySeek();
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
            case DATA_TEST_POOLS_RISEN:
                return _poolsRisen;
            case DATA_TEST_POOLS_LIVE:
                return uint32(_pools.size());
            case DATA_TEST_SWOLLEN:
                return _swollen;
            case DATA_TEST_PLAYER_DRINKS:
                return _playerDrinks;
            case DATA_TEST_BOSS_DRINKS:
                return _bossDrinks;
            case DATA_TEST_KICKED:
                return _kicked;
            case DATA_TEST_STAINS:
                return uint32(_stains.size());
            case DATA_TEST_FALLEN:
                return _fallen ? 1 : 0;
            default:
                return 0;
        }
    }

    // `.dbtest kraul charlga state`.
    std::string DescribeState() const
    {
        uint32 standing = 0;
        for (PoolRec const& p : _pools)
            standing += p.standing ? 1 : 0;
        uint32 stacks = 0;
        for (auto const& [guid, n] : _blood)
            stacks += n;
        std::string text = Acore::StringFormat("engaged={} heroic={} hard={} stage={} now={} swollen={} fallen={} "
            "descending={} walk={} drink={} | pool in {} bolt in {} purity in {} stir in {} | pools={} (standing {}) "
            "risen={} stains={} drinks p/b/a={}/{}/{} bolts={} kicked={} purities={} stirs={} blood={} players/{} "
            "stacks park={}", _engaged ? 1 : 0, _heroic ? 1 : 0, _package ? 1 : 0, _stage, _now, _swollen,
            _fallen ? 1 : 0, _descending ? 1 : 0, _walkPool, _drinkPool, Until(_poolAt), Until(_boltAt),
            Until(_purityAt), _heroic ? Until(_stirAt) : std::string("-"), _pools.size(), standing, _poolsRisen,
            _stains.size(), _playerDrinks, _bossDrinks, _addDrinks, _bolts, _kicked, _purities, _stirs, _blood.size(),
            stacks, _park ? 1 : 0);
        if (_package)
            text += " | " + _package->Describe();
        return text;
    }

    // `.dbtest kraul charlga blood`: one stack on `player` (the GM's test of the burn and Purity).
    uint32 TestBlood(Player* player)
    {
        return _engaged && player ? AddBlood(player, 1) : 0;
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before the victim update
        if (_fallen || _fallPending)
        {
            UpdateFallen(diff);     // a body never picks a victim (the kit's HeldBody rule)
            return;
        }
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off her arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        // The clock, the walk, the pools, the stains, the burn and the park move every tick, cast bar or not.
        _now += diff;
        _walker.Update(me, diff);
        UpdatePools(diff);
        UpdateStains(diff);
        UpdateBurn();
        UpdatePark(diff);
        UpdateThresholds();
        if (_package)
            _package->OnUpdate(*this, diff);
        if (_fallen || _fallPending || !_engaged)
            return;
        if (!_descending && _now >= _poolAt && Allowed(CharlgaCast::Pool))
            PoolWave();

        if (auto r = _bars.Check(me))      // every tick, before the gate (rule 86)
            OnBarEnded(*r);
        if (_bars.Busy(me) || _descending)
            return;

        if (_drinkPool && StartDrink())
            return;
        if (!_drinkPool && !_walker.Active())
            TrySeek();
        if (_now >= _purityAt && Allowed(CharlgaCast::Purity) && StartPurity())
            return;
        if (_heroic && _now >= _stirAt && Allowed(CharlgaCast::Stir) && StartStir())
            return;
        if (_now >= _boltAt && Allowed(CharlgaCast::ChainBolt) && StartBolt())
            return;
        if (!_bars.Busy(me) && !_walker.Active() && !_drinkPool)
            DoMeleeAttackIfReady();
    }

    // ---- CharlgaFight (the hard mode's view, CharlgaFight.h) ------------------------------------------------------

    Creature* Boss() override { return me; }
    InstanceScript* Instance() override { return instance; }
    bool Heroic() const override { return _heroic; }
    bool HardMode() const override { return _package != nullptr; }
    uint64 ClockMs() const override { return _now; }

    // The players of the fight (rule 5: the tank included, rule 93).
    std::vector<Player*> FightPlayers() override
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

    uint32 Stage() const override { return _stage; }

    void SetStage(uint32 stage, char const* why) override
    {
        if (stage == _stage)
            return;
        uint32 const from = _stage;
        _stage = stage;
        Log("stage", Acore::StringFormat("from={} to={} why={}", from, stage, why ? why : "-"));
        if (_package)
            _package->OnStage(*this, from, stage);
    }

    CharlgaNumbers& Numbers() override { return _numbers; }

    std::vector<Patch> Pools() const override
    {
        std::vector<Patch> out;
        out.reserve(_pools.size());
        for (PoolRec const& p : _pools)
            out.push_back(PatchOf(p));
        return out;
    }

    std::vector<Patch> Stains() const override
    {
        std::vector<Patch> out;
        out.reserve(_stains.size());
        for (StainRec const& s : _stains)
            out.push_back(PatchOf(s));
        return out;
    }

    uint32 AddPool(Position const& at, float radius, bool tainted) override
    {
        if (_pools.size() >= Tune::kMaxPools)
        {
            Log("pool-capped", Acore::StringFormat("max={}", Tune::kMaxPools));
            return 0;
        }
        TempSummon* pool = me->SummonCreature(NPC_POOL, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!pool)
            return 0;
        pool->SetReactState(REACT_PASSIVE);
        PoolRec rec;
        rec.id = ++_nextPatch;
        rec.stalker = pool->GetGUID();
        rec.at = at;
        rec.radius = radius;
        rec.tainted = tainted;
        rec.standAt = _now + Tune::kPoolRiseMs;
        rec.fullScale = pool->GetObjectScale() * radius / Tune::kPoolRadiusYd;     // the template's scale is r 3
        pool->SetObjectScale(rec.fullScale * Tune::kPoolRiseFrom);
        _stalkers.Add(pool);
        _pools.push_back(rec);
        ++_poolsRisen;
        Log("pool", Acore::StringFormat("id={} at=({:.1f}, {:.1f}, {:.1f}) r={:.1f} tainted={} live={} from_her={:.1f}",
            rec.id, at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), radius, tainted ? 1 : 0, _pools.size(),
            me->GetExactDist2d(at.GetPositionX(), at.GetPositionY())));
        if (_package)
            _package->OnPoolAdded(*this, PatchOf(rec));
        return rec.id;
    }

    uint32 AddStain(Position const& at, float radius) override
    {
        if (_stains.size() >= Tune::kMaxStains)
        {
            Log("stain-capped", Acore::StringFormat("max={}", Tune::kMaxStains));
            return 0;
        }
        DungeonKit::PuddleSpec spec;
        spec.radius = radius;
        spec.armAfter = Ms(Tune::kStainArmMs);
        spec.life = Milliseconds(0);
        spec.color = BossMechanics::Color::Red;
        spec.tag = TAG_STAIN;
        DungeonKit::PuddleSet::AddResult const added = _stainField.Add(me, at, spec);
        if (!added.id)
            return 0;
        StainRec rec;
        rec.id = ++_nextPatch;
        rec.puddle = added.id;
        rec.at = at;
        rec.radius = radius;
        if (TempSummon* stalker = me->SummonCreature(NPC_STAIN, at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            stalker->SetReactState(REACT_PASSIVE);
            stalker->SetObjectScale(stalker->GetObjectScale() * radius / Tune::kStainRadiusYd);
            _stalkers.Add(stalker);
            rec.stalker = stalker->GetGUID();
        }
        _stains.push_back(rec);
        Log("stain", Acore::StringFormat("id={} at=({:.1f}, {:.1f}) live={}", rec.id, at.GetPositionX(),
            at.GetPositionY(), _stains.size()));
        if (_package)
            _package->OnStainAdded(*this, PatchOf(rec));
        return rec.id;
    }

    bool ClearPool(uint32 id, char const* why) override
    {
        auto it = std::find_if(_pools.begin(), _pools.end(), [id](PoolRec const& p) { return p.id == id; });
        if (it == _pools.end())
            return false;
        PoolRec const rec = *it;
        _pools.erase(it);
        _soaks.CancelOn(me, rec.stalker);
        if (Creature* pool = ObjectAccessor::GetCreature(*me, rec.stalker))
            pool->DespawnOrUnsummon();
        if (_walkPool == id)
        {
            _walker.Stop(me);
            EndWalk();
        }
        if (_drinkPool == id)
        {
            if (_drinking == id)
                _bars.Cancel(me);
            FinishDrink(why);
        }
        Log("pool-clear", Acore::StringFormat("id={} why={} live={}", id, why ? why : "-", _pools.size()));
        if (_package)
            _package->OnPoolCleared(*this, id, why);
        return true;
    }

    bool Drink(uint32 id, Unit* drinker) override
    {
        PoolRec const* rec = FindPool(id);
        if (!rec)
            return false;
        Patch const pool = PatchOf(*rec);
        if (_package)
            _package->OnDrink(*this, pool, Drinker::Add, drinker);
        ++_addDrinks;
        Log("drink-add", Acore::StringFormat("pool={} by={} tainted={}", id, drinker ? drinker->GetName() : "-",
            pool.tainted ? 1 : 0));
        // R-1-C m3: a Risen's tainted drink makes an Abomination and no stain (S:1097-1100 names the stain only for
        // its pure drink)
        AfterDrink(pool, "add", !pool.tainted);
        return true;
    }

    // Rules 82, 88: a hall-floor spot 20 to 35 yd from her (from the ramp's foot while she is above the hall), clean
    // of every pool and stain (the CleanSpot margin), picked at random among the clean ones (rule 27).
    std::optional<Position> PickPoolSpot(float radius) override
    {
        RefreshHazards();
        Position center = me->GetPosition();
        if (!CharlgaHallRegion().Contains(DungeonKit::PlaneOf(me), me->GetPositionZ()))
            center = Position(kCharlgaRampFoot.x, kCharlgaRampFoot.y, kCharlgaRampFoot.z);
        std::vector<Position> clean;
        for (Vec2 const c : PoolRing({ center.GetPositionX(), center.GetPositionY() }, frand(0.f, 6.2831853f)))
        {
            float const z = me->GetMap()->GetHeight(me->GetPhaseMask(), c.x, c.y, kFloorProbeZ, true,
                kFloorProbeDepth);
            if (!PoolFloorOk(c.x, c.y, z))
                continue;
            Position const spot(c.x, c.y, z);
            if (_clean.Clean(me, spot, radius))
                clean.push_back(spot);
        }
        if (clean.empty())
        {
            Log("pool-spot-none", Acore::StringFormat("pools={} stains={}", _pools.size(), _stains.size()));
            return std::nullopt;
        }
        return clean[RandomIndex(clean.size())];
    }

    RazorfenKraulKit::CleanSpot& Clean() override
    {
        RefreshHazards();
        return _clean;
    }

    // Rule 85: the package's patches live in the one field; UpdateStains deals their tick (a stain over a patch).
    uint32 AddFloorPatch(Position const& at, FloorPatch const& patch) override
    {
        DungeonKit::PuddleSpec spec;
        spec.radius = patch.radius;
        spec.armAfter = Ms(patch.armMs);
        spec.life = Ms(patch.lifeMs);
        spec.color = BossMechanics::Color::Red;
        spec.tag = patch.tag;
        DungeonKit::PuddleSet::AddResult const added = _stainField.Add(me, at, spec);
        if (!added.id)
            return 0;
        _floorPatches[added.id] = patch;
        return added.id;
    }

    // Festering Ground (R-1-C m1): the stains grow in the one field, so the tick, Touching (Purity's splash), the
    // park's Contains and the CleanSpot all read the grown radius.
    uint32 GrowStains(float deltaYd, float capYd) override
    {
        uint32 grown = 0;
        for (StainRec& s : _stains)
        {
            std::optional<float> const r = _stainField.Grow(me, s.puddle, deltaYd, capYd);
            if (!r || *r <= s.radius + 1e-3f)
                continue;
            if (Creature* stalker = ObjectAccessor::GetCreature(*me, s.stalker))
                stalker->SetObjectScale(stalker->GetObjectScale() * *r / std::max(s.radius, 0.1f));
            s.radius = *r;
            ++grown;
        }
        return grown;
    }

    bool Fallen() const override { return _fallen; }

    void Rise(uint32 maxHealth, uint32 displayId) override
    {
        if (!_fallen)
        {
            Log("rise-refused", "she has not fallen");
            return;
        }
        StandUp();
        _fallen = false;
        _risen = true;
        _guard.Disarm();    // her next death is the true one (credit 443, slot 4 DONE)
        SetCreatureHealth(me, maxHealth);
        if (displayId)
            me->SetDisplayId(displayId);
        _bodyChanged = true;
        me->SetCombatMovement(true);
        if (Unit* victim = me->SelectVictim())
            AttackStart(victim);
        Log("rise", Acore::StringFormat("health={} display={}", me->GetMaxHealth(), displayId));
    }

    uint32 SwollenCount(Unit const* unit) const override
    {
        if (unit == me)
            return _swollen;
        return unit ? DungeonKit::Stacks(unit, SPELL_SWOLLEN) : 0;
    }

    uint32 AddSwollen(Unit* unit, int32 delta) override
    {
        if (!unit)
            return 0;
        if (unit != me)
            return DungeonKit::AddStacks(unit, SPELL_SWOLLEN, delta, unit);
        uint32 const before = _swollen;
        _swollen = SwollenAfterCap(_numbers.swollenCap, _swollen, delta);
        SyncSwollen();
        if (_swollen != before)
            Log("swollen", Acore::StringFormat("stacks={} delta={} cap={}", _swollen, delta, _numbers.swollenCap));
        return _swollen;
    }

    uint32 BloodStacks(Player const* player) const override
    {
        if (!player)
            return 0;
        auto it = _blood.find(player->GetGUID());
        return it == _blood.end() ? 0 : it->second;
    }

    uint32 AddBlood(Player* player, int32 delta) override
    {
        if (!player)
            return 0;
        int64 const want = int64(BloodStacks(player)) + delta;
        uint32 const stacks = want < 0 ? 0u : uint32(want);
        if (stacks)
            _blood[player->GetGUID()] = stacks;
        else
            _blood.erase(player->GetGUID());
        SyncBlood(player, stacks);
        return stacks;
    }

    Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs, bool zoneInCombat) override
    {
        TempSummon* summon = me->SummonCreature(entry, at,
            despawnMs ? TEMPSUMMON_TIMED_DESPAWN : TEMPSUMMON_MANUAL_DESPAWN, despawnMs);
        if (!summon)
            return nullptr;
        _stalkers.Add(summon);
        if (zoneInCombat && summon->IsAIEnabled)
            summon->AI()->DoZoneInCombat();
        return summon;
    }

    void Track(MechanicHandle handle) override
    {
        if (handle)
            _live.push_back(handle);
    }

    void RefreshDescriptors() override
    {
        Describe();
    }

    uint32 RefFlatOn(Unit const* target, float pct) override
    {
        return DungeonKit::RefFlatOn(me, target, pct);
    }

    void Say(uint8 group, WorldObject const* target) override
    {
        Talk(group, target);
    }

    void Log(char const* mechanic, std::string const& detail = {}) override
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("hp={:.0f} t={:.1f} {}",
            me->GetHealthPct(), float(_now) / 1000.f, detail));
    }

private:
    struct PoolRec
    {
        uint32 id = 0;
        ObjectGuid stalker;         // the pool itself (301891)
        Position at;
        float radius = 0.f;
        bool tainted = false;
        bool standing = false;
        uint32 standAt = 0;         // the rise ends: the held Soak goes up
        float fullScale = 1.f;
        uint32 soak = 0;            // the DwellSoaks id (0: none, a tainted pool with no human)
    };

    struct StainRec
    {
        uint32 id = 0;
        uint32 puddle = 0;          // the PuddleField id
        Position at;
        float radius = 0.f;
        ObjectGuid stalker;
    };

    // A held Soak's result, applied after DwellSoaks::Update returns (never inside it).
    struct PendingDrink
    {
        uint32 pool = 0;
        ObjectGuid taker;
        bool lost = false;          // the pool unit is gone
    };

    std::string Until(uint32 at) const
    {
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    bool Allowed(CharlgaCast cast)
    {
        return !_package || _package->CastAllowed(*this, cast);
    }

    static Patch PatchOf(PoolRec const& p)
    {
        Patch out;
        out.id = p.id;
        out.at = p.at;
        out.radius = p.radius;
        out.stalker = p.stalker;
        out.tainted = p.tainted;
        out.standing = p.standing;
        return out;
    }

    static Patch PatchOf(StainRec const& s)
    {
        Patch out;
        out.id = s.id;
        out.at = s.at;
        out.radius = s.radius;
        out.stalker = s.stalker;
        out.standing = true;
        return out;
    }

    PoolRec* FindPool(uint32 id)
    {
        for (PoolRec& p : _pools)
            if (p.id == id)
                return &p;
        return nullptr;
    }

    bool InPatch(Position const& at, float radius, WorldObject const* o) const
    {
        return o->GetExactDist2d(at.GetPositionX(), at.GetPositionY()) <= radius
            && std::fabs(o->GetPositionZ() - at.GetPositionZ()) <= Tune::kZBandYd;
    }

    // ---- the pull: down the ramp (s7 #20 A) ----------------------------------------------------------------------

    void StartDescent()
    {
        if (CharlgaHallRegion().Contains(DungeonKit::PlaneOf(me), me->GetPositionZ()))
            return;
        RazorfenKraulKit::WalkSpec spec;
        spec.speed = 0.f;           // her own run speed
        spec.reach = Tune::kWalkReachYd;
        spec.stuckMs = Tune::kWalkStuckMs;
        spec.onArrive = [](Creature* walker, WorldObject* /*target*/)
        {
            if (auto* ai = From(walker, walker->GetGUID()))
                ai->EndDescent("foot");
        };
        spec.onStuck = [](Creature* walker)
        {
            if (auto* ai = From(walker, walker->GetGUID()))
                ai->EndDescent("stuck");
        };
        Position const foot(kCharlgaRampFoot.x, kCharlgaRampFoot.y, kCharlgaRampFoot.z, kCharlgaRampFoot.o);
        _descending = _walker.StartAt(me, foot, std::move(spec));
    }

    void EndDescent(char const* why)
    {
        _descending = false;
        Log("descent", Acore::StringFormat("why={} at=({:.1f}, {:.1f}, {:.1f})", why, me->GetPositionX(),
            me->GetPositionY(), me->GetPositionZ()));
    }

    // ---- the pools (rule 85: the held Soaks are the kit's DwellSoaks) --------------------------------------------

    void PoolWave()
    {
        _poolAt = NextDue(_poolAt, Tune::kPoolEveryMs, _now);
        uint32 count = PoolsPerWave(me->GetHealthPct());
        if (_package)
            count = _package->PoolsPerWave(*this, count);
        uint32 made = 0;
        for (uint32 i = 0; i < count; ++i)
        {
            ++_serial;
            bool const tainted = _package && _package->PoolTainted(*this, _serial);
            std::optional<Position> spot = _package ? _package->PoolSpot(*this, Tune::kPoolRadiusYd) : std::nullopt;
            if (!spot)
                spot = PickPoolSpot(Tune::kPoolRadiusYd);
            if (!spot)
                continue;
            if (AddPool(*spot, Tune::kPoolRadiusYd, tainted))
                ++made;
        }
        Log("wave", Acore::StringFormat("count={} made={} live={}", count, made, _pools.size()));
    }

    void UpdatePools(uint32 diff)
    {
        _riseStepMs += diff;
        bool const step = _riseStepMs >= Tune::kPoolRiseStepMs;
        if (step)
            _riseStepMs = 0;
        std::vector<uint32> lost;
        for (PoolRec& p : _pools)
        {
            Creature* pool = ObjectAccessor::GetCreature(*me, p.stalker);
            if (!pool || !pool->IsAlive())
            {
                lost.push_back(p.id);
                continue;
            }
            if (p.standing)
                continue;
            if (_now >= p.standAt)
            {
                Stand(p, pool);
                continue;
            }
            if (step)
            {
                float const f = 1.f - float(p.standAt - _now) / float(Tune::kPoolRiseMs);
                pool->SetObjectScale(p.fullScale * (Tune::kPoolRiseFrom + (1.f - Tune::kPoolRiseFrom) * f));
            }
        }
        for (uint32 id : lost)
            ClearPool(id, "lost");

        _soaks.Update(me, diff);
        std::vector<PendingDrink> drinks;
        drinks.swap(_pendingDrinks);
        for (PendingDrink const& d : drinks)
        {
            if (d.lost)
            {
                ClearPool(d.pool, "lost");
                continue;
            }
            Player* taker = ObjectAccessor::GetPlayer(*me, d.taker);
            if (taker)
                PlayerDrank(d.pool, taker);
        }
    }

    // The rise is over: full size, and the held Soak (BM-R1 F59 for a tainted pool: humans only, bots keep out).
    void Stand(PoolRec& p, Creature* pool)
    {
        p.standing = true;
        pool->SetObjectScale(p.fullScale);
        DungeonKit::DwellSoakSpec spec;
        spec.radius = p.radius;
        spec.zBand = Tune::kZBandYd;
        spec.dwell = Ms(Tune::kPoolDwellMs);
        spec.life = Milliseconds(0);
        spec.count = 1;
        spec.color = BossMechanics::Color::Blue;    // V: MARKER_GET_IN
        spec.tag = p.tainted ? TAG_HUMAN_POOL : TAG_POOL;
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = p.tainted ? "tainted-pool" : "pool";
        BossMechanics::SpotBounds const bounds = _bounds;
        if (p.tainted)
        {
            GuidSet const humans = Humans();
            if (humans.empty())
            {
                Log("pool-no-humans", Acore::StringFormat("id={}", p.id));
                TrySeek();
                return;
            }
            spec.who.carriers = humans;
            spec.configure = [bounds](MechanicRef& ref) { ref.KeepOutIneligible().Within(bounds); };
        }
        else
            spec.configure = [bounds](MechanicRef& ref)
            {
                BossMechanics::Ordering fewest;
                fewest.auraSpell = SPELL_BOAR_GODS_BLOOD;   // the fewest stacks, then the nearest
                fewest.ascending = true;
                ref.Order(fewest).HealerWithinTankReach().Within(bounds);
            };
        uint32 const id = p.id;
        spec.onDone = [boss = me->GetGUID(), id](Player* taker, Unit* anchor)
        {
            WorldObject const* ref = taker ? static_cast<WorldObject const*>(taker) : anchor;
            if (auto* ai = From(ref, boss))
                ai->_pendingDrinks.push_back({ id, taker ? taker->GetGUID() : ObjectGuid::Empty, taker == nullptr });
        };
        // A pool unit that dies or leaves is caught by UpdatePools ("lost"); no onLost needed.
        p.soak = _soaks.Add(me, pool, std::move(spec));
        Log("pool-stands", Acore::StringFormat("id={} tainted={} soak={}", p.id, p.tainted ? 1 : 0, p.soak));
        TrySeek();
    }

    GuidSet Humans() const
    {
        GuidSet out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && !IsBotPlayer(player))
                out.insert(player->GetGUID());
        }
        return out;
    }

    void PlayerDrank(uint32 id, Player* taker)
    {
        PoolRec const* rec = FindPool(id);
        if (!rec)
            return;
        Patch const pool = PatchOf(*rec);
        bool const handled = _package && _package->OnDrink(*this, pool, Drinker::Player, taker);
        uint32 const stacks = handled ? BloodStacks(taker) : AddBlood(taker, 1);
        ++_playerDrinks;
        Log("drink-player", Acore::StringFormat("pool={} by={} stacks={} bot={} handled={}", id, taker->GetName(),
            stacks, IsBotPlayer(taker) ? 1 : 0, handled ? 1 : 0));
        AfterDrink(pool, "player");
    }

    // Every drink: the heroic stain where the pool stood (not a Risen's tainted drink), then the pool goes.
    void AfterDrink(Patch const& pool, char const* why, bool leaveStain = true)
    {
        if (_heroic && leaveStain)
            AddStain(pool.at, Tune::kStainRadiusYd);
        ClearPool(pool.id, why);
    }

    // ---- her walk and her drink (S0's Walker, H3) ----------------------------------------------------------------

    bool TrySeek()
    {
        if (!_engaged || _descending || _fallen || _drinkPool || _walker.Active())
            return false;
        PoolRec const* best = nullptr;
        float bestDist = 0.f;
        for (PoolRec const& p : _pools)
        {
            if (!p.standing || (_package && !_package->BossSeeks(*this, PatchOf(p))))
                continue;
            float const d = me->GetExactDist2d(p.at.GetPositionX(), p.at.GetPositionY());
            if (!best || d < bestDist)
            {
                best = &p;
                bestDist = d;
            }
        }
        if (!best || !Allowed(CharlgaCast::Seek))
            return false;
        Creature* pool = ObjectAccessor::GetCreature(*me, best->stalker);
        if (!pool)
            return false;
        uint32 const id = best->id;
        RazorfenKraulKit::WalkSpec spec;
        spec.speed = Tune::kWalkSpeed;
        spec.honorSlows = true;
        spec.reach = Tune::kWalkReachYd;
        spec.stuckMs = Tune::kWalkStuckMs;
        spec.ignorePathfinding = _seekStuck > 0;    // a second try after a stuck walk goes straight
        spec.onArrive = [id](Creature* walker, WorldObject* /*target*/)
        {
            if (auto* ai = From(walker, walker->GetGUID()))
                ai->Arrived(id);
        };
        spec.onTargetGone = [](Creature* walker)
        {
            if (auto* ai = From(walker, walker->GetGUID()))
                ai->EndWalk();
        };
        spec.onStuck = [id](Creature* walker)
        {
            if (auto* ai = From(walker, walker->GetGUID()))
                ai->WalkStuck(id);
        };
        if (!_walker.Start(me, pool, std::move(spec)))
            return false;
        _walkPool = id;
        me->CastSpell(me, SPELL_THIRST, true);
        Log("seek", Acore::StringFormat("pool={} dist={:.1f} speed={:.1f}", id, bestDist, Tune::kWalkSpeed));
        return true;
    }

    void EndWalk()
    {
        _walkPool = 0;
        me->RemoveAurasDueToSpell(SPELL_THIRST);
    }

    void Arrived(uint32 id)
    {
        EndWalk();
        _seekStuck = 0;
        if (!FindPool(id))
            return;     // the next tick seeks again
        _drinkPool = id;
        // Held at the pool until the drink is on the bar (the walker gave her chase back).
        me->SetCombatMovement(false);
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        Log("arrive", Acore::StringFormat("pool={}", id));
    }

    void WalkStuck(uint32 id)
    {
        EndWalk();
        PoolRec const* rec = FindPool(id);
        if (rec && me->GetExactDist2d(rec->at.GetPositionX(), rec->at.GetPositionY()) <= rec->radius + 2.f)
        {
            Arrived(id);
            return;
        }
        ++_seekStuck;
        Log("seek-stuck", Acore::StringFormat("pool={} tries={}", id, _seekStuck));
        if (_seekStuck >= 2)
        {
            _seekStuck = 0;
            if (rec)
                ClearPool(id, "unreachable");   // never left standing where she cannot go
        }
    }

    bool StartDrink()
    {
        PoolRec const* rec = FindPool(_drinkPool);
        if (!rec)
        {
            FinishDrink("gone");
            return false;
        }
        if (_bars.Start(me, me, kDrinkBar) != DungeonKit::BarStart::Started)
            return false;   // the next free tick (must land, rule 15)
        _drinking = _drinkPool;
        Log("drink-start", Acore::StringFormat("pool={}", _drinking));
        return true;
    }

    void BossDrank(uint32 id)
    {
        PoolRec const* rec = FindPool(id);
        if (!rec)
        {
            Log("drink-lost", Acore::StringFormat("pool={}", id));
            FinishDrink("lost");
            return;
        }
        Patch const pool = PatchOf(*rec);
        bool const handled = _package && _package->OnDrink(*this, pool, Drinker::Boss, me);
        if (!handled)
        {
            AddSwollen(me, 1);
            CastRenew();
            Talk(TEXT_DRINK);
        }
        ++_bossDrinks;
        Log("drink-boss", Acore::StringFormat("pool={} swollen={} handled={}", id, _swollen, handled ? 1 : 0));
        _drinking = 0;      // landed: ClearPool must not cancel a finished bar
        AfterDrink(pool, "boss");
        FinishDrink("drank");
    }

    void FinishDrink(char const* why)
    {
        if (!_drinkPool && !_drinking)
            return;
        _drinkPool = 0;
        _drinking = 0;
        me->SetCombatMovement(true);
        if (_engaged && !_fallen && !TrySeek())
            if (Unit* victim = me->GetVictim())
                me->GetMotionMaster()->MoveChase(victim);
        Log("drink-end", why);
    }

    void CastRenew()
    {
        int32 const tick = int32(RenewTickAmount(me->GetMaxHealth(), _numbers.renewPct));
        if (tick > 0)
            me->CastCustomSpell(me, SPELL_RENEW, &tick, nullptr, nullptr, true);
    }

    // ---- Boar God's Blood (D8's record is the truth; the auras follow it, rule 25) ---------------------------------

    void SyncBlood(Player* player, uint32 stacks)
    {
        if (!player || !player->IsAlive())
            return;
        uint32 const shown = DungeonKit::Stacks(player, SPELL_BOAR_GODS_BLOOD);
        if (shown != stacks)
            DungeonKit::AddStacks(player, SPELL_BOAR_GODS_BLOOD, int32(stacks) - int32(shown), player);
    }

    void SyncSwollen()
    {
        uint32 const shown = DungeonKit::Stacks(me, SPELL_SWOLLEN);
        if (shown != _swollen)
            DungeonKit::AddStacks(me, SPELL_SWOLLEN, int32(_swollen) - int32(shown), me);
    }

    void UpdateBurn()
    {
        if (_now < _burnAt)
            return;
        _burnAt = NextDue(_burnAt, Tune::kBurnEveryMs, _now);
        SyncSwollen();
        uint32 hit = 0;
        for (auto const& [guid, stacks] : _blood)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, guid);
            if (!CountsAsPlayer(player) || !me->IsInCombatWith(player))
                continue;
            SyncBlood(player, stacks);
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, BurnPct(_numbers, stacks)));
            if (amount > 0)
            {
                me->CastCustomSpell(player, SPELL_BLOOD_BURN, &amount, nullptr, nullptr, true);
                ++hit;
            }
        }
        ++_burns;
        if (hit && (_burns % 10 == 1))
            Log("burn", Acore::StringFormat("count={} players={}", _burns, hit));
    }

    // ---- Chain Bolt (the kit latch, rule 86) ------------------------------------------------------------------------

    // The player nearest a standing pool (the one who would drink), else a random player (rule 93: the tank too).
    Player* BoltTarget()
    {
        Player* best = nullptr;
        float bestDist = 0.f;
        for (Player* player : FightPlayers())
            for (PoolRec const& p : _pools)
            {
                if (!p.standing)
                    continue;
                float const d = player->GetExactDist2d(p.at.GetPositionX(), p.at.GetPositionY());
                if (!best || d < bestDist)
                {
                    best = player;
                    bestDist = d;
                }
            }
        return best ? best : RandomPlayer(me);
    }

    bool StartBolt()
    {
        Player* target = BoltTarget();
        if (!target)
        {
            _boltAt = _now + Tune::kBarRetryMs;
            return false;
        }
        if (_bars.Start(me, target, kBoltBar) != DungeonKit::BarStart::Started)
        {
            _boltAt = _now + DungeonKit::BarLatch::RetryMs(kBoltBar);
            return false;
        }
        _boltAt = NextDue(_boltAt, Tune::kBoltEveryMs, _now);
        ++_bolts;
        GuidSet carrier;
        carrier.insert(target->GetGUID());
        MechanicRef ref = Mechanic::Spread(me, Tune::kJumpYd, Ms(Tune::kBoltCastMs));
        ref.Targets(carrier).Within(_bounds).Tag(TAG_BOLT_SPREAD);
        _boltSpread = ref.Handle();
        Mechanic::NoteNextCastIn(me, SPELL_CHAIN_BOLT, Ms(Tune::kBoltEveryMs));
        Log("bolt", Acore::StringFormat("count={} target={} tank={} stacks={}", _bolts, target->GetName(),
            target == me->GetVictim() ? 1 : 0, BloodStacks(target)));
        return true;
    }

    void CancelBoltSpread()
    {
        if (_boltSpread)
            Mechanic::Cancel(me, _boltSpread);
        _boltSpread = {};
    }

    void BoltLanded(ObjectGuid targetGuid)
    {
        CancelBoltSpread();
        Player* target = ObjectAccessor::GetPlayer(*me, targetGuid);
        if (!CountsAsPlayer(target))
            return;
        // The jumps: the nearest players within 8 yd of the target, 2 and one more every 2 Swollen.
        std::vector<std::pair<float, Player*>> near;
        for (Player* player : FightPlayers())
            if (player != target && InPatch(target->GetPosition(), Tune::kJumpYd, player))
                near.emplace_back(player->GetExactDist2d(target), player);
        std::sort(near.begin(), near.end(), [](auto const& a, auto const& b) { return a.first < b.first; });
        uint32 const jumps = std::min<uint32>(BoltJumps(_swollen), uint32(near.size()));
        std::vector<Unit*> jumped;
        for (uint32 i = 0; i < jumps; ++i)
            jumped.push_back(near[i].second);
        if (_package && _package->OnChainBolt(*this, target, jumped))
        {
            Log("bolt-landed", Acore::StringFormat("target={} jumps={} package=1", target->GetName(), jumps));
            return;
        }
        int32 const amount = int32(DungeonKit::RefFlatOn(me, target, BoltPct(_numbers, _swollen,
            BloodStacks(target))));
        if (amount > 0)
            me->CastCustomSpell(target, SPELL_CHAIN_BOLT_HIT, &amount, nullptr, nullptr, true);
        // One registry hit per stack count (a stack makes a jump 25% harder).
        std::map<uint32, GuidSet> byStacks;
        for (Unit* unit : jumped)
            byStacks[BloodStacks(unit->ToPlayer())].insert(unit->GetGUID());
        for (auto const& [stacks, guids] : byStacks)
            Track(DungeonKit::RegistryHit(me, guids, HitSpec(JumpPct(_numbers, _swollen, stacks),
                SPELL_CHAIN_BOLT_JUMP, TAG_BOLT_JUMP, true, SPELL_SCHOOL_NATURE)));
        Log("bolt-landed", Acore::StringFormat("target={} amount={} jumps={} swollen={}", target->GetName(), amount,
            jumps, _swollen));
    }

    // ---- Purity --------------------------------------------------------------------------------------------------

    std::vector<Player*> Drinkers()
    {
        std::vector<Player*> out;
        for (Player* player : FightPlayers())
            if (BloodStacks(player))
                out.push_back(player);
        return out;
    }

    bool StartPurity()
    {
        std::vector<Player*> const drinkers = Drinkers();
        if (drinkers.empty())
        {
            _purityAt = _now + Tune::kPurityRetryMs;
            return false;
        }
        if (_bars.Start(me, me, kPurityBar) != DungeonKit::BarStart::Started)
        {
            _purityAt = _now + DungeonKit::BarLatch::RetryMs(kPurityBar);
            return false;
        }
        _purityAt = NextDue(_purityAt, Tune::kPurityEveryMs, _now);
        ++_purities;
        Talk(TEXT_PURITY);
        float const pct = PurityPct(_numbers, _swollen);
        MechanicRef ref = Mechanic::Spread(me, Tune::kPurityYd, Ms(Tune::kPurityCastMs));
        ref.SelfTrigger(SPELL_BOAR_GODS_BLOOD, 1).Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_HOLY)
            .Spell(SPELL_PURITY_HIT).Weakened().Within(_bounds).Tag(_heroic ? TAG_PURITY_H : TAG_PURITY)
            .OnHit([boss = me->GetGUID()](Unit* hit)
            {
                if (auto* ai = From(hit, boss))
                    ai->PurityStackExtra(hit);
            });
        Track(ref.Handle());
        Log("purity", Acore::StringFormat("count={} drinkers={} pct={:.0f}", _purities, drinkers.size(), pct));
        return true;
    }

    // A flare's hit on a player who carries the blood: 25% more a stack (the registry dealt the base).
    void PurityStackExtra(Unit* hit)
    {
        Player* player = hit ? hit->ToPlayer() : nullptr;
        uint32 const stacks = BloodStacks(player);
        if (!stacks || !_engaged)
            return;
        int32 const amount = int32(DungeonKit::RefFlatOn(me, player, PurityStackExtraPct(_numbers, _swollen,
            stacks)));
        if (amount > 0)
            me->CastCustomSpell(player, SPELL_PURITY_BURN, &amount, nullptr, nullptr, true);
    }

    // The landing: each drinker's price; heroic, every stain a flare touches splashes at once.
    void PurityLanded()
    {
        std::vector<uint32> setOff;
        uint32 paid = 0;
        for (Player* player : Drinkers())
        {
            uint32 const stacks = BloodStacks(player);
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, PurityDrinkerPct(_numbers, _swollen,
                stacks)));
            if (amount > 0)
            {
                me->CastCustomSpell(player, SPELL_PURITY_BURN, &amount, nullptr, nullptr, true);
                ++paid;
            }
            if (_heroic)
                for (uint32 puddle : _stainField.Touching(BossMechanics::Shape::Circle(Tune::kPurityYd),
                    player->GetPosition()))
                    if (std::find(setOff.begin(), setOff.end(), puddle) == setOff.end())
                        setOff.push_back(puddle);
        }
        for (StainRec const& s : _stains)
            if (std::find(setOff.begin(), setOff.end(), s.puddle) != setOff.end())
                Splash(s, TAG_STAIN_FLARE);
        Log("purity-landed", Acore::StringFormat("drinkers={} stains_set_off={}", paid, setOff.size()));
    }

    // ---- heroic: the stains and Stir the Blood ---------------------------------------------------------------------

    // The one field (rule 85): each tick, one hit for each player inside: a stain's (Numbers().stainPct, also stage
    // 3's Festering Ground) over a package patch's (its FloorPatch).
    void UpdateStains(uint32 diff)
    {
        if (!_stainField.Count())
            return;
        GuidSet inside;
        std::vector<std::pair<FloorPatch, GuidSet>> patched;
        _stainField.Update(me, diff, [&](Player* player, uint32 /*msInside*/)
        {
            FloorPatch const* patch = nullptr;
            uint64 const clock = _stainField.ClockMs();
            for (DungeonKit::Puddle const& p : _stainField.All())
            {
                if (!p.Armed(clock) || p.Expired(clock)
                    || std::fabs(player->GetPositionZ() - p.z) > DungeonKit::PuddleSet::kDefaultZBand
                    || player->GetExactDist2d(p.center.x, p.center.y) > p.radius)
                    continue;
                auto const it = _floorPatches.find(p.id);
                if (it == _floorPatches.end())
                {
                    inside.insert(player->GetGUID());   // a stain
                    return;
                }
                if (!patch)
                    patch = &it->second;
            }
            if (!patch)
                return;
            auto group = std::find_if(patched.begin(), patched.end(), [patch](auto const& g)
            {
                return g.first.spellId == patch->spellId && g.first.tag == patch->tag;
            });
            if (group == patched.end())
                group = patched.insert(patched.end(), { *patch, GuidSet() });
            group->second.insert(player->GetGUID());
        });
        if (!inside.empty() && _numbers.stainPct > 0.f)
            Track(DungeonKit::RegistryHit(me, inside, HitSpec(_numbers.stainPct, SPELL_STAIN_HIT, TAG_STAIN, false,
                SPELL_SCHOOL_NATURE)));
        for (auto const& [patch, guids] : patched)
            if (patch.pct > 0.f)
                Track(DungeonKit::RegistryHit(me, guids, HitSpec(patch.pct, patch.spellId, patch.tag, false,
                    patch.school)));
        std::erase_if(_floorPatches, [this](auto const& kv) { return !_stainField.Find(kv.first); });
    }

    // One stain splashes now (a Purity flare set it off): everyone within 5 yd, Stir's numbers.
    void Splash(StainRec const& s, uint32 tag)
    {
        GuidSet hit;
        for (Player* player : FightPlayers())
            if (InPatch(s.at, Tune::kStirYd, player))
                hit.insert(player->GetGUID());
        if (!hit.empty() && _numbers.stirPct > 0.f)
            Track(DungeonKit::RegistryHit(me, hit, HitSpec(_numbers.stirPct, SPELL_STIR_HIT, tag, true,
                SPELL_SCHOOL_NATURE)));
        if (Creature* stalker = ObjectAccessor::GetCreature(*me, s.stalker))
            stalker->CastSpell(stalker, SPELL_SPLASH_LOOK, true);
    }

    bool StartStir()
    {
        if (_stains.empty())
        {
            _stirAt = _now + Tune::kStirRetryMs;
            return false;
        }
        if (_bars.Start(me, me, kStirBar) != DungeonKit::BarStart::Started)
        {
            _stirAt = _now + DungeonKit::BarLatch::RetryMs(kStirBar);
            return false;
        }
        _stirAt = NextDue(_stirAt, Tune::kStirEveryMs, _now);
        ++_stirs;
        float const pct = _numbers.stirPct;
        for (StainRec const& s : _stains)
        {
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(s.at), Tune::kStirYd, Ms(Tune::kStirCastMs));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_STIR_HIT).Weakened()
                .Within(_bounds).Tag(TAG_STIR);
            Track(ref.Handle());
        }
        Log("stir", Acore::StringFormat("count={} stains={} pct={:.0f}", _stirs, _stains.size(), pct));
        return true;
    }

    void StirLanded()
    {
        for (StainRec const& s : _stains)
            if (Creature* stalker = ObjectAccessor::GetCreature(*me, s.stalker))
                stalker->CastSpell(stalker, SPELL_SPLASH_LOOK, true);
    }

    // ---- the tank's park (rules 89, 92): out of a stain -----------------------------------------------------------

    // She stands in a puddle of the one field (a stain at its grown radius, or a package patch): the tank parks her
    // on a spot the one CleanSpot finds clean (R-1-C m1).
    void UpdatePark(uint32 diff)
    {
        if (!_heroic)
            return;
        _parkCheckMs += diff;
        if (_parkCheckMs < Tune::kParkCheckMs)
            return;
        _parkCheckMs = 0;
        if (_walker.Active() || _drinkPool || _descending || !_stainField.Contains(me))
        {
            CancelPark();
            return;
        }
        RefreshHazards();
        bool const fresh = _park && _now < _parkUntil && _parkAt && _clean.Clean(me, *_parkAt, me->GetCombatReach());
        if (fresh)
            return;
        CancelPark();
        std::optional<Position> const spot = _clean.Pick(me, me->GetPosition(), Tune::kParkSearchYd, 2.f, 12,
            me->GetCombatReach());
        if (!spot)
        {
            Log("park-none", "no clean spot within reach");
            return;
        }
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(*spot), Tune::kParkYd, Ms(Tune::kParkLifeMs));
        ref.ParkTogether(me).ParkClear().NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(TAG_PARK);
        _park = ref.Handle();
        _parkAt = *spot;
        _parkUntil = _now + Tune::kParkLifeMs;
        Log("park", Acore::StringFormat("at=({:.1f}, {:.1f})", spot->GetPositionX(), spot->GetPositionY()));
    }

    void CancelPark()
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = {};
        _parkAt.reset();
    }

    // The one filter (W23, rule 89): every pool, and every live puddle of the one field at its current radius (the
    // stains, grown in stage 3, and the package's patches; R-1-C m1).
    void RefreshHazards()
    {
        _clean.Clear();
        for (PoolRec const& p : _pools)
            _clean.AddCircle(p.at, p.radius);
        uint64 const clock = _stainField.ClockMs();
        for (DungeonKit::Puddle const& p : _stainField.All())
            if (!p.Expired(clock))
                _clean.AddCircle(Position(p.center.x, p.center.y, p.z), p.radius);
    }

    // ---- the hard mode: thresholds, the fall ------------------------------------------------------------------------

    void UpdateThresholds()
    {
        if (!_package)
            return;
        while (_nextThreshold < _thresholds.size() && me->GetHealthPct() <= _thresholds[_nextThreshold])
            _package->OnHealthPct(*this, _thresholds[_nextThreshold++]);
    }

    void UpdateFallen(uint32 diff)
    {
        if (_fallPending)
            Fall();
        if (!_engaged)
            return;
        _now += diff;
        if (FightPlayers().empty())
        {
            Log("fallen-wipe", "nobody left in the fight");
            StandUp();
            _fallen = false;
            EnterEvadeMode(EVADE_REASON_NO_HOSTILES);
            return;
        }
        if (_package)
            _package->OnUpdate(*this, diff);
        if (_fallen && _now >= _fallAt + Tune::kFallSafetyMs)
        {
            Log("rise-safety", Acore::StringFormat("after={}", Tune::kFallSafetyMs));
            Rise(Health::kRisenCrone, 0);
        }
    }

    // The guard fired: she lies down (the kit's HeldBody look: passive, not attackable, the dead stand state).
    void Fall()
    {
        _fallPending = false;
        if (_fallen)
            return;
        _fallen = true;
        _fallAt = _now;
        _bars.Cancel(me);
        _walker.Stop(me);
        EndWalk();
        CancelPark();
        CancelBoltSpread();
        _drinkPool = 0;
        _drinking = 0;
        me->InterruptNonMeleeSpells(false);
        me->AttackStop();
        me->StopMoving();
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MoveIdle();
        me->SetCombatMovement(false);
        me->SetReactState(REACT_PASSIVE);
        me->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        me->SetStandState(UNIT_STAND_STATE_DEAD);
        me->SetDynamicFlag(UNIT_DYNFLAG_DEAD);
        me->SetUnitFlag2(UNIT_FLAG2_FEIGN_DEATH);
        Log("fall", Acore::StringFormat("swollen={} pools={} stains={}", _swollen, _pools.size(), _stains.size()));
        if (_package)
            _package->OnFall(*this);
    }

    void StandUp()
    {
        me->RemoveUnitFlag2(UNIT_FLAG2_FEIGN_DEATH);
        me->RemoveDynamicFlag(UNIT_DYNFLAG_DEAD);
        me->SetStandState(UNIT_STAND_STATE_STAND);
        me->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        me->SetReactState(REACT_AGGRESSIVE);
    }

    // Every exit: the hard mode's health and display undone, the guard reset and disarmed (a pull without the package
    // never arms it).
    void RestoreBody()
    {
        if (_fallen)
            StandUp();
        _fallen = false;
        _fallPending = false;
        if (_bodyChanged)
        {
            me->DeMorph();
            me->SelectLevel();
            _bodyChanged = false;
        }
        me->SetReactState(REACT_AGGRESSIVE);
        me->SetCombatMovement(true);
        _guard.Reset();
        _guard.Disarm();
    }

    // ---- the latch's results (rule 86) ------------------------------------------------------------------------------

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        switch (r.tag)
        {
            case BAR_CHAIN_BOLT:
                if (r.Landed())
                {
                    BoltLanded(ObjectGuid(r.target));
                    return;
                }
                CancelBoltSpread();
                if (r.CountsAsKick())
                {
                    ++_kicked;
                    Log("bolt-kicked", Acore::StringFormat("end={} kicked={}", uint32(r.end), _kicked));
                }
                else if (r.retryMs)
                    _boltAt = _now + r.retryMs;
                return;
            case BAR_PURITY:
                // The registry Spread resolves on its own (it is drawn, so it lands); the price follows it.
                if (r.end != DungeonKit::BarEnd::Died)
                    PurityLanded();
                return;
            case BAR_DRINK:
            {
                uint32 const pool = _drinking;
                _drinking = 0;
                if (r.Landed())
                    BossDrank(pool);
                // Not landed (must land, rule 15): she starts it again on the next free tick (_drinkPool holds).
                return;
            }
            case BAR_STIR:
                if (r.end != DungeonKit::BarEnd::Died)
                    StirLanded();
                return;
            default:
                return;
        }
    }

    // ---- descriptor, bookkeeping, cleanup ---------------------------------------------------------------------------

    // Boss data (S "Bots"; the kick table): Chain Bolt is the one interrupt (the reward); Renew the purge (the
    // reward); slows on her only while she walks to a pool (Thirst). No kill order (D8H adds its own).
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.interrupts.emplace_back(uint32(NPC_CHARLGA), uint32(SPELL_CHAIN_BOLT), Tune::kKickPriority(_heroic),
            Ms(Tune::kBoltEveryMs));
        d.purges.emplace_back(uint32(NPC_CHARLGA), uint32(SPELL_RENEW), uint8(2));
        d.controls.push_back(BossMechanics::ControlEntry::Kinds(NPC_CHARLGA,
            BossMechanics::ControlBit(BossMechanics::ControlKind::Slow)).WhileAura(SPELL_THIRST));
        if (_package)
            _package->DescribeExtra(*this, d);
        Mechanic::Describe(me, std::move(d));
    }

    DungeonKit::RegistryHitSpec HitSpec(float pct, uint32 spellId, uint32 tag, bool weakened, uint8 school) const
    {
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;         // rule 17: the tank row on the tank
        spec.school = school;
        spec.spellId = spellId;
        spec.weakened = weakened;
        spec.tag = tag;
        return spec;
    }

    // RB-1: everything of the pull in one place: the package (OnEnd first, while the fight still answers), the bars,
    // the walk, the registry handles, the held Soaks, the pools, the stains and their stalkers, the park, the blood on
    // the players, her auras, the clocks and the counters.
    void Cleanup(char const* why, bool won)
    {
        bool const was = _engaged;
        if (_package)
        {
            _package->OnEnd(*this, won);
            _package.reset();
        }
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        _walker.Stop(me);
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        CancelBoltSpread();
        CancelPark();
        _soaks.Clear(me);
        _stainField.Clear(me);
        _floorPatches.clear();
        _pools.clear();
        _stains.clear();
        _pendingDrinks.clear();
        _stalkers.DespawnAll(me);
        _clean.Clear();
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource())
                player->RemoveAurasDueToSpell(SPELL_BOAR_GODS_BLOOD);
        _blood.clear();
        me->RemoveAurasDueToSpell(SPELL_SWOLLEN);
        me->RemoveAurasDueToSpell(SPELL_RENEW);
        me->RemoveAurasDueToSpell(SPELL_THIRST);
        _thresholds.clear();
        _nextThreshold = 0;
        _engaged = false;
        _descending = false;
        _risen = false;
        _stage = kStagePlain;
        _numbers = NumbersFor(_heroic);
        _swollen = 0;
        _walkPool = 0;
        _drinkPool = 0;
        _drinking = 0;
        _seekStuck = 0;
        _serial = 0;
        _now = 0;
        _poolAt = 0;
        _boltAt = 0;
        _purityAt = 0;
        _stirAt = 0;
        _burnAt = 0;
        _riseStepMs = 0;
        _parkCheckMs = 0;
        _parkUntil = 0;
        _killLineAt = 0;
        _fallAt = 0;
        _poolsRisen = 0;
        _playerDrinks = 0;
        _bossDrinks = 0;
        _addDrinks = 0;
        _bolts = 0;
        _kicked = 0;
        _purities = 0;
        _stirs = 0;
        _burns = 0;
        if (was)
            DungeonKit::LogMechanic(kLogDungeon, kKey, "cleanup", why);
    }

    DungeonKit::ArenaGuard _arena;
    BossMechanics::SpotBounds const _bounds;
    RazorfenKraulKit::CleanSpot _clean;
    RazorfenKraulKit::Walker _walker;
    RazorfenKraulKit::SummonSet _stalkers;
    DungeonKit::PuddleField _stainField;
    DungeonKit::DwellSoaks _soaks;
    DungeonKit::BarLatch _bars;
    DungeonKit::LethalGuard _guard;
    std::unique_ptr<CharlgaHardMode> _package;
    CharlgaNumbers _numbers;
    std::vector<PoolRec> _pools;
    std::vector<StainRec> _stains;
    std::map<uint32, FloorPatch> _floorPatches;     // the package's patches in _stainField, by puddle id
    std::vector<PendingDrink> _pendingDrinks;
    std::map<ObjectGuid, uint32> _blood;    // Boar God's Blood per player (the truth)
    std::vector<MechanicHandle> _live;
    std::vector<float> _thresholds;
    std::size_t _nextThreshold = 0;
    MechanicHandle _boltSpread;
    MechanicHandle _park;
    std::optional<Position> _parkAt;
    uint32 _nextPatch = 0;
    uint32 _serial = 0;
    uint32 _stage = kStagePlain;
    uint32 _swollen = 0;
    uint32 _walkPool = 0;
    uint32 _drinkPool = 0;      // the pool she stands at, to drink
    uint32 _drinking = 0;       // the pool of the drink on the bar
    uint32 _seekStuck = 0;
    uint32 _now = 0;
    uint32 _poolAt = 0;
    uint32 _boltAt = 0;
    uint32 _purityAt = 0;
    uint32 _stirAt = 0;
    uint32 _burnAt = 0;
    uint32 _riseStepMs = 0;
    uint32 _parkCheckMs = 0;
    uint32 _parkUntil = 0;
    uint32 _killLineAt = 0;
    uint32 _fallAt = 0;
    uint32 _poolsRisen = 0;
    uint32 _playerDrinks = 0;
    uint32 _bossDrinks = 0;
    uint32 _addDrinks = 0;
    uint32 _bolts = 0;
    uint32 _kicked = 0;
    uint32 _purities = 0;
    uint32 _stirs = 0;
    uint32 _burns = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _descending = false;
    bool _fallen = false;
    bool _fallPending = false;
    bool _risen = false;
    bool _bodyChanged = false;
};

// CharlgaFight.h's registry (D8 keeps it; D8H registers its factory).
namespace RazorfenKraulCharlga
{
    namespace
    {
        CharlgaHardModeFactory& Factory()
        {
            static CharlgaHardModeFactory factory;
            return factory;
        }
    }

    void RegisterCharlgaHardMode(CharlgaHardModeFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<CharlgaHardMode> CreateCharlgaHardMode(CharlgaFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    bool CharlgaHardModeRegistered()
    {
        return static_cast<bool>(Factory());
    }

    CharlgaFight* FindCharlgaFight(Map* map)
    {
        if (!map || map->GetId() != kMapRazorfenKraul)
            return nullptr;
        InstanceMap* instanceMap = map->ToInstanceMap();
        InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
        Creature* boss = script ? script->GetCreature(kGuidBossBase + BOSS_CHARLGA) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_charlga_razorflank_rework*>(boss->AI());
        return ai && ai->Live() ? ai : nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul charlga <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_charlga_razorflank_rework* CharlgaAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenKraulTest::FindBoss(handler, NPC_CHARLGA);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_charlga_razorflank_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Charlga does not run boss_charlga_razorflank_rework.");
        return ai;
    }

    boss_charlga_razorflank_rework* EngagedAI(ChatHandler* handler)
    {
        boss_charlga_razorflank_rework* ai = CharlgaAI(handler);
        if (ai && !ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Charlga is not in combat: pull her first.");
            return nullptr;
        }
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_charlga_razorflank_rework* ai = EngagedAI(handler);
        if (!ai)
            return false;
        ai->DoAction(action);
        handler->PSendSysMessage("charlga {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_CHARLGA, BOSS_CHARLGA);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_charlga_razorflank_rework* ai = CharlgaAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("charlga: {}", ai->DescribeState());
        return true;
    }

    // One stack of Boar God's Blood on the selected player (or the GM).
    bool HandleBlood(ChatHandler* handler)
    {
        boss_charlga_razorflank_rework* ai = EngagedAI(handler);
        if (!ai)
            return false;
        Player* player = handler->getSelectedPlayerOrSelf();
        uint32 const stacks = ai->TestBlood(player);
        handler->PSendSysMessage("charlga blood: {} has {} stacks.", player ? player->GetName() : "-", stacks);
        return true;
    }

    bool HandlePool(ChatHandler* handler) { return Fire(handler, ACTION_TEST_POOL, "pool"); }
    bool HandleBolt(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BOLT, "chain bolt"); }
    bool HandlePurity(ChatHandler* handler) { return Fire(handler, ACTION_TEST_PURITY, "purity (needs a drinker)"); }
    bool HandleStir(ChatHandler* handler) { return Fire(handler, ACTION_TEST_STIR, "stir (heroic, needs a stain)"); }
    bool HandleSeek(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SEEK, "seek"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "pool",   HandlePool,   SEC_GAMEMASTER, Console::No },
            { "bolt",   HandleBolt,   SEC_GAMEMASTER, Console::No },
            { "purity", HandlePurity, SEC_GAMEMASTER, Console::No },
            { "stir",   HandleStir,   SEC_GAMEMASTER, Console::No },
            { "seek",   HandleSeek,   SEC_GAMEMASTER, Console::No },
            { "blood",  HandleBlood,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_charlga_razorflank_rework()
{
    RegisterDungeonReworkCreatureAI(boss_charlga_razorflank_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("charlga", TestCommands());
}
