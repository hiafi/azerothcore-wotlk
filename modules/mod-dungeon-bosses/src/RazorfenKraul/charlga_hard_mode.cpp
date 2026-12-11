/*
 * mod-dungeon-bosses, Razorfen Kraul D8H: Our New Allies (The Plagued Well), Charlga Razorflank's hard mode (heroic,
 * armed by the trigger Vial of Tainted Blood; handoff section 3.7, s3.5 D8H digest, s7 #7 A, #13 A, #27 A, #30 A,
 * #33 A; build spec docs/dungeons/razorfen-kraul-rework.md S:1077-1119, 1149-1171). WP-S0 wrote the stub; WP-D8H
 * filled it. Everything runs on D8's hooks (CharlgaFight.h); D8's boss_charlga_razorflank_rework.cpp is never edited.
 *
 *   OurNewAllies      the package (CharlgaHardMode), one per hard mode pull, registered from AddSC_charlga_hard_mode:
 *                     stage 1 (100 to 50%) one pool in three is tainted (darkens 2 s after it rises; a player's
 *                     drink: Plagued Blood, no power; her drink: a Swollen stack lost and Plague Bolts for 20 s, each
 *                     bolt leaving a 4 yd patch under its targets); stage 2 (50% to her fall) two Risen Death's Head
 *                     every 30 s walk to pools, tainted first (a pure drink: her stack, the stain, an 8 yd burst; a
 *                     tainted drink: a Plagued Abomination); her fall (D8's LethalGuard) then 5 s later the rise as
 *                     the risen crone (Health::kRisenCrone, display 6120); stage 3 no pools, Plague Bolt a Disease,
 *                     Festering Ground (the stains grow 1 yd per 10 s, cap 8 yd), Bloat and Rot. The numbers over
 *                     heroic go into D8's Numbers() at the pull.
 *   npc_rfk_risen_deaths_head    301894: rises 2 s, walks (RazorfenKraulKit::Walker, slows and roots honored) to a
 *                     pool, drinks 2 s (the kit's latch), never fights.
 *   npc_rfk_plagued_abomination  301895: the tank holds it beside her (s7 #30 A); a 2 s cleave bar (40% in an 8 yd
 *                     frontal, the tank's hit on landing) and its 8 yd cloud (5% a second).
 *   npc_rfk_plague_patch          301897: wears a Plague Bolt patch's goo (the package's PuddleField deals the tick).
 *   spell_rfk_vial_of_tainted_blood  the trigger vial's use (220790): heroic, out of combat, Charlga alive and out of
 *                     combat, slot 9 not DONE, a human user; it sets the flag first (DATA_HARD_MODE_ARM, rule 98),
 *                     then her drink and "Our new allies will avenge us!". The loot bit is the instance's at the pull.
 *
 * Pure rules and numbers: CharlgaHardModeLogic.h. Every firing logs one INFO line "razorfen-kraul-build allies
 * <mechanic> hp=<pct> t=<s> ...". `.dbtest kraul allies <info|state|vial|risen|taint|plague>`. Mirrored stock code
 * (AGENTS.md credit rule): none.
 */

#include "BossMechanics.h"
#include "CharlgaFight.h"
#include "CharlgaHardModeLogic.h"
#include "CharlgaLogic.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "PassiveAI.h"
#include "Player.h"
#include "Random.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;
using namespace RazorfenKraulAllies;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using RazorfenKraulCharlga::CharlgaCast;
using RazorfenKraulCharlga::CharlgaFight;
using RazorfenKraulCharlga::Drinker;
using RazorfenKraulCharlga::Patch;

namespace
{
    char constexpr kKey[] = "allies";

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // The exact body health of a hard mode unit (the Dire Maul hard mode precedent; Reset's SelectLevel undoes it).
    void SetBodyHealth(Creature* creature, uint32 health)
    {
        if (!creature || !health || !creature->IsAlive())
            return;
        creature->SetCreateHealth(health);
        creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
        creature->UpdateMaxHealth();
        creature->SetHealth(creature->GetMaxHealth());
    }

    // A floor z under `p` (the vmap height near its z), else its own z.
    float FloorZ(WorldObject const* ref, float x, float y, float z)
    {
        float const h = ref->GetMap()->GetHeight(ref->GetPhaseMask(), x, y, z + 2.f, true, 10.f);
        return h > INVALID_HEIGHT ? h : z;
    }

    DungeonKit::RegistryHitSpec HitSpec(float pct, uint32 spellId, uint32 tag, bool weakened, uint8 school)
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

    DungeonKit::BarSpec constexpr kRisenDrinkBar{ .spell = SPELL_RISEN_DRINK, .tag = BAR_RISEN_DRINK,
        .name = "risen-drink", .retryMs = 1000 };
    DungeonKit::BarSpec constexpr kCleaveBar{ .spell = SPELL_ABOM_CLEAVE, .tag = BAR_ABOM_CLEAVE,
        .name = "abom-cleave", .retryMs = 1000 };
}

// ---------------------------------------------------------------------------------------------------------------------
// 301894 Risen Death's Head: a kill target that walks to a pool (H3) and drinks it. Never fights (no melee).
// ---------------------------------------------------------------------------------------------------------------------

struct npc_rfk_risen_deaths_head : public ScriptedAI
{
    explicit npc_rfk_risen_deaths_head(Creature* creature) : ScriptedAI(creature), _bars(kLogDungeon, "allies-risen")
    {
    }

    void InitializeAI() override
    {
        me->SetReactState(REACT_PASSIVE);
        ScriptedAI::InitializeAI();
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }   // the fight's cleanup despawns it (D8's SummonSet)

    void JustDied(Unit* /*killer*/) override
    {
        Abort("died");
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29: every boss add, every tick, before anything else
        if (!me->IsAlive() || _done)
            return;
        CharlgaFight* fight = RazorfenKraulCharlga::FindCharlgaFight(me->GetMap());
        if (!fight || !fight->HardMode())
        {
            Abort("no-fight");
            me->DespawnOrUnsummon();
            return;
        }
        if (!_started)
            Start(*fight);
        _ageMs += diff;
        if (_ageMs < Tune::kRisenRiseMs)
            return;
        _walker.Update(me, diff);
        if (auto r = _bars.Check(me))
            OnBarEnded(*r);
        if (_done || !me->IsAlive())
            return;
        if (_drinking)
        {
            if (!FindPool(*fight, _pool))
                StopDrink(*fight, "pool-gone");
            return;
        }
        if (_arrived)
        {
            StartDrink(*fight);
            return;
        }
        _repickMs += diff;
        if (_repickMs >= Tune::kRisenRepickMs || (!_pool && !_walker.Active()))
        {
            _repickMs = 0;
            Seek(*fight);
        }
    }

    // ---- read by the package (the kill order) ----
    uint32 Pool() const { return _done ? 0 : _pool; }
    bool PoolTainted() const { return _poolTainted; }
    Position const& PoolAt() const { return _poolAt; }

    // The package ends it (her fall, the encounter's end): the walk, the bar and the burst are dropped.
    void Abort(char const* why)
    {
        if (_done)
            return;
        _done = true;
        _walker.Stop(me);
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        CancelBurst();
        _drinking = false;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "risen-abort", Acore::StringFormat("why={} pool={} age={}", why,
            _pool, _ageMs));
    }

private:
    void Start(CharlgaFight& fight)
    {
        _started = true;
        if (Creature* boss = fight.Boss())
            _boss = boss->GetGUID();
        SetBodyHealth(me, Health::kRisenDeathsHead);
        me->CastSpell(me, SPELL_RISEN_RISE_LOOK, true);
    }

    static std::optional<Patch> FindPool(CharlgaFight& fight, uint32 id)
    {
        if (!id)
            return std::nullopt;
        for (Patch const& p : fight.Pools())
            if (p.id == id)
                return p;
        return std::nullopt;
    }

    // The pool to walk to (PickRisenPool: tainted first, one Risen a pool while there are enough).
    void Seek(CharlgaFight& fight)
    {
        std::list<Creature*> others;
        me->GetCreatureListWithEntryInGrid(others, NPC_RISEN, 150.f);
        std::vector<uint32> claimed;
        for (Creature* other : others)
            if (other != me && other->IsAlive() && other->IsAIEnabled)
                if (auto* ai = dynamic_cast<npc_rfk_risen_deaths_head*>(other->AI()))
                    if (ai->Pool())
                        claimed.push_back(ai->Pool());
        std::vector<Patch> const pools = fight.Pools();
        std::vector<PoolView> views;
        views.reserve(pools.size());
        for (Patch const& p : pools)
            views.push_back({ p.id, { p.at.GetPositionX(), p.at.GetPositionY() }, p.tainted,
                std::find(claimed.begin(), claimed.end(), p.id) != claimed.end() });
        uint32 const pick = PickRisenPool(views, { me->GetPositionX(), me->GetPositionY() });
        if (!pick)
        {
            if (_pool)
                DungeonKit::LogMechanic(kLogDungeon, kKey, "risen-wait", "no pool");
            _walker.Stop(me);
            _pool = 0;
            return;
        }
        if (pick == _pool && _walker.Active())
            return;
        std::optional<Patch> const pool = FindPool(fight, pick);
        Creature* stalker = pool ? ObjectAccessor::GetCreature(*me, pool->stalker) : nullptr;
        if (!stalker)
            return;
        RazorfenKraulKit::WalkSpec spec;
        spec.speed = Tune::kRisenSpeed;
        spec.honorSlows = true;                 // slows and roots work on them (the spec's reward)
        spec.reach = Tune::kRisenReachYd;
        spec.stuckMs = Tune::kRisenStuckMs;
        spec.onArrive = [](Creature* walker, WorldObject* /*target*/)
        {
            if (auto* ai = walker && walker->IsAIEnabled ? dynamic_cast<npc_rfk_risen_deaths_head*>(walker->AI())
                : nullptr)
                ai->_arrived = true;
        };
        spec.onTargetGone = [](Creature* walker)
        {
            if (auto* ai = walker && walker->IsAIEnabled ? dynamic_cast<npc_rfk_risen_deaths_head*>(walker->AI())
                : nullptr)
                ai->_pool = 0;
        };
        spec.onStuck = [](Creature* walker)
        {
            // A root or a stun held it: no progress is not a failure, aim again on the next repick.
            if (auto* ai = walker && walker->IsAIEnabled ? dynamic_cast<npc_rfk_risen_deaths_head*>(walker->AI())
                : nullptr)
                ai->_repickMs = Tune::kRisenRepickMs;
        };
        if (!_walker.Start(me, stalker, std::move(spec)))
            return;
        bool const changed = _pool != pick;
        _pool = pick;
        _poolTainted = pool->tainted;
        _poolAt = pool->at;
        _arrived = false;
        if (changed)
            DungeonKit::LogMechanic(kLogDungeon, kKey, "risen-seek",
                Acore::StringFormat("pool={} tainted={} dist={:.1f}", _pool, _poolTainted ? 1 : 0,
                    me->GetExactDist2d(_poolAt.GetPositionX(), _poolAt.GetPositionY())));
    }

    // At its pool: the 2 s drink (the kit's latch, must land); a pure pool's burst is drawn for its length.
    void StartDrink(CharlgaFight& fight)
    {
        _arrived = false;
        std::optional<Patch> const pool = FindPool(fight, _pool);
        if (!pool)
        {
            _pool = 0;
            return;
        }
        _walker.Stop(me);
        me->StopMoving();
        if (_bars.Start(me, me, kRisenDrinkBar) != DungeonKit::BarStart::Started)
        {
            _arrived = true;    // try again next tick (the latch's wait)
            return;
        }
        _drinking = true;
        _poolTainted = pool->tainted;
        Creature* boss = fight.Boss();
        if (!_poolTainted && boss)
        {
            MechanicRef ref = Mechanic::Circle(boss, BossMechanics::Anchor(me->GetPosition()), Tune::kRisenBurstYd,
                Ms(Tune::kRisenDrinkMs));
            ref.Damage(Tune::kRisenBurstPct).TankDamage(Tune::kRisenBurstPct).School(SPELL_SCHOOL_NATURE)
                .Spell(SPELL_RISEN_BURST).Weakened().Within(FloorBounds(BOSS_CHARLGA)).Tag(TAG_HM_WALKER);
            _burst = ref.Handle();
            fight.Track(_burst);
        }
        DungeonKit::LogMechanic(kLogDungeon, kKey, "risen-drink", Acore::StringFormat("pool={} tainted={} age={}",
            _pool, _poolTainted ? 1 : 0, _ageMs));
    }

    void StopDrink(CharlgaFight& /*fight*/, char const* why)
    {
        if (me->IsAlive())
            _bars.Cancel(me);
        CancelBurst();
        _drinking = false;
        _pool = 0;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "risen-drink-stop", why);
    }

    void CancelBurst()
    {
        if (!_burst)
            return;
        if (Creature* boss = ObjectAccessor::GetCreature(*me, _boss))
            Mechanic::Cancel(boss, _burst);
        _burst = {};
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag != BAR_RISEN_DRINK)
            return;
        _drinking = false;
        CharlgaFight* fight = RazorfenKraulCharlga::FindCharlgaFight(me->GetMap());
        if (!r.Landed() || !fight)
        {
            // Must land (rule 15): a stun or a lost bar drops the burst and drinks again from the start.
            CancelBurst();
            _arrived = r.end != DungeonKit::BarEnd::Died;
            return;
        }
        _burst = {};                            // the burst lands on its own (its owner is Charlga)
        uint32 const pool = _pool;
        bool const tainted = _poolTainted;
        if (!fight->Drink(pool, me))            // OnDrink(Add): her stack, or the Abomination
        {
            _pool = 0;
            return;
        }
        _done = true;
        _pool = 0;
        if (tainted)
        {
            Talk(TEXT_RISEN_SWELLS);
            me->DespawnOrUnsummon();
        }
        else
            me->KillSelf();                     // it bursts
    }

    DungeonKit::BarLatch _bars;
    RazorfenKraulKit::Walker _walker;
    MechanicHandle _burst;
    ObjectGuid _boss;
    Position _poolAt;
    uint32 _pool = 0;
    uint32 _ageMs = 0;
    uint32 _repickMs = 0;
    bool _poolTainted = false;
    bool _started = false;
    bool _arrived = false;
    bool _drinking = false;
    bool _done = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// 301895 Plagued Abomination: a Risen that drank tainted blood. The tank holds it beside her (s7 #30 A).
// ---------------------------------------------------------------------------------------------------------------------

struct npc_rfk_plagued_abomination : public ScriptedAI
{
    explicit npc_rfk_plagued_abomination(Creature* creature)
        : ScriptedAI(creature), _bars(kLogDungeon, "allies-abom")
    {
    }

    void JustDied(Unit* /*killer*/) override
    {
        _bars.Reset();
        DungeonKit::LogMechanic(kLogDungeon, kKey, "abom-died", Acore::StringFormat("cleaves={}", _cleaves));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        ScriptedAI::EnterEvadeMode(why);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29: every boss add, every tick, before UpdateVictim
        if (!_started)
            Start();
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (auto r = _bars.Check(me))
            OnBarEnded(*r);
        if (_bars.Busy(me))
            return;
        if (_clockMs >= _cleaveAt)
            StartCleave();
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

private:
    // Its body, the cloud's look and the cloud: a persistent 8 yd Zone on it, 5% a second (tag 851, no Weakened),
    // owned by itself (rule 31: its death ends it).
    void Start()
    {
        _started = true;
        SetBodyHealth(me, Health::kPlaguedAbomination);
        me->CastSpell(me, SPELL_RISEN_RISE_LOOK, true);
        me->CastSpell(me, SPELL_ABOM_CLOUD_LOOK, true);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kCloudYd, Ms(Tune::kCloudWarnMs));
        ref.Persistent(DungeonKit::PuddleField::kWholeFight, Ms(Tune::kCloudTickMs)).Damage(Tune::kCloudPct)
            .TankDamage(Tune::kCloudPct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_ABOM_CLOUD_HIT).NoFillTimer()
            .Tag(TAG_HM_CLOUD);
        _cleaveAt = Tune::kCleaveFirstMs;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "abom-up", Acore::StringFormat("health={}", me->GetMaxHealth()));
    }

    // The 2 s cleave bar at its victim: the 8 yd frontal (the tank exempt from the shape: its hit lands on the bar).
    void StartCleave()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
        {
            _cleaveAt = _clockMs + DungeonKit::BarLatch::RetryMs(kCleaveBar);
            return;
        }
        if (_bars.Start(me, victim, kCleaveBar) != DungeonKit::BarStart::Started)
        {
            _cleaveAt = _clockMs + DungeonKit::BarLatch::RetryMs(kCleaveBar);
            return;
        }
        _cleaveAt = _clockMs + Tune::kCleaveEveryMs;
        _target = victim->GetGUID();
        MechanicRef ref = Mechanic::Cone(me, me, Tune::kCleaveDeg, Tune::kCleaveYd, Ms(Tune::kCleaveCastMs),
            BossMechanics::TankExempt::Yes);
        ref.Damage(Tune::kCleavePct).TankDamage(Tune::kCleavePct).School(SPELL_SCHOOL_NORMAL)
            .Spell(SPELL_ABOM_CLEAVE_HIT).Weakened().Within(FloorBounds(BOSS_CHARLGA)).Tag(TAG_ABOM_CLEAVE);
        _cone = ref.Handle();
        ++_cleaves;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "abom-cleave", Acore::StringFormat("count={} target={}", _cleaves,
            victim->GetName()));
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag != BAR_ABOM_CLEAVE)
            return;
        if (!r.Landed())
        {
            if (_cone)
                Mechanic::Cancel(me, _cone);
            _cone = {};
            if (r.end != DungeonKit::BarEnd::Died)
                _cleaveAt = _clockMs + std::max<uint32>(r.retryMs, DungeonKit::BarLatch::RetryMs(kCleaveBar));
            return;
        }
        _cone = {};
        // The bar's target takes the tank's hit (s7 #33 A: "its target a tank hit"), no Weakened.
        Player* target = ObjectAccessor::GetPlayer(*me, _target);
        if (CountsAsPlayer(target) && me->IsWithinDist(target, Tune::kCleaveYd))
        {
            GuidSet hit;
            hit.insert(target->GetGUID());
            DungeonKit::RegistryHit(me, hit, HitSpec(Tune::kCleavePct, SPELL_ABOM_CLEAVE_HIT, TAG_ABOM_CLEAVE, false,
                SPELL_SCHOOL_NORMAL));
        }
    }

    DungeonKit::BarLatch _bars;
    MechanicHandle _cone;
    ObjectGuid _target;
    uint32 _clockMs = 0;
    uint32 _cleaveAt = 0;
    uint32 _cleaves = 0;
    bool _started = false;
};

// 301897 Plague patch stalker: an invisible prop that wears a Plague Bolt patch's goo (220796); the package's
// PuddleField draws the marker and deals the tick.
struct npc_rfk_plague_patch : public NullCreatureAI
{
    explicit npc_rfk_plague_patch(Creature* creature) : NullCreatureAI(creature) { }
};

// ---------------------------------------------------------------------------------------------------------------------
// The package
// ---------------------------------------------------------------------------------------------------------------------

class OurNewAllies;

namespace
{
    // The live packages by map, for `.dbtest kraul allies` (chat commands run in the world thread, the packages in
    // their maps' threads: a lock).
    std::mutex& PackagesLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::unordered_map<Map const*, OurNewAllies*>& Packages()
    {
        static std::unordered_map<Map const*, OurNewAllies*> packages;
        return packages;
    }
}

class OurNewAllies final : public RazorfenKraulCharlga::CharlgaHardMode
{
public:
    explicit OurNewAllies(CharlgaFight& fight)
        : _map(fight.Boss() ? fight.Boss()->GetMap() : nullptr),
          _field(Ms(Tune::kPatchTickMs), Tune::kFieldZBandYd)
    {
        if (Creature* boss = fight.Boss())
            _boss = boss->GetGUID();
        std::lock_guard<std::mutex> guard(PackagesLock());
        if (_map)
            Packages()[_map] = this;
    }

    ~OurNewAllies() override
    {
        std::lock_guard<std::mutex> guard(PackagesLock());
        auto it = Packages().find(_map);
        if (it != Packages().end() && it->second == this)
            Packages().erase(it);
    }

    // The package on `map` (nullptr between pulls). Only from a chat command (the world thread).
    static OurNewAllies* On(Map const* map)
    {
        std::lock_guard<std::mutex> guard(PackagesLock());
        auto it = Packages().find(map);
        return it == Packages().end() ? nullptr : it->second;
    }

    // ---- CharlgaHardMode -------------------------------------------------------------------------------------------

    void OnEngage(CharlgaFight& fight) override
    {
        Sync(fight);
        fight.Numbers() = AlliesNumbers(fight.Numbers());
        fight.SetStage(kStageFirst, "engage");
        auto const& n = fight.Numbers();
        Log(fight, "engage", Acore::StringFormat("burn={:.0f} bolt={:.0f} jump={:.0f} purity={:.0f} stir={:.0f} "
            "stain={:.0f} renew={:.0f}", n.burnPct, n.boltPct, n.jumpPct, n.purityPct, n.stirPct, n.stainPct,
            n.renewPct));
    }

    std::vector<float> HealthThresholds() const override
    {
        return { Tune::kStage2AtPct };
    }

    void OnHealthPct(CharlgaFight& fight, float pct) override
    {
        if (fight.Stage() == kStageFirst && StageFor(pct, false) == kStageAllies)
            fight.SetStage(kStageAllies, "half");
    }

    void OnStage(CharlgaFight& fight, uint32 from, uint32 to) override
    {
        Sync(fight);
        Log(fight, "stage", Acore::StringFormat("from={} to={}", from, to));
        if (to == kStageAllies)
        {
            _waveAt = _now + Tune::kRisenFirstMs;
            fight.Say(TEXT_ALLIES_COME);
        }
        else if (to == kStageCrone)
            BeginCrone(fight);
    }

    void OnUpdate(CharlgaFight& fight, uint32 diff) override
    {
        Sync(fight);
        if (fight.Fallen())
        {
            if (_fallen && _now >= _fallAt + Tune::kFallMs)
                Rise(fight);
            return;
        }
        UpdateDarken(fight);
        UpdateField(fight, diff);
        if (fight.Stage() == kStageAllies && _now >= _waveAt)
        {
            SpawnWave(fight, "timer");
            _waveAt = RazorfenKraulCharlga::NextDue(uint32(_waveAt), Tune::kRisenEveryMs, uint32(_now));
        }
        if (fight.Stage() == kStageCrone)
            UpdateCrone(fight);
        if (_now >= _rankAt)
        {
            _rankAt = _now + Tune::kRankEveryMs;
            UpdateRanks(fight);
        }
    }

    bool CastAllowed(CharlgaFight& fight, CharlgaCast cast) override
    {
        if (PoolsAt(fight.Stage()))
            return true;
        return cast != CharlgaCast::Pool && cast != CharlgaCast::Seek;
    }

    bool PoolTainted(CharlgaFight& fight, uint32 serial) override
    {
        return PoolTaintedAt(fight.Stage(), serial);
    }

    // D8's picker (rules 82, 88) with the package's own patches and grown stains in the same CleanSpot (rule 89).
    std::optional<Position> PoolSpot(CharlgaFight& fight, float radius) override
    {
        if (!_field.Count())
            return std::nullopt;                // nothing of the package's on the floor: D8's own picker
        Creature* boss = fight.Boss();
        if (!boss)
            return std::nullopt;
        RefreshClean(fight);
        Position center = boss->GetPosition();
        if (!CharlgaHallRegion().Contains(Vec2{ boss->GetPositionX(), boss->GetPositionY() }, boss->GetPositionZ()))
            center = Position(kCharlgaRampFoot.x, kCharlgaRampFoot.y, kCharlgaRampFoot.z);
        std::vector<Position> clean;
        for (Vec2 const c : RazorfenKraulCharlga::PoolRing({ center.GetPositionX(), center.GetPositionY() },
            frand(0.f, 6.2831853f)))
        {
            float const z = boss->GetMap()->GetHeight(boss->GetPhaseMask(), c.x, c.y,
                RazorfenKraulCharlga::kFloorProbeZ, true, RazorfenKraulCharlga::kFloorProbeDepth);
            if (!RazorfenKraulCharlga::PoolFloorOk(c.x, c.y, z))
                continue;
            Position const spot(c.x, c.y, z);
            if (fight.Clean().Clean(boss, spot, radius))
                clean.push_back(spot);
        }
        if (clean.empty())
        {
            Log(fight, "pool-spot-none", Acore::StringFormat("puddles={}", _field.Count()));
            return std::nullopt;
        }
        return clean[urand(0, uint32(clean.size() - 1))];
    }

    void OnPoolAdded(CharlgaFight& fight, Patch const& pool) override
    {
        if (!pool.tainted)
            return;
        Sync(fight);
        ++_taintedPools;
        _darken.push_back({ pool.id, _now + Tune::kTaintDarkenMs });
        Log(fight, "taint", Acore::StringFormat("pool={} count={}", pool.id, _taintedPools));
    }

    void OnPoolCleared(CharlgaFight& /*fight*/, uint32 poolId, char const* /*why*/) override
    {
        std::erase_if(_darken, [poolId](Darken const& d) { return d.pool == poolId; });
    }

    void OnStainAdded(CharlgaFight& fight, Patch const& stain) override
    {
        if (fight.Stage() == kStageCrone)
            AddFester(fight, stain);
    }

    bool OnDrink(CharlgaFight& fight, Patch const& pool, Drinker who, Unit* drinker) override
    {
        Sync(fight);
        Creature* boss = fight.Boss();
        switch (who)
        {
            case Drinker::Player:
            {
                if (!pool.tainted)
                    return false;               // D8's Boar God's Blood
                Player* player = drinker ? drinker->ToPlayer() : nullptr;
                uint32 const stacks = player ? DungeonKit::AddStacks(player, SPELL_PLAGUED_BLOOD, 1, boss) : 0;
                ++_playerTaints;
                Log(fight, "taint-player", Acore::StringFormat("pool={} who={} stacks={}", pool.id,
                    player ? player->GetName() : "-", stacks));
                return true;                    // no power: Plagued Blood instead
            }
            case Drinker::Boss:
            {
                if (!pool.tainted || !boss)
                    return false;               // D8's Swollen, Renew and yell
                uint32 const swollen = fight.AddSwollen(boss, -1);
                _plagueUntil = _now + Tune::kPlagueBoltsMs;
                boss->CastSpell(boss, SPELL_PLAGUE_BOLTS, true);
                fight.Say(TEXT_TAINT_DRINK);
                ++_bossTaints;
                Log(fight, "taint-boss", Acore::StringFormat("pool={} swollen={} plague-until={:.1f}", pool.id, swollen,
                    float(_plagueUntil) / 1000.f));
                return true;
            }
            case Drinker::Add:
            default:
            {
                if (!boss)
                    return true;
                if (pool.tainted)
                {
                    Position const at = drinker ? drinker->GetPosition() : pool.at;
                    if (Creature* abom = fight.Summon(NPC_ABOMINATION, at, 0, true))
                    {
                        _aboms.Add(abom);
                        ++_abomsMade;
                    }
                    Log(fight, "risen-tainted", Acore::StringFormat("pool={} aboms={}", pool.id, _abomsMade));
                }
                else
                {
                    uint32 const swollen = fight.AddSwollen(boss, 1);
                    ++_risenPure;
                    Log(fight, "risen-pure", Acore::StringFormat("pool={} swollen={}", pool.id, swollen));
                }
                return true;
            }
        }
    }

    bool OnChainBolt(CharlgaFight& fight, Unit* target, std::vector<Unit*> const& jumps) override
    {
        Sync(fight);
        Creature* boss = fight.Boss();
        if (!boss || !target)
            return false;
        std::vector<Unit*> hit{ target };
        hit.insert(hit.end(), jumps.begin(), jumps.end());
        if (fight.Stage() == kStageCrone)
        {
            // Plague Bolt (stage 3): a Disease on each, 5% a second for 10 s, in place of the bolt's damage.
            for (Unit* unit : hit)
            {
                if (!unit || !unit->IsAlive())
                    continue;
                int32 const amount = int32(fight.RefFlatOn(unit, Tune::kBoltDotPct));
                if (amount > 0)
                    boss->CastCustomSpell(unit, SPELL_PLAGUE_BOLT_DOT, &amount, nullptr, nullptr, true);
            }
            ++_dots;
            Log(fight, "plague-bolt-dot", Acore::StringFormat("target={} jumps={}", target->GetName(), jumps.size()));
            return true;
        }
        if (_now >= _plagueUntil)
            return false;
        // Plague Bolts (stages 1 and 2): D8 deals the bolt; each target leaves a 4 yd patch for 20 s.
        for (Unit* unit : hit)
            if (unit && unit->IsAlive())
                AddPatch(fight, unit->GetPosition());
        Log(fight, "plague-bolt", Acore::StringFormat("target={} patches={}", target->GetName(), hit.size()));
        return false;
    }

    void OnFall(CharlgaFight& fight) override
    {
        Sync(fight);
        Creature* boss = fight.Boss();
        _fallen = true;
        _fallAt = _now;
        _fallSwollen = boss ? fight.SwollenCount(boss) : 0;
        _plagueUntil = 0;
        AbortRisen(fight, "fall");
        if (boss)
        {
            boss->RemoveAurasDueToSpell(SPELL_PLAGUE_BOLTS);
            boss->CastSpell(boss, SPELL_CRONE_RISE_LOOK, true);
        }
        fight.Say(TEXT_FALL);
        Log(fight, "fall", Acore::StringFormat("swollen={} bloat={:.0f}", _fallSwollen, BloatPct(_fallSwollen)));
    }

    void OnEnd(CharlgaFight& fight, bool won) override
    {
        Creature* boss = fight.Boss();
        AbortRisen(fight, won ? "won" : "end");
        if (boss)
        {
            _field.Clear(boss);
            boss->RemoveAurasDueToSpell(SPELL_PLAGUE_BOLTS);
            for (auto const& ref : boss->GetMap()->GetPlayers())
                if (Player* player = ref.GetSource())
                {
                    player->RemoveAurasDueToSpell(SPELL_PLAGUED_BLOOD);
                    player->RemoveAurasDueToSpell(SPELL_ROT);
                    player->RemoveAurasDueToSpell(SPELL_PLAGUE_BOLT_DOT);
                }
        }
        // D8's cleanup despawns every unit Summon() made (its SummonSet); the package's sets only forget them.
        _risen.Clear();
        _aboms.Clear();
        _kinds.clear();
        _fester.clear();
        _darken.clear();
        _ranks.clear();
        Log(fight, "end", Acore::StringFormat("won={} {}", won ? 1 : 0, Describe()));
    }

    void DescribeExtra(CharlgaFight& /*fight*/, BossMechanics::Descriptor& d) override
    {
        using BossMechanics::TargetEntry;
        using BossMechanics::Who;
        // Kill order (S "Bots"): the Risen nearest a tainted pool, the rest bound for tainted pools, the others, then
        // the Abominations (the tank picks them up, s7 #30 A).
        for (auto const& [guid, rank] : _ranks)
            d.targets.push_back(TargetEntry::ForUnit(guid, rank, Who::Dps));
        d.targets.emplace_back(NPC_RISEN, kRankRisenPure, Who::Dps);
        d.targets.emplace_back(NPC_ABOMINATION, kRankAbomination, Who::Dps);
        d.targets.emplace_back(NPC_ABOMINATION, kRankAbominationTank, Who::Tank);
        // Slows and roots on the Risen (no immunity set: the spec's reward).
        d.controls.push_back(BossMechanics::ControlEntry::Kinds(NPC_RISEN,
            static_cast<uint8>(BossMechanics::ControlBit(BossMechanics::ControlKind::Slow)
            | BossMechanics::ControlBit(BossMechanics::ControlKind::Root))));
        // Plague Bolt's Disease (stage 3): the dispel reward.
        d.dispels.emplace_back(uint32(SPELL_PLAGUE_BOLT_DOT), uint8(2));
    }

    std::string Describe() const override
    {
        return Acore::StringFormat("allies: t={:.1f} fallen={} plague-left={:.1f} tainted={} player-taints={} "
            "boss-taints={} risen={} pure={} aboms={} patches={} fester={} steps={} fall-swollen={} dots={} "
            "bloats={} rots={}",
            float(_now) / 1000.f, _fallen ? 1 : 0, _plagueUntil > _now ? float(_plagueUntil - _now) / 1000.f : 0.f,
            _taintedPools, _playerTaints, _bossTaints, _risenMade, _risenPure, _abomsMade, _patchesMade,
            _fester.size(), _festerSteps, _fallSwollen, _dots, _bloats, _rots);
    }

    // ---- `.dbtest kraul allies` ----

    uint32 ForceWave(CharlgaFight& fight)
    {
        Sync(fight);
        return SpawnWave(fight, "gm");
    }

    bool ForceTaintedPool(CharlgaFight& fight)
    {
        Sync(fight);
        std::optional<Position> spot = PoolSpot(fight, RazorfenKraulCharlga::Tune::kPoolRadiusYd);
        if (!spot)
            spot = fight.PickPoolSpot(RazorfenKraulCharlga::Tune::kPoolRadiusYd);
        return spot && fight.AddPool(*spot, RazorfenKraulCharlga::Tune::kPoolRadiusYd, true) != 0;
    }

    void ForcePlague(CharlgaFight& fight)
    {
        Sync(fight);
        _plagueUntil = _now + Tune::kPlagueBoltsMs;
        if (Creature* boss = fight.Boss())
            boss->CastSpell(boss, SPELL_PLAGUE_BOLTS, true);
        Log(fight, "plague-gm", Acore::StringFormat("until={:.1f}", float(_plagueUntil) / 1000.f));
    }

private:
    enum class PuddleKind : uint8
    {
        Patch,      // a Plague Bolt patch (stages 1 and 2)
        Fester,     // a grown stain (stage 3)
    };

    struct Darken
    {
        uint32 pool = 0;
        uint64 at = 0;
    };

    struct FesterRec
    {
        uint32 puddle = 0;
        uint32 stain = 0;
        float radius = 0.f;
        ObjectGuid stalker;
    };

    void Sync(CharlgaFight& fight)
    {
        _now = fight.ClockMs();
    }

    void Log(CharlgaFight& fight, char const* mechanic, std::string const& detail = {}) const
    {
        Creature* boss = fight.Boss();
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("hp={:.0f} t={:.1f} {}",
            boss ? boss->GetHealthPct() : 0.f, float(fight.ClockMs()) / 1000.f, detail));
    }

    // ---- the tainted pools darken -----------------------------------------------------------------------------------

    void UpdateDarken(CharlgaFight& fight)
    {
        if (_darken.empty())
            return;
        Creature* boss = fight.Boss();
        std::vector<Patch> const pools = fight.Pools();
        std::erase_if(_darken, [&](Darken const& d)
        {
            if (_now < d.at)
                return false;
            for (Patch const& p : pools)
                if (p.id == d.pool && boss)
                    if (Creature* stalker = ObjectAccessor::GetCreature(*boss, p.stalker))
                        stalker->CastSpell(stalker, SPELL_TAINT_LOOK, true);
            return true;
        });
    }

    // ---- the package's PuddleField (rule 85): Plague Bolt patches, stage 3's grown stains ---------------------------

    void AddPatch(CharlgaFight& fight, Position const& under)
    {
        Creature* boss = fight.Boss();
        if (!boss)
            return;
        Position const at(under.GetPositionX(), under.GetPositionY(),
            FloorZ(boss, under.GetPositionX(), under.GetPositionY(), under.GetPositionZ()));
        DungeonKit::PuddleSpec spec;
        spec.radius = Tune::kPatchYd;
        spec.armAfter = Ms(Tune::kPatchArmMs);
        spec.life = Ms(Tune::kPatchMs);
        spec.color = BossMechanics::Color::Red;
        spec.tag = TAG_PLAGUE_PATCH;
        DungeonKit::PuddleSet::AddResult const added = _field.Add(boss, at, spec);
        if (!added.id)
            return;
        _kinds[added.id] = PuddleKind::Patch;
        ++_patchesMade;
        if (Creature* stalker = fight.Summon(NPC_PATCH, at, Tune::kPatchMs + 500, false))
            stalker->CastSpell(stalker, SPELL_PATCH_LOOK, true);
    }

    void AddFester(CharlgaFight& fight, Patch const& stain)
    {
        Creature* boss = fight.Boss();
        if (!boss)
            return;
        for (FesterRec const& f : _fester)
            if (f.stain == stain.id)
                return;
        DungeonKit::PuddleSpec spec;
        spec.radius = stain.radius;
        spec.armAfter = Ms(0);                  // the stain was already there
        spec.life = Ms(0);
        spec.color = BossMechanics::Color::Red;
        spec.tag = TAG_FESTER;
        DungeonKit::PuddleSet::AddResult const added = _field.Add(boss, stain.at, spec);
        if (!added.id)
            return;
        _kinds[added.id] = PuddleKind::Fester;
        _fester.push_back({ added.id, stain.id, stain.radius, stain.stalker });
    }

    // One hit a second for each player inside: a grown stain (20%) over a patch (10%); players only, no Weakened.
    void UpdateField(CharlgaFight& fight, uint32 diff)
    {
        if (!_field.Count())
            return;
        Creature* boss = fight.Boss();
        if (!boss)
            return;
        GuidSet fester;
        GuidSet patch;
        _field.Update(boss, diff, [&](Player* player, uint32 /*msInside*/)
        {
            bool inFester = false;
            uint64 const clock = _field.ClockMs();
            for (DungeonKit::Puddle const& p : _field.All())
            {
                if (!p.Armed(clock) || p.Expired(clock))
                    continue;
                if (std::fabs(player->GetPositionZ() - p.z) > Tune::kFieldZBandYd)
                    continue;
                if (player->GetExactDist2d(p.center.x, p.center.y) > p.radius)
                    continue;
                auto it = _kinds.find(p.id);
                if (it != _kinds.end() && it->second == PuddleKind::Fester)
                {
                    inFester = true;
                    break;
                }
            }
            (inFester ? fester : patch).insert(player->GetGUID());
        });
        if (!fester.empty())
            fight.Track(DungeonKit::RegistryHit(boss, fester, HitSpec(Tune::kFesterPct,
                RazorfenKraulCharlga::SPELL_STAIN_HIT, TAG_FESTER, false, SPELL_SCHOOL_NATURE)));
        if (!patch.empty())
            fight.Track(DungeonKit::RegistryHit(boss, patch, HitSpec(Tune::kPatchPct, SPELL_PATCH_HIT,
                TAG_PLAGUE_PATCH, false, SPELL_SCHOOL_NATURE)));
        if (_kinds.size() > _field.Count() + 16)
            std::erase_if(_kinds, [this](auto const& kv) { return !_field.Find(kv.first); });
    }

    // Every hazard of the floor in the fight's one CleanSpot (rule 89): the pools, the stains (grown ones at their
    // size) and the package's patches.
    void RefreshClean(CharlgaFight& fight)
    {
        RazorfenKraulKit::CleanSpot& clean = fight.Clean();
        clean.Clear();
        for (Patch const& p : fight.Pools())
            clean.AddCircle(p.at, p.radius);
        for (Patch const& s : fight.Stains())
        {
            float r = s.radius;
            for (FesterRec const& f : _fester)
                if (f.stain == s.id)
                    r = std::max(r, f.radius);
            clean.AddCircle(s.at, r);
        }
        uint64 const clock = _field.ClockMs();
        for (DungeonKit::Puddle const& p : _field.All())
            if (!p.Expired(clock))
                clean.AddCircle(Position(p.center.x, p.center.y, p.z), p.radius);
    }

    // ---- stage 2: the Risen -----------------------------------------------------------------------------------------

    // Two Risen, each on the floor 14 to 20 yd from the pool it will take (tainted first, one each while there are
    // enough), else on D8's pool ring round her; they rise for 2 s and walk.
    uint32 SpawnWave(CharlgaFight& fight, char const* why)
    {
        Creature* boss = fight.Boss();
        if (!boss)
            return 0;
        RefreshClean(fight);
        std::vector<Patch> const pools = fight.Pools();
        std::vector<PoolView> views;
        for (Patch const& p : pools)
            views.push_back({ p.id, { p.at.GetPositionX(), p.at.GetPositionY() }, p.tainted, false });
        for (Creature* risen : _risen.Alive(boss))
            if (auto* ai = risen->IsAIEnabled ? dynamic_cast<npc_rfk_risen_deaths_head*>(risen->AI()) : nullptr)
                for (PoolView& v : views)
                    if (v.id == ai->Pool())
                        v.claimed = true;
        uint32 made = 0;
        for (uint32 i = 0; i < Tune::kRisenPerWave; ++i)
        {
            uint32 const pick = PickRisenPool(views, { boss->GetPositionX(), boss->GetPositionY() });
            Position target = boss->GetPosition();
            for (PoolView& v : views)
                if (v.id == pick)
                {
                    v.claimed = true;
                    target = Position(v.at.x, v.at.y, boss->GetPositionZ());
                }
            std::optional<Position> const spot = RisenSpot(fight, target, pick != 0);
            if (!spot)
            {
                Log(fight, "risen-spot-none", Acore::StringFormat("pool={}", pick));
                continue;
            }
            Position at = *spot;
            at.SetOrientation(at.GetAbsoluteAngle(target.GetPositionX(), target.GetPositionY()));
            if (Creature* risen = fight.Summon(NPC_RISEN, at, 0, true))
            {
                _risen.Add(risen);
                ++_risenMade;
                ++made;
                Log(fight, "risen", Acore::StringFormat("why={} at=({:.1f}, {:.1f}) pool={} count={}", why,
                    at.GetPositionX(), at.GetPositionY(), pick, _risenMade));
            }
        }
        return made;
    }

    std::optional<Position> RisenSpot(CharlgaFight& fight, Position const& near, bool aroundPool)
    {
        Creature* boss = fight.Boss();
        std::vector<Vec2> const ring = aroundPool
            ? RisenRing({ near.GetPositionX(), near.GetPositionY() }, frand(0.f, 6.2831853f))
            : RazorfenKraulCharlga::PoolRing({ near.GetPositionX(), near.GetPositionY() }, frand(0.f, 6.2831853f));
        std::vector<Position> clean;
        for (Vec2 const c : ring)
        {
            float const z = boss->GetMap()->GetHeight(boss->GetPhaseMask(), c.x, c.y,
                RazorfenKraulCharlga::kFloorProbeZ, true, RazorfenKraulCharlga::kFloorProbeDepth);
            if (!RazorfenKraulCharlga::PoolFloorOk(c.x, c.y, z))
                continue;
            Position const spot(c.x, c.y, z);
            if (fight.Clean().Clean(boss, spot, Tune::kRisenBodyYd))
                clean.push_back(spot);
        }
        if (clean.empty())
            return aroundPool ? RisenSpot(fight, boss->GetPosition(), false) : std::nullopt;
        return clean[urand(0, uint32(clean.size() - 1))];
    }

    void AbortRisen(CharlgaFight& fight, char const* why)
    {
        Creature* boss = fight.Boss();
        if (!boss)
            return;
        for (Creature* risen : _risen.Alive(boss))
            if (auto* ai = risen->IsAIEnabled ? dynamic_cast<npc_rfk_risen_deaths_head*>(risen->AI()) : nullptr)
                ai->Abort(why);
        _risen.DespawnAll(boss);    // W15: from a local copy
    }

    // The kill order, re-read every second; the descriptor is rebuilt only when it changes.
    void UpdateRanks(CharlgaFight& fight)
    {
        Creature* boss = fight.Boss();
        if (!boss)
            return;
        std::vector<Creature*> const alive = _risen.Alive(boss);
        std::vector<RisenView> views;
        std::vector<uint64> guids;
        for (Creature* risen : alive)
        {
            auto* ai = risen->IsAIEnabled ? dynamic_cast<npc_rfk_risen_deaths_head*>(risen->AI()) : nullptr;
            RisenView v;
            v.guid = risen->GetGUID().GetRawValue();
            if (ai && ai->Pool())
            {
                v.bound = true;
                v.tainted = ai->PoolTainted();
                v.distToPool = risen->GetExactDist2d(ai->PoolAt().GetPositionX(), ai->PoolAt().GetPositionY());
            }
            views.push_back(v);
            guids.push_back(v.guid);
        }
        std::vector<int8> const ranks = RisenRanks(views);
        std::vector<std::pair<uint64, int8>> next;
        for (std::size_t i = 0; i < views.size(); ++i)
            next.emplace_back(guids[i], ranks[i]);
        if (next == _ranks)
            return;
        _ranks = std::move(next);
        fight.RefreshDescriptors();
    }

    // ---- her fall, the rise and stage 3 -----------------------------------------------------------------------------

    void Rise(CharlgaFight& fight)
    {
        _fallen = false;
        fight.Rise(Health::kRisenCrone, DISPLAY_CRONE);
        fight.SetStage(kStageCrone, "rise");
    }

    // The crone stands: no more pools, the stains take the package's field (they grow), Bloat and Rot start.
    void BeginCrone(CharlgaFight& fight)
    {
        for (Patch const& p : fight.Pools())
            fight.ClearPool(p.id, "crone");
        fight.Numbers().stainPct = 0.f;         // the package's field deals the stains' 20% from here
        for (Patch const& s : fight.Stains())
            AddFester(fight, s);
        _festerAt = _now + Tune::kFesterEveryMs;
        _bloatAt = _now + Tune::kBloatEveryMs;
        _rotAt = _now + Tune::kRotEveryMs;
        if (Creature* boss = fight.Boss())
            boss->CastSpell(boss, SPELL_CRONE_RISE_LOOK, true);
        fight.Say(TEXT_RISE);
        Log(fight, "crone", Acore::StringFormat("health={} stains={} bloat={:.0f}", Health::kRisenCrone,
            _fester.size(), BloatPct(_fallSwollen)));
    }

    void UpdateCrone(CharlgaFight& fight)
    {
        Creature* boss = fight.Boss();
        if (!boss)
            return;
        if (_now >= _festerAt)
        {
            _festerAt += Tune::kFesterEveryMs;
            ++_festerSteps;
            uint32 grown = 0;
            for (FesterRec& f : _fester)
            {
                std::optional<float> const r = _field.Grow(boss, f.puddle, Tune::kFesterGrowYd, Tune::kFesterCapYd);
                if (!r || *r <= f.radius + 1e-3f)
                    continue;
                if (Creature* stalker = ObjectAccessor::GetCreature(*boss, f.stalker))
                    stalker->SetObjectScale(stalker->GetObjectScale() * *r / std::max(f.radius, 0.1f));
                f.radius = *r;
                ++grown;
            }
            Log(fight, "fester", Acore::StringFormat("step={} grown={} stains={} radius={:.1f} cap={:.0f}",
                _festerSteps, grown, _fester.size(), _fester.empty() ? 0.f : _fester.front().radius,
                Tune::kFesterCapYd));
        }
        if (_now >= _bloatAt)
        {
            _bloatAt += Tune::kBloatEveryMs;
            float const pct = BloatPct(_fallSwollen);
            GuidSet everyone;
            for (Player* player : fight.FightPlayers())
                everyone.insert(player->GetGUID());
            if (pct > 0.f && !everyone.empty())
            {
                fight.Track(DungeonKit::RegistryHit(boss, everyone, HitSpec(pct, SPELL_BLOAT_HIT, TAG_BLOAT, false,
                    SPELL_SCHOOL_NATURE)));
                ++_bloats;
            }
        }
        if (_now >= _rotAt)
        {
            _rotAt += Tune::kRotEveryMs;
            uint32 stacks = 0;
            for (Player* player : fight.FightPlayers())
                stacks = std::max(stacks, DungeonKit::AddStacks(player, SPELL_ROT, 1, boss));
            ++_rots;
            Log(fight, "rot", Acore::StringFormat("count={} stacks={} taken=x{:.1f}", _rots, stacks,
                RotTakenMult(stacks)));
        }
    }

    Map const* _map = nullptr;
    ObjectGuid _boss;
    DungeonKit::PuddleField _field;
    std::unordered_map<uint32, PuddleKind> _kinds;
    std::vector<FesterRec> _fester;
    std::vector<Darken> _darken;
    RazorfenKraulKit::SummonSet _risen;
    RazorfenKraulKit::SummonSet _aboms;
    std::vector<std::pair<uint64, int8>> _ranks;
    uint64 _now = 0;
    uint64 _plagueUntil = 0;
    uint64 _waveAt = 0;
    uint64 _fallAt = 0;
    uint64 _festerAt = 0;
    uint64 _bloatAt = 0;
    uint64 _rotAt = 0;
    uint64 _rankAt = 0;
    uint32 _fallSwollen = 0;
    uint32 _festerSteps = 0;
    uint32 _taintedPools = 0;
    uint32 _playerTaints = 0;
    uint32 _bossTaints = 0;
    uint32 _risenMade = 0;
    uint32 _risenPure = 0;
    uint32 _abomsMade = 0;
    uint32 _patchesMade = 0;
    uint32 _dots = 0;
    uint32 _bloats = 0;
    uint32 _rots = 0;
    bool _fallen = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// The trigger vial (220790; s7 #13 A, rule 98): heroic, out of combat, Charlga alive, slot 9 not DONE, a human user.
// ---------------------------------------------------------------------------------------------------------------------

class spell_rfk_vial_of_tainted_blood : public SpellScript
{
    PrepareSpellScript(spell_rfk_vial_of_tainted_blood);

    static VialRefusal RefusalFor(Player* user, Unit* target)
    {
        InstanceScript* instance = KraulInstance(user);
        Creature* charlga = target ? target->ToCreature() : nullptr;
        if (!instance || !charlga || charlga->GetEntry() != NPC_CHARLGA)
            return VialRefusal::NotCharlga;
        return VialRefusalFor(true, DungeonKit::IsHeroicMap(user), instance->GetData(DATA_HARD_MODE),
            SlotState(instance, BOSS_CHARLGA), SlotState(instance, BOSS_OUR_NEW_ALLIES), charlga->IsAlive(),
            charlga->IsInCombat(), IsBotPlayer(user), user->IsInCombat());
    }

    SpellCastResult CheckCast()
    {
        Player* user = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!user)
            return SPELL_FAILED_BAD_TARGETS;
        VialRefusal const why = RefusalFor(user, GetExplTargetUnit());
        if (why == VialRefusal::None)
            return SPELL_CAST_OK;
        ChatHandler(user->GetSession()).SendNotification(std::string_view(VialRefusalText(why)));
        return SPELL_FAILED_DONT_REPORT;
    }

    // The flag first (rule 98, the Van Cleef order), then her drink and the line.
    void Arm(SpellEffIndex /*effIndex*/)
    {
        Player* user = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        Creature* charlga = GetHitCreature();
        VialRefusal const why = user ? RefusalFor(user, charlga) : VialRefusal::NotCharlga;
        if (why != VialRefusal::None)
        {
            DungeonKit::LogMechanic(kLogDungeon, kKey, "vial-refused", Acore::StringFormat("why={}", uint32(why)));
            return;
        }
        InstanceScript* instance = KraulInstance(user);
        instance->SetData(DATA_HARD_MODE_ARM, 1);
        if (!instance->GetData(DATA_HARD_MODE))
        {
            DungeonKit::LogMechanic(kLogDungeon, kKey, "vial-refused", "the instance kept the flag off");
            return;
        }
        charlga->CastSpell(charlga, SPELL_VIAL_DRINK_LOOK, true);
        if (charlga->IsAIEnabled)
            charlga->AI()->Talk(RazorfenKraulCharlga::TEXT_ALLIES);
        DungeonKit::LogMechanic(kLogDungeon, kKey, "vial-armed", Acore::StringFormat("user={}", user->GetName()));
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_rfk_vial_of_tainted_blood::CheckCast);
        OnEffectHitTarget += SpellEffectFn(spell_rfk_vial_of_tainted_blood::Arm, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul allies <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        InstanceScript* instance = RazorfenKraulTest::GmInstance(handler);
        if (!instance)
            return false;
        handler->PSendSysMessage("Our New Allies: package registered {}; flag {} (arm allowed {}), this pull {}, "
            "slot 9 {}", RazorfenKraulCharlga::CharlgaHardModeRegistered() ? 1 : 0, instance->GetData(DATA_HARD_MODE),
            instance->GetData(DATA_HARD_MODE_ARM), instance->GetData(DATA_HARD_MODE_PULL),
            DungeonTest::StateName(instance->GetBossState(BOSS_OUR_NEW_ALLIES)));
        return true;
    }

    // The running hard mode on the GM's map (the fight and the package), or an error.
    OurNewAllies* Running(ChatHandler* handler, CharlgaFight** fightOut)
    {
        if (!RazorfenKraulTest::RequireKraul(handler))
            return nullptr;
        Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        CharlgaFight* fight = gm ? RazorfenKraulCharlga::FindCharlgaFight(gm->GetMap()) : nullptr;
        OurNewAllies* package = fight && fight->HardMode() ? OurNewAllies::On(gm->GetMap()) : nullptr;
        if (!package)
        {
            handler->SendErrorMessage("{}", "No hard mode pull is running (arm with `.dbtest kraul hardmode arm` or "
                "the vial, then pull Charlga on heroic).");
            return nullptr;
        }
        *fightOut = fight;
        return package;
    }

    bool HandleState(ChatHandler* handler)
    {
        CharlgaFight* fight = nullptr;
        OurNewAllies* package = Running(handler, &fight);
        if (!package)
            return false;
        Creature* boss = fight->Boss();
        handler->PSendSysMessage("Our New Allies: stage {} fallen {} swollen {} hp {:.0f}% | {}", fight->Stage(),
            fight->Fallen() ? 1 : 0, boss ? fight->SwollenCount(boss) : 0, boss ? boss->GetHealthPct() : 0.f,
            package->Describe());
        return true;
    }

    bool HandleVial(ChatHandler* handler)
    {
        Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!gm)
            return false;
        if (!gm->AddItem(ITEM_TRIGGER_VIAL, 1))
        {
            handler->SendErrorMessage("{}", "Could not add the trigger vial (bags full, or the item row is missing).");
            return false;
        }
        handler->PSendSysMessage("Added the trigger Vial of Tainted Blood ({}); use it on Charlga on heroic.",
            ITEM_TRIGGER_VIAL);
        return true;
    }

    bool HandleRisen(ChatHandler* handler)
    {
        CharlgaFight* fight = nullptr;
        OurNewAllies* package = Running(handler, &fight);
        if (!package)
            return false;
        handler->PSendSysMessage("Our New Allies: {} Risen Death's Head raised.", package->ForceWave(*fight));
        return true;
    }

    bool HandleTaint(ChatHandler* handler)
    {
        CharlgaFight* fight = nullptr;
        OurNewAllies* package = Running(handler, &fight);
        if (!package)
            return false;
        bool const ok = package->ForceTaintedPool(*fight);
        handler->PSendSysMessage("Our New Allies: a tainted pool {}.", ok ? "rises" : "found no clean spot");
        return ok;
    }

    bool HandlePlague(ChatHandler* handler)
    {
        CharlgaFight* fight = nullptr;
        OurNewAllies* package = Running(handler, &fight);
        if (!package)
            return false;
        package->ForcePlague(*fight);
        handler->PSendSysMessage("{}", "Our New Allies: Plague Bolts for 20 s (as if she drank a tainted pool).");
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "vial", HandleVial, SEC_GAMEMASTER, Console::No },
            { "risen", HandleRisen, SEC_GAMEMASTER, Console::No },
            { "taint", HandleTaint, SEC_GAMEMASTER, Console::No },
            { "plague", HandlePlague, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_charlga_hard_mode()
{
    RazorfenKraulCharlga::RegisterCharlgaHardMode([](CharlgaFight& fight)
    {
        return std::make_unique<OurNewAllies>(fight);
    });
    RegisterDungeonReworkCreatureAI(npc_rfk_risen_deaths_head, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_plagued_abomination, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_plague_patch, RazorfenKraulRework::kInstanceScriptName);
    RegisterSpellScript(spell_rfk_vial_of_tainted_blood);
    RazorfenKraulTest::RegisterBoss("allies", TestCommands());
}
