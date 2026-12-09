/*
 * mod-dungeon-bosses, Dire Maul D4: Alzzin the Wildshaper (11492), the East section's end boss (encounter 346, slot
 * BOSS_ALZZIN). Build spec docs/dungeons/dire-maul-1-east.md "Alzzin the Wildshaper" (AZ1-AZ10, AZ20; Build spec
 * 944-1031); handoff section 3.5 D4 digest, 3.6, 3.7 (the hard mode's arming), 3.8 (NAVMESH East 4), section 7 #12 A
 * (his path goes), #24 A (tendril clipping), section 10. Bound by apps/dbc-tools source/npcs/dire_maul/alzzin.py; the
 * rev rev_alzzin_dire_maul.sql drops his SmartAI (11492 rows 0-21, action lists 1149200-1149203: the forms, the 50%
 * wall and the minions' timed lists, the death's data 0 = 4, which the rework instance writes at his DONE) and the
 * minion's (11460 row 0). Pure rules: AlzzinLogic.h. The hard mode package's hooks: AlzzinFight.h (D4H).
 *
 *   AZ1  The shapes, 20 s each from the pull: satyr, dire wolf (+75% melee haste), tree; an emote at each.
 *   AZ2  Creeping Felvine: at the pull and at each form change a tendril grows from the Vine toward a random player
 *        (tank included), clipped at the first column or wall, 15 to 40 yd (s7 #24 A), 2 s behind its line marker,
 *        then a lasting 3 yd line: 5% / 25% / 30% Nature a second to whoever stands on it (one tick a second however
 *        many tendrils overlap). A Felvine Node (8,000 / 14,000 / 16,000) stands at its tip; its death cuts the
 *        tendril. Heroic and hard mode: every tendril alive at a form change forks (a branch 25 degrees off it) and
 *        a cut one regrows from its stump after 30 s / 25 s.
 *   AZ3  Felvine Shard: a dead Node drops a Shard (GO 301500); the first player to touch it gains +10% / +10% / +25%
 *        damage and healing for 20 s. It fades after 30 s on the floor.
 *   AZ4  Wither along the Vine, 5 s and 13 s into satyr form: a 2 s bar, then every tendril pulses: 50% / 70% / 80%
 *        Nature and the Wither DoT (Disease, 5% / 8% / 8% every 3 s for 21 s) to whoever stands on one (one pulse a
 *        player).
 *   AZ5  Enervate, 9 s into satyr form: a 2 s kickable cast on a random mana user within 30 yd; 10 s draining 4% /
 *        6% / 6% of their maximum mana a second.
 *   AZ6  Run the Vine, 2 s into wolf form: each living tendril in turn (oldest first, at most 11), a 1.5 s marker
 *        on its line (heroic and hard mode 10 yd past its tip), then he charges down it: 60% / 80% / 90% Physical
 *        (armor ignored) and Mangle's bleed.
 *   AZ7  Wolf form after the run: Mangle on his target (a 50% slow, 4% / 6% / 6% every 2 s for 20 s), Vicious Bite
 *        19319 every 7 s (stock).
 *   AZ8  Take Root, 3 s into tree form: he walks to the nearest living Node and roots (+3,000 armor), healing 2% of
 *        his health a second while that Node lives; heroic and hard mode: rooted into every tendril within 30 yd, 2%
 *        a second each. It ends with the form or when every rooted Node is dead.
 *   AZ9  The Breach at 50% / 50% / 65%: yell line 5, instance data 0 = 3 (the stock Crumble Wall 177220 opens itself),
 *        six of Alzzin's Minions through the wall at once, then 2 / 3 / 3 every 15 s. Each runs to a random spot 15
 *        yd or more from the Vine and plants a seed in 6 / 5 / 5 s (stuns pause it); a planted seed becomes a tendril
 *        from that spot to the Vine with its Node at the seed, and the imp is spent.
 *   AZ10 Felvine Pulse (heroic and hard mode): every 5 s everyone takes 3% / 4% Nature per living tendril, no cap.
 *   AZ20 His melee (fast in wolf form).
 *
 * Boss data: the kill order (a planting imp, any imp, the Node he is rooted at, any Node, then him), the interrupt
 * list (Enervate), the dispel list (the Wither DoT); no tank parking. Every firing logs one INFO line
 * "dire-maul-build alzzin <mechanic> ... hp=<pct> t=<s>"; `.dbtest diremaul alzzin info|state|satyr|wolf|tree|tendril|
 * wither|enervate|run|root|breach|pulse|shard` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was SmartAI rows; Vicious Bite 19319 is cast as
 * it is).
 */

#include "AlzzinFight.h"
#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulKitLogic.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulAlzzin;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "alzzin";
    uint8 constexpr kSchoolPhysical = 0;   // SPELL_SCHOOL_NORMAL
    uint8 constexpr kSchoolNature = 3;     // SPELL_SCHOOL_NATURE
    uint32 constexpr kForeverMs = 3600000; // a tendril "until its Node dies": an hour outlives any pull
    uint32 constexpr kPlantMarkerMs = 30000;
    uint32 constexpr kPointRoot = 1;
    uint32 constexpr kPointPlant = 2;

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    float Rand01()
    {
        static thread_local std::mt19937 rng{ std::random_device{}() };
        return std::uniform_real_distribution<float>(0.f, 1.f)(rng) * 0.999999f;
    }

    uint32 RandBelow(uint32 n)
    {
        return n ? std::min(n - 1, uint32(Rand01() * float(n))) : 0;
    }

    Vec2 Plane(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    // The vmap floor under (x, y) inside his cavern's z band (rule 51), else the cavern's floor.
    float FloorAt(WorldObject const* o, Vec2 p)
    {
        if (!o || !o->GetMap())
            return kFloorZ;
        float const z = o->GetMap()->GetHeight(o->GetPhaseMask(), p.x, p.y, kFloorZ + 4.f, true, 8.f);
        return z >= kCavernZMin && z <= kCavernZMax ? z : kFloorZ;
    }

    Position At(WorldObject const* o, Vec2 p, float orientation = 0.f)
    {
        return Position(p.x, p.y, FloorAt(o, p), orientation);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // Charmed (Turned) players are never D4's to pick or hit (AlzzinFight.h).
    bool IsTurned(Player const* player)
    {
        return player && (player->IsCharmed() || player->HasAura(SPELL_KIT_TURNED));
    }

    void SetCreatureHealth(Creature* creature, uint32 health)
    {
        if (!creature || !health || !creature->IsAlive())
            return;
        creature->SetCreateHealth(health);
        creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
        creature->UpdateMaxHealth();
        creature->SetHealth(creature->GetMaxHealth());
    }

    bool IsProp(uint32 entry)
    {
        return entry == NPC_TENDRIL_STALKER || entry == NPC_SEED_STALKER || entry == NPC_FELVINE_NODE;
    }

    AlzzinHardModeFactory& Factory()
    {
        static AlzzinHardModeFactory factory;
        return factory;
    }
}

BossMechanics::SpotBounds DireMaulAlzzin::AlzzinFloorBounds()
{
    BossMechanics::SpotBounds bounds;
    std::vector<Position> points;
    points.reserve(kCavern.size());
    for (Vec2 const& v : kCavern)
        points.emplace_back(v.x, v.y, kFloorZ);
    bounds.Polygon(std::move(points), kCavernZMin, kCavernZMax);
    for (Column const& c : kColumns)
        bounds.keepOut.push_back({ Position(c.center.x, c.center.y, kFloorZ), c.radius + 0.5f });
    return bounds;
}

// ---------------------------------------------------------------------------------------------------------------------
// Felvine Node (301645): a tendril's kill target. Rooted, never attacks or evades; Alzzin summons and tracks it (his
// SummonedCreatureDies cuts the tendril and drops the Shard).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_dm_felvine_node : public ScriptedAI
{
    explicit npc_dm_felvine_node(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        DireMaulRework::NoAssist(me);   // rule 29: every boss add, every tick
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// Alzzin's Minion (11460, in place): never fights. Alzzin walks it to its plant spot and runs its seed's clock; this
// AI only keeps it passive (no attack, no evade, no assist).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_dm_alzzins_minion : public ScriptedAI
{
    explicit npc_dm_alzzins_minion(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        DireMaulRework::NoAssist(me);   // rule 29: every boss add, every tick
    }
};

struct boss_alzzin_rework : public BossAI, public AlzzinFight
{
private:
    struct Tendril
    {
        TendrilInfo info;
        Lane lane;
        bool grown = false;
        uint64 growAtMs = 0;
    };

    struct Regrowth
    {
        uint64 dueMs = 0;
        uint32 parent = 0;
        Lane lane;
    };

    struct Shard
    {
        ObjectGuid go;
        Position at;
        uint64 expiresMs = 0;
        MechanicHandle soak;
        std::set<ObjectGuid> refused;
    };

    struct Imp
    {
        ObjectGuid guid;
        ObjectGuid seed;
        Vec2 spot;
        uint64 walkUntil = 0;
        uint32 plantedMs = 0;
        bool planting = false;
    };

    struct SatyrState
    {
        uint32 withers = 0;
        bool enervated = false;
        uint64 retryAt = 0;
    };

    struct WolfState
    {
        bool ran = false;
        uint64 mangleAt = 0;
        uint64 biteAt = 0;
    };

    struct RunLaneOut
    {
        uint32 tendril = 0;
        Lane lane;
    };

    struct RunState
    {
        bool active = false;
        std::vector<RunLaneOut> lanes;
        std::size_t next = 0;
        uint64 markAt = 0;
        uint64 resolveAt = 0;
        uint64 dashUntil = 0;   // the current dash's end: the run ends after the last one (R-1-E MINOR-8)
    };

    struct RootState
    {
        bool walking = false;
        bool rootedNow = false;
        ObjectGuid node;
        uint32 tendril = 0;
        uint64 walkUntil = 0;
        uint32 healMs = 0;
        std::set<uint32> rooted;
    };

public:
    explicit boss_alzzin_rework(Creature* creature)
        : BossAI(creature, BOSS_ALZZIN), _arena(AlzzinArena(), LeashOptions(kKey))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        _Reset();
        Cleanup(false);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup(false);     // a `.dbtest` firing out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _hardMode = _heroic && IsHardModePull(instance, SECTION_EAST);
        _tier = TierFor(_heroic, _hardMode);
        SetCreatureHealth(me, Tune::kBossHealth(_tier));
        _bounds = AlzzinFloorBounds();
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_ALZZIN;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        _engaged = true;

        _form = Form::Satyr;
        _phase = kPhaseVine;
        _formStartMs = 0;
        _beatDue = Tune::kFormMs;
        _pulseDue = Tune::kPulseEveryMs;
        _breachLatch.Arm({ Tune::kBreachPct(_tier) });

        if (_hardMode)
        {
            _hm = CreateAlzzinHardMode(*this);
            if (!_hm)
                Log("hardmode-missing", AlzzinHardModeRegistered() ? "the package opted out" : "no package registered");
        }
        if (_hm)
        {
            _hm->OnEngage(*this);
            _hmLatch.Arm(_hm->HealthThresholds());
        }
        Describe();
        Talk(_hardMode ? kSayHardModePull : kSayAggro);
        Mechanic::NoteNextCastIn(me, SPELL_ENERVATE, Ms(Tune::kEnervateAtMs));
        GrowToward(nullptr, TendrilSource::Grown, 0);
        OnBossPull(me, kKey, _hardMode);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup(false);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(kSayDeath);
        Log("death", Acore::StringFormat("tier={} tendrils={} grown={} cut={} forks={} regrown={} seeds={} shards={} "
            "imps={} runs={} roots={} killer={}", TierName(_tier), TendrilCount(), _grownCount, _cutCount, _forkCount,
            _regrowCount, _seedCount, _shardsTaken, _impsSummoned, _runs, _roots, killer ? killer->GetName() : "none"));
        Cleanup(true);
        BossAI::JustDied(killer);   // the instance writes East data 0 = 4 at his DONE (the Vine's Shard chests)
    }

    // Stalkers, seeds and Nodes are scenery or passive (never zoned into combat); the imps join the fight.
    void JustSummoned(Creature* summon) override
    {
        if (_quietSummon || IsProp(summon->GetEntry()))
        {
            summons.Summon(summon);
            return;
        }
        BossAI::JustSummoned(summon);
    }

    // RB-64 / rule 41: the hook only notes it; the next UpdateAI acts on it.
    void SummonedCreatureDies(Creature* summon, Unit* /*killer*/) override
    {
        if (summon)
            _died.push_back(summon->GetGUID());
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off his cavern, or nobody in it for 10 s: evading

        ProcessDeaths();
        UpdateBeat();
        UpdateTendrils();
        UpdateShards(diff);
        UpdateForm();
        UpdateRun();
        UpdateRoot(diff);
        UpdateBreach(diff);
        UpdatePulse();
        UpdateEnervateDrain(diff);
        Reassert(diff);
        if (_hm)
            _hm->OnUpdate(*this, diff);
        UpdateHealthMarks();
        if (_run.active || _root.walking || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        DoMeleeAttackIfReady();
    }

    bool Engaged() const { return _engaged; }

    // ----------------------------------------------------------------------------------------------------------------
    // AlzzinFight (AlzzinFight.h)
    // ----------------------------------------------------------------------------------------------------------------

    Creature* Boss() override { return me; }
    InstanceScript* Instance() override { return instance; }
    bool Heroic() const override { return _heroic; }
    bool HardMode() const override { return _hardMode; }
    Tier FightTier() const override { return _tier; }
    uint64 ClockMs() const override { return _clockMs; }
    Form CurrentForm() const override { return _form; }
    uint32 Phase() const override { return _phase; }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && InCavern(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    std::vector<TendrilInfo> Tendrils() const override
    {
        std::vector<TendrilInfo> out;
        for (Tendril const& t : _tendrils)
            if (t.grown)
                out.push_back(t.info);
        return out;
    }

    uint32 TendrilCount() const override
    {
        return uint32(std::count_if(_tendrils.begin(), _tendrils.end(), [](Tendril const& t) { return t.grown; }));
    }

    bool OnTendril(Position const& at, float padYd) const override
    {
        Vec2 const p = Plane(at);
        for (Tendril const& t : _tendrils)
            if (t.grown && DireMaulAlzzin::OnLane(t.lane, p, Tune::kTendrilHalfYd, padYd))
                return true;
        return false;
    }

    bool SeverTendril(uint32 id, char const* why) override
    {
        for (Tendril const& t : _tendrils)
            if (t.info.id == id && t.grown)
            {
                CutTendril(id, why ? why : "severed", true);
                return true;
            }
        return false;
    }

    uint32 SeverTendrilsOnLine(Position const& a, Position const& b, float halfWidthYd, char const* why) override
    {
        std::vector<uint32> ids;
        for (Tendril const& t : _tendrils)
            if (t.grown && CutCrosses(t.lane, Plane(a), Plane(b), halfWidthYd))
                ids.push_back(t.info.id);
        for (uint32 id : ids)
            CutTendril(id, why ? why : "severed", true);
        return uint32(ids.size());
    }

    std::vector<ObjectGuid> Nodes() const override
    {
        std::vector<ObjectGuid> out;
        for (Tendril const& t : _tendrils)
            if (t.grown && !t.info.node.IsEmpty())
                out.push_back(t.info.node);
        return out;
    }

    std::vector<ObjectGuid> Shards() const override
    {
        std::vector<ObjectGuid> out;
        for (Shard const& s : _shards)
            out.push_back(s.go);
        return out;
    }

    std::vector<ObjectGuid> Minions() const override
    {
        std::vector<ObjectGuid> out;
        for (Imp const& imp : _imps)
            out.push_back(imp.guid);
        return out;
    }

    bool BreachOpen() const override { return _breachOpen; }

    std::optional<Position> PickClearSpot(Position const& center, float minYd, float maxYd, float clearYd,
        float tendrilPadYd) override
    {
        std::optional<Vec2> spot = DireMaulAlzzin::PickClearSpot(Plane(center), minYd, maxYd, clearYd, tendrilPadYd,
            GrownLanes(), Rand01);
        if (!spot)
            return std::nullopt;
        return At(me, *spot);
    }

    bool BeginHeir() override
    {
        if (!_hardMode || _form == Form::Heir)
            return false;
        StopRun("heir");
        EndRoot("heir");
        RemoveFormAuras();
        me->CastSpell(me, SPELL_HEIR_BAR, false);   // the 3 s change (a look: refused or not, he changes)
        _form = Form::Heir;
        me->SetDisplayId(kDisplayHeir);
        _phase = kPhaseHeir;
        _heirWitherDue = _clockMs + Tune::kHeirWitherEveryMs;
        Talk(kSayHeir);
        Log("heir", Acore::StringFormat("tendrils={}", TendrilCount()));
        if (_hm)
            _hm->OnPhase(*this, kPhaseHeir);
        return true;
    }

    Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs) override
    {
        if (!_engaged)
            return nullptr;
        _quietSummon = true;
        Creature* c = despawnMs ? me->SummonCreature(entry, at, TEMPSUMMON_TIMED_DESPAWN, despawnMs)
            : me->SummonCreature(entry, at, TEMPSUMMON_MANUAL_DESPAWN);
        _quietSummon = false;
        return c;
    }

    void Track(MechanicHandle handle) override
    {
        if (handle)
            _tracked.push_back(handle);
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

    void Log(char const* mechanic, std::string const& detail) override
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("{}{}hp={:.1f} t={}", detail,
            detail.empty() ? "" : " ", me->GetHealthPct(), _clockMs / 1000));
    }

    // A registry hit of D4's landed on `hit` (the lines' OnHit): the package hears about players only.
    static void HazardHit(Unit* hit, Hazard kind)
    {
        Player* player = hit ? hit->ToPlayer() : nullptr;
        if (!player)
            return;
        auto* boss = dynamic_cast<boss_alzzin_rework*>(FindAlzzinFight(player->GetMap()));
        if (!boss)
            return;
        if (kind == Hazard::WitherPulse)
            boss->me->CastSpell(player, SPELL_WITHER_DOT, true);
        if (boss->_hm)
            boss->_hm->OnHazardHit(*boss, player, kind);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AZ1 the shapes, and the 20 s beat that grows the tendrils (it goes on under the Heir)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateBeat()
    {
        if (_clockMs < _beatDue)
            return;
        _beatDue = NextDue(_beatDue, Tune::kFormMs, _clockMs);
        if (_form != Form::Heir)
            SetForm(NextForm(_form), "beat");
        GrowBeatTendrils();
    }

    void SetForm(Form form, char const* why)
    {
        StopRun("form");
        EndRoot("form");
        RemoveFormAuras();
        _form = form;
        _formStartMs = _clockMs;
        _satyr = {};
        _wolf = {};
        _treeRootDone = false;
        me->CastSpell(me, SPELL_SHIFT_LOOK, true);
        switch (form)
        {
            case Form::Satyr:
                me->DeMorph();
                Talk(kEmoteSatyr);
                Mechanic::NoteNextCastIn(me, SPELL_ENERVATE, Ms(Tune::kEnervateAtMs));
                break;
            case Form::Wolf:
                me->SetDisplayId(kDisplayWolf);
                me->CastSpell(me, SPELL_DIRE_WOLF_FORM, true);
                Talk(kEmoteWolf);
                break;
            case Form::Tree:
                me->SetDisplayId(kDisplayTree);
                me->CastSpell(me, SPELL_TREE_FORM, true);
                Talk(kEmoteTree);
                break;
            default:
                break;
        }
        ++_formChanges;
        Log("form", Acore::StringFormat("form={} why={} tendrils={}", FormName(form), why, TendrilCount()));
        if (_hm)
            _hm->OnForm(*this, form);
        Describe();     // the Nodes grown before this form now rank as rootable (RankNodeAsRootable)
    }

    void RemoveFormAuras()
    {
        for (uint32 spell : { uint32(SPELL_DIRE_WOLF_FORM), uint32(SPELL_TREE_FORM) })
            me->RemoveAurasDueToSpell(spell);
    }

    // At each beat: the forks of every living tendril (heroic and hard mode), then the beat's own tendril.
    void GrowBeatTendrils()
    {
        if (Tune::kForks(_tier))
        {
            std::vector<Tendril> const alive(_tendrils.begin(), _tendrils.end());
            for (Tendril const& parent : alive)
                if (parent.grown)
                    Fork(parent);
        }
        GrowToward(nullptr, TendrilSource::Grown, 0);
    }

    void UpdateForm()
    {
        uint64 const inForm = _clockMs - _formStartMs;
        switch (_form)
        {
            case Form::Satyr:
                UpdateSatyr(inForm);
                break;
            case Form::Wolf:
                UpdateWolf(inForm);
                break;
            case Form::Tree:
                UpdateTree(inForm);
                break;
            case Form::Heir:
                if (_clockMs >= _heirWitherDue && StartWither("heir"))
                    _heirWitherDue = NextDue(_heirWitherDue, Tune::kHeirWitherEveryMs, _clockMs);
                break;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AZ2 Creeping Felvine
    // ----------------------------------------------------------------------------------------------------------------

    // A tendril from the Vine toward `toward` (a `.dbtest` pick), else a random player, tank included (rule 46: a
    // fresh one first), else a random bearing.
    void GrowToward(Player* toward, TendrilSource source, uint32 parent)
    {
        Player* target = toward;
        if (!target)
            target = PickRandom([](Player*) { return true; });
        float const aim = target ? DungeonKit::BearingTo(kVine, DungeonKit::PlaneOf(target))
            : Rand01() * DungeonKit::kTwoPi;
        std::optional<Lane> lane = VineLane(aim, Tune::kTendrilMaxYd(_tier));
        if (!lane)
        {
            Log("tendril-no-lane", Acore::StringFormat("aim={:.0f}", RadToDeg(aim)));
            return;
        }
        if (target)
            _lastTendrilTarget = target->GetGUID();
        GrowTendril(*lane, source, parent, target ? target->GetName() : "random");
    }

    void Fork(Tendril const& parent)
    {
        std::vector<float> taken;
        for (Tendril const& t : _tendrils)
            taken.push_back(t.lane.bearing);
        std::optional<Lane> lane = ForkLane(parent.lane.bearing, Rand01() < 0.5f ? 1 : -1, taken,
            Tune::kTendrilMaxYd(_tier));
        if (!lane)
        {
            // CLEAR4: no free bearing on either side; a fork never stacks on a live tendril's lane.
            Log("fork-skip", Acore::StringFormat("parent={} bearing={:.0f} taken={}", parent.info.id,
                RadToDeg(parent.lane.bearing), taken.size()));
            return;
        }
        ++_forkCount;
        GrowTendril(*lane, TendrilSource::Fork, parent.info.id, "fork");
    }

    void GrowTendril(Lane const& lane, TendrilSource source, uint32 parent, std::string const& why)
    {
        if (_tendrils.size() >= Tune::kTendrilCeiling)
        {
            if (!_tendrilCeilingLogged)
            {
                _tendrilCeilingLogged = true;
                Log("tendril-ceiling", Acore::StringFormat("count={} (rule 48: technical ceiling)", _tendrils.size()));
            }
            return;
        }
        Position const from = At(me, lane.from, lane.bearing);
        Position const to = At(me, lane.to, lane.bearing);
        _quietSummon = true;
        Creature* stalker = me->SummonCreature(NPC_TENDRIL_STALKER, from, TEMPSUMMON_MANUAL_DESPAWN);
        _quietSummon = false;
        if (!stalker)
        {
            Log("tendril-refused", Acore::StringFormat("source={} no stalker", SourceName(source)));
            return;
        }
        float const pct = Tune::kTendrilPct(_tier);
        BossMechanics::Eligibility eligible;
        eligible.excludeAuras = { SPELL_KIT_TURNED, SPELL_FELVINE_CONTACT };
        MechanicRef ref = Mechanic::Line(stalker, BossMechanics::Anchor(from), BossMechanics::Anchor(to),
            Tune::kTendrilWidthYd, Ms(Tune::kGrowMs));
        ref.Persistent(Ms(kForeverMs), Ms(Tune::kTendrilTickMs)).Damage(pct).TankDamage(pct).School(kSchoolNature)
            .Spell(SPELL_CREEPING_FELVINE).Rider(SPELL_FELVINE_CONTACT).Eligible(eligible)
            .OnHit([](Unit* hit) { HazardHit(hit, Hazard::TendrilStand); }).Crossable().Tag(TAG_TENDRIL)
            .Within(_bounds);
        if (!ref.IsValid())
        {
            stalker->DespawnOrUnsummon();
            Log("tendril-refused", Acore::StringFormat("source={} registry", SourceName(source)));
            return;
        }
        Tendril t;
        t.info.id = ++_nextTendrilId;
        t.info.source = source;
        t.info.parent = parent;
        t.info.from = from;
        t.info.to = to;
        t.info.stalker = stalker->GetGUID();
        t.info.line = ref.Handle();
        t.lane = lane;
        t.growAtMs = _clockMs + Tune::kGrowMs;
        _tendrils.push_back(t);
        Log("tendril", Acore::StringFormat("id={} source={} parent={} toward={} bearing={:.0f} length={:.1f} "
            "from=({:.1f}, {:.1f}) to=({:.1f}, {:.1f}) pct={:.0f} count={}", t.info.id, SourceName(source), parent, why,
            RadToDeg(lane.bearing), lane.length, lane.from.x, lane.from.y, lane.to.x, lane.to.y, pct,
            _tendrils.size()));
    }

    // Growth (the Node at the tip once the 2 s marker is done) and the regrowth queue.
    void UpdateTendrils()
    {
        for (Tendril& t : _tendrils)
        {
            if (t.grown || _clockMs < t.growAtMs)
                continue;
            t.grown = true;
            t.info.grownAtMs = _clockMs;
            _quietSummon = true;
            Creature* node = me->SummonCreature(NPC_FELVINE_NODE, t.info.to, TEMPSUMMON_MANUAL_DESPAWN);
            _quietSummon = false;
            if (node)
            {
                SetCreatureHealth(node, Tune::kNodeHealth(_tier));
                t.info.node = node->GetGUID();
                // CLEAR2: a quiet summon is in no one's combat, so BM sees a Node only when it is tracked (as
                // Kalendris's Shades are); untracked far fork Nodes went uncut for 60-80 s.
                Mechanic::TrackUnit(me, node);
                if (Creature* stalker = ObjectAccessor::GetCreature(*me, t.info.stalker))
                    stalker->CastSpell(node, SPELL_TENDRIL_BEAM, true);
            }
            else
                Log("node-refused", Acore::StringFormat("tendril={}", t.info.id));
            ++_grownCount;
            Log("tendril-grown", Acore::StringFormat("id={} node={} count={}", t.info.id, node ? 1 : 0,
                TendrilCount()));
            TendrilInfo const info = t.info;
            Describe();
            if (_hm)
                _hm->OnTendrilGrown(*this, info);
            break;  // one a tick: OnTendrilGrown may change the list
        }
        for (auto it = _regrowths.begin(); it != _regrowths.end();)
        {
            if (_clockMs < it->dueMs)
            {
                ++it;
                continue;
            }
            Regrowth const r = *it;
            it = _regrowths.erase(it);
            ++_regrowCount;
            GrowTendril(r.lane, TendrilSource::Regrowth, r.parent, "regrowth");
        }
    }

    // A tendril goes: its line, stalker and Node (despawned when not dead), a Shard where the Node stood, its
    // regrowth on heroic and hard mode, then OnTendrilCut. `why` "node" is a kill by players.
    void CutTendril(uint32 id, char const* why, bool despawnNode)
    {
        auto it = std::find_if(_tendrils.begin(), _tendrils.end(), [id](Tendril const& t) { return t.info.id == id; });
        if (it == _tendrils.end())
            return;
        Tendril const t = *it;
        _tendrils.erase(it);
        Mechanic::Cancel(me, t.info.line);
        if (Creature* stalker = ObjectAccessor::GetCreature(*me, t.info.stalker))
            stalker->DespawnOrUnsummon();
        Position shardAt = t.info.to;
        if (Creature* node = ObjectAccessor::GetCreature(*me, t.info.node))
        {
            shardAt = node->GetPosition();
            if (despawnNode && node->IsAlive())
                node->DespawnOrUnsummon();
            else if (!node->IsAlive())
                node->DespawnOrUnsummon(Ms(Tune::kNodeCorpseMs));  // manual despawn: the corpse goes on its own
        }
        if (t.grown)
            DropShard(shardAt);
        uint32 const regrowMs = Tune::kRegrowMs(_tier);
        if (regrowMs && t.grown)
            _regrowths.push_back({ _clockMs + regrowMs, t.info.id, t.lane });
        ++_cutCount;
        Log("tendril-cut", Acore::StringFormat("id={} why={} regrow={}s count={}", id, why, regrowMs / 1000,
            TendrilCount()));
        Describe();
        if (_root.rooted.erase(id))
            OnRootedNodeGone();
        if (_hm && t.grown)
            _hm->OnTendrilCut(*this, t.info, why);
    }

    void ProcessDeaths()
    {
        if (_died.empty())
            return;
        std::vector<ObjectGuid> const died = std::move(_died);
        _died.clear();
        for (ObjectGuid const& guid : died)
        {
            auto node = std::find_if(_tendrils.begin(), _tendrils.end(),
                [&guid](Tendril const& t) { return t.info.node == guid; });
            if (node != _tendrils.end())
            {
                CutTendril(node->info.id, "node", false);
                continue;
            }
            auto imp = std::find_if(_imps.begin(), _imps.end(), [&guid](Imp const& i) { return i.guid == guid; });
            if (imp != _imps.end())
            {
                Log("imp-dead", Acore::StringFormat("planting={} left={}", imp->planting ? 1 : 0, _imps.size() - 1));
                if (Creature* seed = ObjectAccessor::GetCreature(*me, imp->seed))
                    seed->DespawnOrUnsummon();
                _imps.erase(imp);
                ++_impsKilled;
                Describe();
            }
        }
    }

    std::vector<Lane> GrownLanes() const
    {
        std::vector<Lane> out;
        for (Tendril const& t : _tendrils)
            if (t.grown)
                out.push_back(t.lane);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AZ3 Felvine Shards (a touch takes one; the bots' Soak(1) for the damage dealers)
    // ----------------------------------------------------------------------------------------------------------------

    void DropShard(Position const& at)
    {
        Position const p = At(me, Plane(at));
        GameObject* go = me->SummonGameObject(GO_FELVINE_SHARD, p.GetPositionX(), p.GetPositionY(), p.GetPositionZ(),
            0.f, 0.f, 0.f, 0.f, 0.f, Tune::kShardLifeMs / 1000);
        if (!go)
        {
            Log("shard-refused", Acore::StringFormat("at=({:.1f}, {:.1f})", p.GetPositionX(), p.GetPositionY()));
            return;
        }
        Shard shard;
        shard.go = go->GetGUID();
        shard.at = p;
        shard.expiresMs = _clockMs + Tune::kShardLifeMs;
        BossMechanics::Eligibility eligible;
        eligible.roles = BossMechanics::Role::Damage;
        eligible.excludeAuras = { SPELL_KIT_TURNED };
        MechanicRef soak = Mechanic::Soak(me, BossMechanics::Anchor(p), Tune::kShardTouchYd, 1,
            Ms(Tune::kShardLifeMs));
        soak.Eligible(eligible).MissedSoak(BossMechanics::MissedSoakMode::Never).NoTelegraph().Tag(TAG_SHARD)
            .Within(_bounds);
        if (_hm)
            _hm->ConfigureShard(*this, go, soak);
        shard.soak = soak.Handle();
        _shards.push_back(shard);
        ++_shardsDropped;
        Log("shard", Acore::StringFormat("at=({:.1f}, {:.1f}) pct={:.0f} floor={}", p.GetPositionX(), p.GetPositionY(),
            Tune::kShardPct(_tier), _shards.size()));
    }

    void UpdateShards(uint32 diff)
    {
        _shardPollMs += diff;
        if (_shardPollMs < Tune::kShardPollMs)
            return;
        _shardPollMs = 0;
        if (_shards.empty())
            return;
        std::vector<Player*> const players = FightPlayers();
        for (auto it = _shards.begin(); it != _shards.end();)
        {
            Player* taker = nullptr;
            if (_clockMs < it->expiresMs)
                for (Player* p : players)
                {
                    if (IsTurned(p) || p->GetExactDist2d(&it->at) > Tune::kShardTouchYd)
                        continue;
                    if (_hm && !_hm->ShardAllowed(*this, p))
                    {
                        if (it->refused.insert(p->GetGUID()).second)
                            Log("shard-refused-player", Acore::StringFormat("player={}", p->GetName()));
                        continue;
                    }
                    taker = p;
                    break;
                }
            if (!taker && _clockMs < it->expiresMs)
            {
                ++it;
                continue;
            }
            Mechanic::Cancel(me, it->soak);
            if (GameObject* go = ObjectAccessor::GetGameObject(*me, it->go))
                go->DespawnOrUnsummon();
            if (taker)
            {
                me->CastSpell(taker, Tune::kShardSpell(_tier), true);
                ++_shardsTaken;
                Log("shard-taken", Acore::StringFormat("player={}", taker->GetName()));
                if (_hm)
                    _hm->OnShardTaken(*this, taker);
            }
            else
                Log("shard-faded", "");
            it = _shards.erase(it);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AZ4 Wither along the Vine and AZ5 Enervate (satyr form)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateSatyr(uint64 inForm)
    {
        if (_satyr.retryAt && _clockMs < _satyr.retryAt)
            return;
        if (_satyr.withers < 2)
        {
            uint64 const due = _satyr.withers == 0 ? Tune::kWitherFirstMs : Tune::kWitherSecondMs;
            if (inForm >= due && !me->HasUnitState(UNIT_STATE_CASTING))
            {
                if (StartWither("satyr"))
                    ++_satyr.withers;
                else
                    _satyr.retryAt = _clockMs + Tune::kRetryMs;
                return;
            }
        }
        if (!_satyr.enervated && inForm >= Tune::kEnervateAtMs && !me->HasUnitState(UNIT_STATE_CASTING))
        {
            uint8 const r = StartEnervate(nullptr);
            if (r == 1)
                _satyr.enervated = true;
            else if (r == 2)
            {
                _satyr.enervated = true;
                Log("enervate-skip", "no mana user within 30 yd");
            }
            else
                _satyr.retryAt = _clockMs + Tune::kRetryMs;
        }
    }

    // The bar (rule 15: checked), then a line on every grown tendril resolving with it: one pulse a player.
    bool StartWither(char const* why)
    {
        SpellCastResult const result = me->CastSpell(me, SPELL_WITHER_BAR, false);
        if (result != SPELL_CAST_OK)
        {
            Log("wither-bar-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        float const pct = Tune::kWitherPct(_tier);
        BossMechanics::Eligibility eligible;
        eligible.excludeAuras = { SPELL_KIT_TURNED, SPELL_WITHERED };
        uint32 lines = 0;
        for (Tendril const& t : _tendrils)
        {
            if (!t.grown)
                continue;
            MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(t.info.from), BossMechanics::Anchor(t.info.to),
                Tune::kTendrilWidthYd, Ms(Tune::kWitherBarMs));
            ref.Damage(pct).TankDamage(pct).School(kSchoolNature).Spell(SPELL_WITHER_PULSE).Rider(SPELL_WITHERED)
                .Eligible(eligible).OnHit([](Unit* hit) { HazardHit(hit, Hazard::WitherPulse); }).Tag(TAG_WITHER)
                .Within(_bounds);
            Track(ref.Handle());
            ++lines;
        }
        ++_withers;
        Log("wither", Acore::StringFormat("n={} why={} lines={} pct={:.0f} dot={}", _withers, why, lines, pct,
            Tune::kWitherDotHundredths(_tier)));
        return true;
    }

    // 1: cast; 2: nobody to cast it on; 0: refused (retry).
    uint8 StartEnervate(Player* forced)
    {
        Player* target = forced;
        if (!target)
            target = PickRandom([this](Player* p)
            {
                return p->getPowerType() == POWER_MANA && p->GetMaxPower(POWER_MANA) > 0
                    && me->IsWithinDistInMap(p, Tune::kEnervateRangeYd);
            });
        if (!target)
            return 2;
        SpellCastResult const result = me->CastSpell(target, SPELL_ENERVATE, false);
        if (result != SPELL_CAST_OK)
        {
            Log("enervate-refused", Acore::StringFormat("result={} target={}", uint32(result), target->GetName()));
            return 0;
        }
        ++_enervates;
        Log("enervate", Acore::StringFormat("n={} target={} drain={:.0f}%/s", _enervates, target->GetName(),
            Tune::kEnervateDrainPct(_tier)));
        return 1;
    }

    // The drain is the script's: each second, every player under his Enervate loses its percent of maximum mana.
    void UpdateEnervateDrain(uint32 diff)
    {
        _drainMs += diff;
        if (_drainMs < Tune::kEnervateTickMs)
            return;
        _drainMs = 0;
        for (Player* p : FightPlayers())
        {
            if (!p->HasAura(SPELL_ENERVATE, me->GetGUID()))
                continue;
            uint32 const drain = EnervateDrain(_tier, p->GetMaxPower(POWER_MANA));
            if (!drain)
                continue;
            p->ModifyPower(POWER_MANA, -int32(drain));
            me->CastSpell(p, SPELL_ENERVATE_DRAIN_LOOK, true);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AZ6 Run the Vine and AZ7 Mangle and the bite (wolf form)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateWolf(uint64 inForm)
    {
        if (!_wolf.ran && inForm >= Tune::kRunStartMs && !me->HasUnitState(UNIT_STATE_CASTING))
        {
            _wolf.ran = true;
            if (!StartRun())
                _wolf.mangleAt = _clockMs + Tune::kMangleAfterRunMs;
        }
        Unit* victim = me->GetVictim();
        if (_run.active || !victim)
            return;
        if (_wolf.mangleAt && _clockMs >= _wolf.mangleAt)
        {
            _wolf.mangleAt = 0;
            me->CastSpell(victim, SPELL_MANGLE, true);
            Log("mangle", Acore::StringFormat("target={}", victim->GetName()));
        }
        if (!_wolf.biteAt)
            _wolf.biteAt = _formStartMs + Tune::kBiteFirstMs;
        if (_clockMs >= _wolf.biteAt && me->IsWithinMeleeRange(victim))
        {
            me->CastSpell(victim, SPELL_STOCK_VICIOUS_BITE, true);
            _wolf.biteAt = NextDue(_wolf.biteAt, Tune::kBiteEveryMs, _clockMs);
        }
    }

    // The lanes are the grown tendrils at the run's start, oldest first (at most 11, rule 48).
    bool StartRun()
    {
        _run = {};
        for (Tendril const& t : _tendrils)
            if (t.grown)
                _run.lanes.push_back({ t.info.id, RunLane(t.lane.from, t.lane.to, Tune::kRunOverrunYd(_tier)) });
        if (_run.lanes.empty())
        {
            Log("run-skip", "no tendril");
            return false;
        }
        if (_run.lanes.size() > Tune::kRunLaneCeiling)
        {
            Log("run-ceiling", Acore::StringFormat("lanes={} (rule 48: technical ceiling)", _run.lanes.size()));
            _run.lanes.resize(Tune::kRunLaneCeiling);
        }
        _run.active = true;
        _run.next = 0;
        _run.markAt = _clockMs;
        ++_runs;
        me->StopMoving();
        me->GetMotionMaster()->Clear();
        Log("run", Acore::StringFormat("n={} lanes={} pct={:.0f} overrun={:.0f}", _runs, _run.lanes.size(),
            Tune::kRunPct(_tier), Tune::kRunOverrunYd(_tier)));
        return true;
    }

    // One lane's marker at a time; each resolves 1.5 s after it shows, and he charges down it as it does.
    void UpdateRun()
    {
        if (!_run.active)
            return;
        if (_run.resolveAt && _clockMs >= _run.resolveAt)
        {
            RunLaneOut const& lane = _run.lanes[_run.next - 1];
            Position const from = At(me, lane.lane.from, lane.lane.bearing);
            Position const to = At(me, lane.lane.to, lane.lane.bearing);
            me->NearTeleportTo(from.GetPositionX(), from.GetPositionY(), from.GetPositionZ(), lane.lane.bearing);
            me->GetMotionMaster()->MoveCharge(to.GetPositionX(), to.GetPositionY(), to.GetPositionZ(),
                Tune::kRunSpeedYdPerSec);
            me->CastSpell(me, SPELL_RUN_LOOK, true);
            _run.resolveAt = 0;
            _run.dashUntil = _clockMs + RunDashMs(from.GetExactDist2d(to.GetPositionX(), to.GetPositionY()));
        }
        if (_run.resolveAt || _clockMs < _run.markAt)
            return;
        // The next lane whose tendril still lives (a lane cut before its marker is skipped).
        while (_run.next < _run.lanes.size() && !HasTendril(_run.lanes[_run.next].tendril))
            ++_run.next;
        if (_run.next >= _run.lanes.size())
        {
            if (_clockMs >= _run.dashUntil)     // the last dash plays out first
                EndRun();
            return;
        }
        RunLaneOut const& lane = _run.lanes[_run.next];
        float const pct = Tune::kRunPct(_tier);
        BossMechanics::Eligibility eligible;
        eligible.excludeAuras = { SPELL_KIT_TURNED };
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(At(me, lane.lane.from)),
            BossMechanics::Anchor(At(me, lane.lane.to)), Tune::kRunWidthYd, Ms(Tune::kRunLaneWarnMs));
        ref.Damage(pct).TankDamage(pct).School(kSchoolPhysical).Spell(SPELL_RUN_THE_VINE).Rider(SPELL_MANGLE)
            .Eligible(eligible).OnHit([](Unit* hit) { HazardHit(hit, Hazard::WolfRun); }).Tag(TAG_RUN_VINE)
            .Within(_bounds);
        Track(ref.Handle());
        ++_run.next;
        _run.resolveAt = _clockMs + Tune::kRunLaneWarnMs;
        _run.markAt = _run.resolveAt;
        Log("run-lane", Acore::StringFormat("n={} of={} tendril={} length={:.1f}", _run.next, _run.lanes.size(),
            lane.tendril, lane.lane.length));
    }

    void EndRun()
    {
        _run.active = false;
        _wolf.mangleAt = _clockMs + Tune::kMangleAfterRunMs;
        Rechase();
        Log("run-end", Acore::StringFormat("lanes={}", _run.lanes.size()));
    }

    void StopRun(char const* why)
    {
        if (!_run.active)
            return;
        Log("run-stop", Acore::StringFormat("why={} done={} of={}", why, _run.next, _run.lanes.size()));
        _run = {};
        Rechase();
    }

    // His chase back on his victim after a run, a walk or a root.
    void Rechase()
    {
        me->GetMotionMaster()->Clear();
        if (Unit* victim = me->GetVictim())
            me->GetMotionMaster()->MoveChase(victim);
    }

    bool HasTendril(uint32 id) const
    {
        return std::any_of(_tendrils.begin(), _tendrils.end(), [id](Tendril const& t) { return t.info.id == id; });
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AZ8 Take Root (tree form)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateTree(uint64 inForm)
    {
        if (!_treeRootDone && inForm >= Tune::kRootAtMs && !me->HasUnitState(UNIT_STATE_CASTING))
        {
            _treeRootDone = true;
            StartRoot();
        }
    }

    // The walk to the Node, then the heal while rooted (any form: `.dbtest` roots him anywhere).
    void UpdateRoot(uint32 diff)
    {
        if (_root.walking)
        {
            Creature* node = ObjectAccessor::GetCreature(*me, _root.node);
            bool const arrived = node && me->GetExactDist2d(node) <= Tune::kRootReachYd + 1.f;
            if (!node || !node->IsAlive())
            {
                Log("root-walk-lost", "the Node died on the way");
                EndRoot("node-dead");
            }
            else if (arrived || _clockMs >= _root.walkUntil)
            {
                if (!arrived)
                    Log("root-walk-timeout", Acore::StringFormat("dist={:.1f}", me->GetExactDist2d(node)));
                Root();
            }
        }
        if (!_root.rootedNow)
            return;
        _root.healMs += diff;
        if (_root.healMs < Tune::kRootHealTickMs)
            return;
        _root.healMs = 0;
        uint32 const rooted = uint32(_root.rooted.size());
        int32 const heal = int32(RootHealPerTick(me->GetMaxHealth(), rooted));
        if (heal > 0)
            me->CastCustomSpell(me, SPELL_WILD_REGENERATION, &heal, nullptr, nullptr, true);
    }

    void StartRoot()
    {
        Creature* nearest = nullptr;
        uint32 nearestId = 0;
        float best = 1e9f;
        for (Tendril const& t : _tendrils)
        {
            Creature* node = t.grown ? ObjectAccessor::GetCreature(*me, t.info.node) : nullptr;
            if (!node || !node->IsAlive() || !MayRoot(_tier, t.info.grownAtMs, _formStartMs))
                continue;
            float const d = me->GetExactDist2d(node);
            if (d < best)
            {
                best = d;
                nearest = node;
                nearestId = t.info.id;
            }
        }
        if (!nearest)
        {
            Log("root-skip", "no living Node");
            return;
        }
        Talk(kSayTakeRoot);
        _root = {};
        _root.walking = true;
        _root.node = nearest->GetGUID();
        _root.tendril = nearestId;
        _root.walkUntil = _clockMs + Tune::kRootWalkMaxMs;
        ++_roots;
        Vec2 const node = DungeonKit::PlaneOf(nearest);
        Vec2 const here = DungeonKit::PlaneOf(me);
        float const d = DungeonKit::Distance(here, node);
        Vec2 const stand = d > Tune::kRootReachYd ? DungeonKit::Advance(here, DungeonKit::BearingTo(here, node),
            d - Tune::kRootReachYd) : here;
        Position const dest = At(me, stand);
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MovePoint(kPointRoot, dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(),
            FORCED_MOVEMENT_NONE, 0.f, 0.f, true, true, MOTION_SLOT_CONTROLLED);    // over his chase
        Log("root-start", Acore::StringFormat("n={} node-tendril={} dist={:.1f}", _roots, nearestId, d));
    }

    void Root()
    {
        _root.walking = false;
        me->StopMoving();
        me->GetMotionMaster()->Clear();
        me->SetControlled(true, UNIT_STATE_ROOT);
        me->CastSpell(me, SPELL_TAKE_ROOT, true);
        me->CastSpell(me, SPELL_ROOT_LOOK, true);
        std::vector<RootCandidate> candidates{ { _root.tendril, -1.f } };   // the Node he walked to always roots
        float const radius = Tune::kRootRadiusYd(_tier);
        if (radius > 0.f)
        {
            Vec2 const here = DungeonKit::PlaneOf(me);
            for (Tendril const& t : _tendrils)
            {
                if (t.info.id == _root.tendril || !t.grown || !MayRoot(_tier, t.info.grownAtMs, _formStartMs))
                    continue;
                float const d = DungeonKit::SegmentDistance(t.lane.from, t.lane.to, here);
                if (d <= radius)
                    candidates.push_back({ t.info.id, d });
            }
        }
        std::size_t const qualifying = candidates.size();
        for (uint32 id : CapRooted(_tier, std::move(candidates)))
            _root.rooted.insert(id);
        if (_root.rooted.size() < qualifying)
            Log("root-cap", Acore::StringFormat("qualifying={} rooted={} cap={}", qualifying, _root.rooted.size(),
                Tune::kRootCap(_tier)));
        _root.rootedNow = true;
        _root.healMs = 0;
        Rechase();      // rooted: he swings at whoever comes to him
        Describe();
        Log("rooted", Acore::StringFormat("tendrils={} heal={:.0f}%/s", _root.rooted.size(),
            Tune::kRootHealPct * float(_root.rooted.size())));
    }

    void OnRootedNodeGone()
    {
        if (!_root.rootedNow)
            return;
        if (_root.rooted.empty())
            EndRoot("cut");
        else
            Describe();
    }

    void EndRoot(char const* why)
    {
        bool const was = _root.walking || _root.rootedNow;
        _root = {};
        me->SetControlled(false, UNIT_STATE_ROOT);
        for (uint32 spell : { uint32(SPELL_TAKE_ROOT), uint32(SPELL_ROOT_LOOK) })
            me->RemoveAurasDueToSpell(spell);
        if (!was)
            return;
        Rechase();
        Describe();
        Log("root-end", Acore::StringFormat("why={}", why));
    }

    std::vector<ObjectGuid> RootedNodes() const
    {
        std::vector<ObjectGuid> out;
        for (Tendril const& t : _tendrils)
            if (_root.rooted.count(t.info.id) && !t.info.node.IsEmpty())
                out.push_back(t.info.node);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AZ9 the Breach
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateHealthMarks()
    {
        float const pct = me->GetHealthPct();
        if (!_breachLatch.Crossed(pct).empty())
            OpenBreach();
        if (_hm)
            for (float mark : _hmLatch.Crossed(pct))
                _hm->OnHealthPct(*this, mark);
    }

    void OpenBreach()
    {
        if (_breachOpen)
            return;
        _breachOpen = true;
        _breachLatch.Clear();
        Talk(kSayBreach);
        if (instance)
            instance->SetData(DATA_EAST_WING, kEastAlzzinHalf);    // the stock Crumble Wall 177220 opens itself
        uint32 const n = SendWave(Tune::kBreachFirstWave);
        _waveDue = _clockMs + Tune::kWaveEveryMs;
        _phase = kPhaseBreach;
        Log("breach", Acore::StringFormat("imps={} wave={} plant={}s", n, Tune::kWaveSize(_tier),
            Tune::kPlantMs(_tier) / 1000));
        if (_hm)
            _hm->OnPhase(*this, kPhaseBreach);
    }

    void UpdateBreach(uint32 diff)
    {
        if (!_breachOpen)
            return;
        if (_clockMs >= _waveDue)
        {
            _waveDue = NextDue(_waveDue, Tune::kWaveEveryMs, _clockMs);
            uint32 const n = SendWave(Tune::kWaveSize(_tier));
            Log("wave", Acore::StringFormat("imps={} alive={}", n, _imps.size()));
        }
        UpdateImps(diff);
    }

    uint32 SendWave(uint32 want)
    {
        uint32 const n = WaveCount(want, uint32(_imps.size()));
        if (n < want && !_impCeilingLogged)
        {
            _impCeilingLogged = true;
            Log("imp-ceiling", Acore::StringFormat("alive={} (rule 48: technical ceiling)", _imps.size()));
        }
        for (uint32 i = 0; i < n; ++i)
        {
            Vec2 const jitter = DungeonKit::Advance(kWall, Rand01() * DungeonKit::kTwoPi, Rand01() * 2.f);
            Creature* imp = me->SummonCreature(NPC_ALZZINS_MINION, Position(jitter.x, jitter.y, kWallZ, 0.f),
                TEMPSUMMON_MANUAL_DESPAWN);
            if (!imp)
                continue;
            SetCreatureHealth(imp, Tune::kMinionHealth(_tier));
            Imp state;
            state.guid = imp->GetGUID();
            std::optional<Vec2> spot = PickPlantSpot(Rand01);
            state.spot = spot ? *spot : DungeonKit::PlaneOf(imp);
            state.walkUntil = _clockMs + Tune::kPlantWalkMaxMs;
            imp->GetMotionMaster()->Clear();
            imp->GetMotionMaster()->MovePoint(kPointPlant, At(me, state.spot));
            _imps.push_back(state);
            ++_impsSummoned;
        }
        Describe();
        return n;
    }

    // The imps' walks and seeds: a stunned imp's seed waits (designer question: stuns pause the plant).
    void UpdateImps(uint32 diff)
    {
        std::vector<ObjectGuid> spent;
        for (Imp& imp : _imps)
        {
            Creature* c = ObjectAccessor::GetCreature(*me, imp.guid);
            if (!c || !c->IsAlive())
                continue;
            if (!imp.planting)
            {
                bool const there = DungeonKit::Distance(DungeonKit::PlaneOf(c), imp.spot) <= Tune::kPlantArriveYd;
                if (!there && _clockMs < imp.walkUntil)
                    continue;
                if (!there)
                {
                    imp.spot = DungeonKit::PlaneOf(c);
                    Log("plant-walk-timeout", Acore::StringFormat("at=({:.1f}, {:.1f})", imp.spot.x, imp.spot.y));
                }
                imp.planting = true;
                imp.plantedMs = 0;
                c->StopMoving();
                c->GetMotionMaster()->Clear();
                c->AddAura(SPELL_PLANT_SEED, c);
                if (Aura* marker = c->GetAura(SPELL_PLANT_SEED))
                    marker->SetDuration(int32(kPlantMarkerMs));
                _quietSummon = true;
                if (Creature* seed = me->SummonCreature(NPC_SEED_STALKER, At(me, imp.spot), TEMPSUMMON_MANUAL_DESPAWN))
                {
                    seed->CastSpell(seed, SPELL_SEED_LOOK, true);
                    imp.seed = seed->GetGUID();
                }
                _quietSummon = false;
                Describe();
                Log("plant", Acore::StringFormat("at=({:.1f}, {:.1f}) in={}s", imp.spot.x, imp.spot.y,
                    Tune::kPlantMs(_tier) / 1000));
                continue;
            }
            if (c->HasUnitState(UNIT_STATE_STUNNED))
                continue;
            imp.plantedMs += diff;
            if (imp.plantedMs < Tune::kPlantMs(_tier))
                continue;
            spent.push_back(imp.guid);
        }
        for (ObjectGuid const& guid : spent)
        {
            auto it = std::find_if(_imps.begin(), _imps.end(), [&guid](Imp const& i) { return i.guid == guid; });
            if (it == _imps.end())
                continue;
            Imp const imp = *it;
            _imps.erase(it);
            if (Creature* seed = ObjectAccessor::GetCreature(*me, imp.seed))
                seed->DespawnOrUnsummon();
            if (Creature* c = ObjectAccessor::GetCreature(*me, imp.guid))
                c->DespawnOrUnsummon();     // spent into its seed (designer question: one seed an imp)
            Lane const lane = SeedLane(imp.spot);
            ++_seedCount;
            Log("seed", Acore::StringFormat("at=({:.1f}, {:.1f}) length={:.1f}", imp.spot.x, imp.spot.y, lane.length));
            if (lane.length + 1e-3f >= Tune::kSeedTendrilMinYd)
                GrowTendril(lane, TendrilSource::Seed, 0, "seed");
            else
                Log("seed-too-short", Acore::StringFormat("length={:.1f}", lane.length));
            Describe();
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AZ10 Felvine Pulse (heroic and hard mode)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdatePulse()
    {
        if (Tune::kPulsePct(_tier) <= 0.f || _clockMs < _pulseDue)
            return;
        _pulseDue = NextDue(_pulseDue, Tune::kPulseEveryMs, _clockMs);
        Pulse();
    }

    void Pulse()
    {
        uint32 const tendrils = TendrilCount();
        float const pct = PulsePct(_tier, tendrils);
        uint32 hit = 0;
        if (pct > 0.f)
            for (Player* p : FightPlayers())
            {
                if (IsTurned(p) || !p->IsInCombat())
                    continue;   // in-combat enemies only (the AoE rule)
                int32 const amount = int32(RefFlatOn(p, pct));
                me->CastCustomSpell(p, SPELL_FELVINE_PULSE, &amount, nullptr, nullptr, true);
                ++hit;
            }
        ++_pulses;
        if (tendrils != _lastPulseCount)
        {
            _lastPulseCount = tendrils;
            Log("pulse", Acore::StringFormat("n={} tendrils={} pct={:.0f} hit={}", _pulses, tendrils, pct, hit));
        }
        if (_hm)
            _hm->OnFelvinePulse(*this, tendrils);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 25: his shape's aura and look, every second
    // ----------------------------------------------------------------------------------------------------------------

    void Reassert(uint32 diff)
    {
        _reassertMs += diff;
        if (_reassertMs < 1000)
            return;
        _reassertMs = 0;
        uint32 display = 0;
        switch (_form)
        {
            case Form::Wolf:
                display = kDisplayWolf;
                if (!me->HasAura(SPELL_DIRE_WOLF_FORM))
                    me->CastSpell(me, SPELL_DIRE_WOLF_FORM, true);
                break;
            case Form::Tree:
                display = kDisplayTree;
                if (!me->HasAura(SPELL_TREE_FORM))
                    me->CastSpell(me, SPELL_TREE_FORM, true);
                break;
            case Form::Heir:
                display = kDisplayHeir;
                break;
            default:
                break;
        }
        if (display && me->GetDisplayId() != display)
            me->SetDisplayId(display);
        if (_root.rootedNow && !me->HasAura(SPELL_TAKE_ROOT))
            me->CastSpell(me, SPELL_TAKE_ROOT, true);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data (spec "Boss data")
    // ----------------------------------------------------------------------------------------------------------------

    void Describe()
    {
        if (!_engaged)
            return;
        using namespace BossMechanics;
        Descriptor d;
        d.targets.emplace_back(NPC_ALZZINS_MINION, 5, Who::Dps, BossMechanics::Condition::HasAura(SPELL_PLANT_SEED));
        d.targets.emplace_back(NPC_ALZZINS_MINION, 4, Who::Dps);
        for (ObjectGuid const& node : RootedNodes())
            d.targets.push_back(TargetEntry::ForUnit(node.GetRawValue(), 3, Who::Dps));
        // CLEAR4: one entry per Node the next Tree may root, so the bots leave the fresh near cluster for them.
        for (Tendril const& t : _tendrils)
            if (t.grown && !t.info.node.IsEmpty()
                && RankNodeAsRootable(_tier, uint32(t.info.grownAtMs), uint32(_formStartMs), _root.rootedNow))
                d.targets.push_back(TargetEntry::ForUnit(t.info.node.GetRawValue(), 3, Who::Dps));
        d.targets.emplace_back(NPC_FELVINE_NODE, 2, Who::Dps);
        d.targets.emplace_back(NPC_ALZZIN, 1, Who::Dps);
        d.interrupts.emplace_back(NPC_ALZZIN, SPELL_ENERVATE, 1);
        d.dispels.emplace_back(SPELL_WITHER_DOT, 1);
        d.phase = _phase;
        if (_hm)
            _hm->DescribeExtra(*this, d);
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul alzzin` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Satyr,
        Wolf,
        Tree,
        Tendril,
        Wither,
        Enervate,
        Run,
        Root,
        Breach,
        Pulse,
        Shard,
    };

    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!_engaged || !me->IsEngaged())
            return "Alzzin must be in combat (the fight's clocks start at the pull).";
        Player* forced = CountsAsPlayer(who) ? who : nullptr;
        switch (mechanic)
        {
            case TestMechanic::Satyr:
            case TestMechanic::Wolf:
            case TestMechanic::Tree:
                if (_form == Form::Heir)
                    return "He is the Heir: the shapes are over.";
                SetForm(mechanic == TestMechanic::Satyr ? Form::Satyr : mechanic == TestMechanic::Wolf ? Form::Wolf
                    : Form::Tree, "test");
                break;
            case TestMechanic::Tendril:
                GrowToward(forced, TendrilSource::Grown, 0);
                break;
            case TestMechanic::Wither:
                if (!StartWither("test"))
                    return "The bar was refused (see the log).";
                break;
            case TestMechanic::Enervate:
                if (StartEnervate(forced) != 1)
                    return "No Enervate (no mana user in range, or the cast was refused).";
                break;
            case TestMechanic::Run:
                if (_run.active)
                    return "A run is going already.";
                if (!StartRun())
                    return "No run (no grown tendril).";
                break;
            case TestMechanic::Root:
                if (_root.walking || _root.rootedNow)
                    return "He is rooting already.";
                StartRoot();
                break;
            case TestMechanic::Breach:
                if (_breachOpen)
                    SendWave(Tune::kWaveSize(_tier));
                else
                    OpenBreach();
                break;
            case TestMechanic::Pulse:
                Pulse();
                break;
            case TestMechanic::Shard:
                DropShard(forced ? forced->GetPosition() : me->GetPosition());
                break;
        }
        return {};
    }

    char const* TierText() const { return TierName(_tier); }

    std::string TestState() const
    {
        std::string state = Acore::StringFormat("t={}s tier={} hp={:.1f} form={} phase={} tendrils={} growing={} "
            "regrowths={} nodes={} shards={} imps={} breach={} run={} rooted={} withers={} enervates={} runs={} "
            "roots={} seeds={} pulses={} next-beat={}s", _clockMs / 1000, TierName(_tier), me->GetHealthPct(),
            FormName(_form), _phase, TendrilCount(), _tendrils.size() - TendrilCount(), _regrowths.size(),
            Nodes().size(), _shards.size(), _imps.size(), _breachOpen ? 1 : 0, _run.active ? 1 : 0,
            _root.rooted.size(), _withers, _enervates, _runs, _roots, _seedCount, _pulses,
            _beatDue > _clockMs ? (_beatDue - _clockMs) / 1000 : 0);
        if (_hm)
            state += " hm=[" + _hm->Describe() + "]";
        else if (_hardMode)
            state += " hm=missing";
        return state;
    }

private:
    // A random fight player D4 may pick (rule 5): not Turned, the package's Pickable, `extra`; rule 46: not the last
    // tendril's target while another qualifies.
    template <class Pred>
    Player* PickRandom(Pred extra)
    {
        std::vector<Player*> all;
        for (Player* p : FightPlayers())
            if (!IsTurned(p) && extra(p) && (!_hm || _hm->Pickable(*this, p)))
                all.push_back(p);
        if (all.empty())
            return nullptr;
        std::vector<Player*> fresh;
        for (Player* p : all)
            if (p->GetGUID() != _lastTendrilTarget)
                fresh.push_back(p);
        std::vector<Player*> const& from = fresh.empty() ? all : fresh;
        return from[RandBelow(uint32(from.size()))];
    }

    // RB-1: every aura, shape, unit, object, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    // OnEnd first, with the fight still whole.
    void Cleanup(bool won)
    {
        if (_hm)
        {
            _hm->OnEnd(*this, won);
            _hm.reset();
        }
        for (MechanicHandle const& handle : _tracked)
            Mechanic::Cancel(me, handle);
        _tracked.clear();
        for (Tendril const& t : _tendrils)
            Mechanic::Cancel(me, t.info.line);
        for (Shard const& s : _shards)
        {
            Mechanic::Cancel(me, s.soak);
            if (GameObject* go = ObjectAccessor::GetGameObject(*me, s.go))
                go->DespawnOrUnsummon();
        }
        if (_engaged)
            Mechanic::EndEncounter(me);
        summons.DespawnAll();
        me->SetControlled(false, UNIT_STATE_ROOT);
        for (uint32 spell : { uint32(SPELL_DIRE_WOLF_FORM), uint32(SPELL_TREE_FORM), uint32(SPELL_TAKE_ROOT),
                 uint32(SPELL_ROOT_LOOK) })
            me->RemoveAurasDueToSpell(spell);
        me->DeMorph();
        if (instance)
            for (uint32 spell : { uint32(SPELL_WITHER_DOT), uint32(SPELL_ENERVATE), uint32(SPELL_MANGLE),
                     uint32(SPELL_FELVINE_SHARD), uint32(SPELL_FELVINE_SHARD_HM), uint32(SPELL_FELVINE_CONTACT),
                     uint32(SPELL_WITHERED) })
                instance->DoRemoveAurasDueToSpellOnPlayers(spell);
        _tendrils.clear();
        _regrowths.clear();
        _shards.clear();
        _imps.clear();
        _died.clear();
        _run = {};
        _root = {};
        _satyr = {};
        _wolf = {};
        _breachLatch.Clear();
        _hmLatch.Clear();
        _bounds = {};
        _engaged = false;
        _heroic = false;
        _hardMode = false;
        _tier = Tier::Normal;
        _form = Form::Satyr;
        _phase = kPhaseVine;
        _clockMs = 0;
        _formStartMs = 0;
        _beatDue = 0;
        _pulseDue = 0;
        _waveDue = 0;
        _heirWitherDue = 0;
        _treeRootDone = false;
        _shardPollMs = 0;
        _drainMs = 0;
        _reassertMs = 0;
        _nextTendrilId = 0;
        _lastTendrilTarget.Clear();
        _breachOpen = false;
        _tendrilCeilingLogged = false;
        _impCeilingLogged = false;
        _quietSummon = false;
        _formChanges = _grownCount = _cutCount = _forkCount = _regrowCount = _seedCount = 0;
        _shardsDropped = _shardsTaken = _impsSummoned = _impsKilled = 0;
        _withers = _enervates = _runs = _roots = _pulses = 0;
        _lastPulseCount = 0;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    BossMechanics::SpotBounds _bounds;
    std::unique_ptr<AlzzinHardMode> _hm;
    ThresholdLatch _breachLatch;
    ThresholdLatch _hmLatch;
    std::vector<MechanicHandle> _tracked;       // Wither lines, run lanes, the package's handles
    std::vector<Tendril> _tendrils;             // growing and grown, oldest first
    std::vector<Regrowth> _regrowths;
    std::vector<Shard> _shards;
    std::vector<Imp> _imps;
    std::vector<ObjectGuid> _died;              // summons dead since the last tick (rule 41)
    RunState _run;
    RootState _root;
    SatyrState _satyr;
    WolfState _wolf;
    ObjectGuid _lastTendrilTarget;
    Tier _tier = Tier::Normal;
    Form _form = Form::Satyr;
    uint32 _phase = kPhaseVine;
    uint64 _clockMs = 0;                        // ms since the pull: every timer of the fight
    uint64 _formStartMs = 0;
    uint64 _beatDue = 0;
    uint64 _pulseDue = 0;
    uint64 _waveDue = 0;
    uint64 _heirWitherDue = 0;
    uint32 _shardPollMs = 0;
    uint32 _drainMs = 0;
    uint32 _reassertMs = 0;
    uint32 _nextTendrilId = 0;
    uint32 _formChanges = 0;
    uint32 _grownCount = 0;
    uint32 _cutCount = 0;
    uint32 _forkCount = 0;
    uint32 _regrowCount = 0;
    uint32 _seedCount = 0;
    uint32 _shardsDropped = 0;
    uint32 _shardsTaken = 0;
    uint32 _impsSummoned = 0;
    uint32 _impsKilled = 0;
    uint32 _withers = 0;
    uint32 _enervates = 0;
    uint32 _runs = 0;
    uint32 _roots = 0;
    uint32 _pulses = 0;
    uint32 _lastPulseCount = 0;
    bool _engaged = false;
    bool _heroic = false;
    bool _hardMode = false;
    bool _breachOpen = false;
    bool _treeRootDone = false;
    bool _tendrilCeilingLogged = false;
    bool _impCeilingLogged = false;
    bool _quietSummon = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// The hard mode package's registry (AlzzinFight.h)
// ---------------------------------------------------------------------------------------------------------------------

void DireMaulAlzzin::RegisterAlzzinHardMode(AlzzinHardModeFactory factory)
{
    Factory() = std::move(factory);
}

std::unique_ptr<AlzzinHardMode> DireMaulAlzzin::CreateAlzzinHardMode(AlzzinFight& fight)
{
    return Factory() ? Factory()(fight) : nullptr;
}

bool DireMaulAlzzin::AlzzinHardModeRegistered()
{
    return bool(Factory());
}

AlzzinFight* DireMaulAlzzin::FindAlzzinFight(Map* map)
{
    InstanceMap* instanceMap = map ? map->ToInstanceMap() : nullptr;
    InstanceScript* instance = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
    if (!instance)
        return nullptr;
    Creature* boss = map->GetCreature(instance->GetGuidData(kGuidBossBase + BOSS_ALZZIN));
    auto* ai = boss && boss->IsAIEnabled ? dynamic_cast<boss_alzzin_rework*>(boss->AI()) : nullptr;
    return ai && ai->Engaged() ? ai : nullptr;
}

namespace
{
    boss_alzzin_rework* FindAlzzinAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_ALZZIN);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_alzzin_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Alzzin is not running boss_alzzin_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_alzzin_rework::TestMechanic mechanic, char const* what)
    {
        boss_alzzin_rework* ai = FindAlzzinAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Alzzin: {} fired ({} numbers).", what, ai->TierText());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_ALZZIN, BOSS_ALZZIN);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_alzzin_rework* ai = FindAlzzinAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Alzzin: {}", ai->TestState());
        return true;
    }

    bool HandleSatyr(ChatHandler* handler)
    {
        return Fire(handler, boss_alzzin_rework::TestMechanic::Satyr, "satyr form (AZ1, a beat's shape, no tendril)");
    }

    bool HandleWolf(ChatHandler* handler)
    {
        return Fire(handler, boss_alzzin_rework::TestMechanic::Wolf, "wolf form (AZ1; the run 2 s in)");
    }

    bool HandleTree(ChatHandler* handler)
    {
        return Fire(handler, boss_alzzin_rework::TestMechanic::Tree, "tree form (AZ1; Take Root 3 s in)");
    }

    bool HandleTendril(ChatHandler* handler)
    {
        return Fire(handler, boss_alzzin_rework::TestMechanic::Tendril,
            "a tendril (AZ2: toward the selected player, else a random one)");
    }

    bool HandleWither(ChatHandler* handler)
    {
        return Fire(handler, boss_alzzin_rework::TestMechanic::Wither, "Wither along the Vine (AZ4)");
    }

    bool HandleEnervate(ChatHandler* handler)
    {
        return Fire(handler, boss_alzzin_rework::TestMechanic::Enervate,
            "Enervate (AZ5: the selected mana user, else a random one)");
    }

    bool HandleRun(ChatHandler* handler)
    {
        return Fire(handler, boss_alzzin_rework::TestMechanic::Run, "Run the Vine (AZ6, any form)");
    }

    bool HandleRoot(ChatHandler* handler)
    {
        return Fire(handler, boss_alzzin_rework::TestMechanic::Root, "Take Root (AZ8, any form)");
    }

    bool HandleBreach(ChatHandler* handler)
    {
        return Fire(handler, boss_alzzin_rework::TestMechanic::Breach,
            "the Breach (AZ9: opens it, or sends one more wave)");
    }

    bool HandlePulse(ChatHandler* handler)
    {
        return Fire(handler, boss_alzzin_rework::TestMechanic::Pulse, "Felvine Pulse (AZ10; none on normal)");
    }

    bool HandleShard(ChatHandler* handler)
    {
        return Fire(handler, boss_alzzin_rework::TestMechanic::Shard,
            "a Felvine Shard (AZ3: at the selected player's feet)");
    }

    ChatCommandTable const& AlzzinTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,     SEC_GAMEMASTER, Console::No },
            { "state",    HandleState,    SEC_GAMEMASTER, Console::No },
            { "satyr",    HandleSatyr,    SEC_GAMEMASTER, Console::No },
            { "wolf",     HandleWolf,     SEC_GAMEMASTER, Console::No },
            { "tree",     HandleTree,     SEC_GAMEMASTER, Console::No },
            { "tendril",  HandleTendril,  SEC_GAMEMASTER, Console::No },
            { "wither",   HandleWither,   SEC_GAMEMASTER, Console::No },
            { "enervate", HandleEnervate, SEC_GAMEMASTER, Console::No },
            { "run",      HandleRun,      SEC_GAMEMASTER, Console::No },
            { "root",     HandleRoot,     SEC_GAMEMASTER, Console::No },
            { "breach",   HandleBreach,   SEC_GAMEMASTER, Console::No },
            { "pulse",    HandlePulse,    SEC_GAMEMASTER, Console::No },
            { "shard",    HandleShard,    SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_alzzin_rework()
{
    RegisterDungeonReworkCreatureAI(boss_alzzin_rework, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_dm_felvine_node, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_dm_alzzins_minion, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss("alzzin", AlzzinTestCommands());
}
