/*
 * mod-dungeon-bosses, Wailing Caverns D3: Lord Cobrahn (3669), the shapeshifter, section 1's end boss (encounter 586),
 * normal (level 20) and heroic (60): one druid in two bodies, a man awake and the Dream Serpent in the dream. Build
 * spec: docs/dungeons/wailing-caverns-rework.md "## Lord Cobrahn" (Build spec) and "## The Shared Dream"; handoff
 * section 3.5 D3 digest, rules 76-84, the kick table, 3.6, 3.8, 3.9 rows 1 and 4, s10 / s7 #12 A, #20 A, #28 A, #29 A,
 * #30 (d). Replaces SmartAI 3669 rows 0-7 (the S0 rev drops them: the aggro line is said here; Lightning Bolt 9532,
 * Druid's Slumber 8040 and Healing Touch 5187 became this slice's copies; Cobrahn Serpent Form 7965 and Poison Proc
 * 3616 became the merge and its Venom; the death's instance data 0 = 3 is the rework instance's slot 1 DONE, whose
 * DONE also has Lord Serpentis yell). Bound by S0's apps/dbc-tools source/npcs/wailing_caverns/lord_cobrahn.py; the
 * numbers in CobrahnLogic.h; the texts and the Waking Light's GO in rev_lord_cobrahn_wailing_caverns.sql.
 *
 * The Shared Dream is KT-WC's kit through FangLordDream.h: one DungeonKit::DreamFight armed at the pull from
 * LordDreamFight(me, LORD_COBRAHN), this fight's callbacks added before Arm, every end path through the bundle and
 * guarded by Armed (D1's wiring notes), the bots' Fragment rule through Describe. Normal: Druid's Slumber opens the
 * bundle's portal. Heroic: the portal and the Waking Light are a DungeonKit::DreamCrossing (CobrahnCrossing) open the
 * whole fight, and the Fragment stands the whole fight (SpawnCarried).
 *
 * The two bodies: the Dream Serpent (301770, npc_wc_dream_serpent below) is summoned at the pull on his spawn in phase
 * 2, rooted, passive, no melee; its damage and heals come back here (CobrahnHost). Normal: one pool (the kit's
 * SharedHealthPool), the merge at 30%. Heroic: 200,000 each, Twin Death through two DungeonKit::HeldBody (a body that
 * dies lies held at 1 health; the other dying inside 10 s kills both, else the first rises at 30%), One Soul, the
 * terrors, the crossing's Shudder.
 *
 * Every firing logs one INFO line "wailing-caverns-build cobrahn <mechanic> hp=<pct> t=<s> ..."; `.dbtest wailing
 * cobrahn <mechanic>` fires one (strike, stagger, slumber, heal, bolt, merge, twin, shudder) and `state` prints the
 * clocks, the bodies and the dream.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "CobrahnLogic.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBodies.h"
#include "DungeonKitFields.h"
#include "DungeonKitLedger.h"
#include "DungeonKitPool.h"
#include "FangLordDream.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WailingCavernsKit.h"
#include "WailingCavernsRework.h"
#include "WailingCavernsTestCommand.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace WailingCavernsRework;
using namespace WailingCavernsCobrahn;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "cobrahn";

    // Registered once bound: S0's lord_cobrahn.py binds 3669 to boss_lord_cobrahn_rework; this WP's DT rows declare
    // the slice, the Dream Serpent (npc_wc_dream_serpent) and the Waking Light in the same change.
    bool constexpr kBound = true;

    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    float constexpr kFightRangeYd = 80.f;           // a fight player stands within this of the serpent's spot

    enum CobrahnActions : int32
    {
        ACTION_TEST_STRIKE = 1,
        ACTION_TEST_STAGGER,
        ACTION_TEST_SLUMBER,
        ACTION_TEST_HEAL,
        ACTION_TEST_BOLT,
        ACTION_TEST_MERGE,
        ACTION_TEST_TWIN,
        ACTION_TEST_SHUDDER,
    };

    enum CobrahnData : uint32
    {
        DATA_TEST_ENGAGED = 1,
        DATA_TEST_HEROIC,
    };

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool Counts(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    std::string Until(uint32 at, uint32 now)
    {
        if (at == kNever)
            return "never";
        return at > now ? std::to_string(at - now) : std::string("0");
    }

    Vec2 V(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    Position SpawnSpot()
    {
        return Position(kCobrahnSpawn.x, kCobrahnSpawn.y, kCobrahnSpawn.z, 0.f);    // facing north, into the cavern
    }
}

// The Dream Serpent's host: Lord Cobrahn's AI owns the pool, the held bodies, the stagger and the strike clock.
struct CobrahnHost
{
    virtual ~CobrahnHost() = default;
    virtual void SerpentDamageTaken(Creature* serpent, Unit* attacker, uint32& damage, DamageEffectType type) = 0;
    virtual void SerpentHealReceived(Creature* serpent, Unit* healer, uint32& heal) = 0;
};

// CB1: the second body. Rooted on his spawn in the dream (phase 2, set by the summon), passive, no melee, never
// evading (an evade would refill it); everything that happens to it is Lord Cobrahn's to judge.
struct npc_wc_dream_serpent : public ScriptedAI
{
    explicit npc_wc_dream_serpent(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        if (CobrahnHost* host = Host())
            host->SerpentDamageTaken(me, attacker, damage, type);
    }

    void HealReceived(Unit* healer, uint32& heal) override
    {
        if (CobrahnHost* host = Host())
            host->SerpentHealReceived(me, healer, heal);
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        WailingCavernsRework::NoAssist(me);     // rule 29: every boss add, every tick
    }

private:
    CobrahnHost* Host() const
    {
        TempSummon const* summon = me->ToTempSummon();
        Unit* summoner = summon ? summon->GetSummonerUnit() : nullptr;
        Creature* cobrahn = summoner ? summoner->ToCreature() : nullptr;
        if (!cobrahn || !cobrahn->IsAIEnabled || !cobrahn->AI())
            return nullptr;
        return dynamic_cast<CobrahnHost*>(cobrahn->AI());
    }
};

struct boss_lord_cobrahn_rework : public BossAI, public CobrahnHost
{
    explicit boss_lord_cobrahn_rework(Creature* creature)
        : BossAI(creature, BOSS_COBRAHN), _arena(CobrahnArena(), LeashOptions(kKey)), _room(CobrahnArena()),
        _bounds(FloorBounds(BOSS_COBRAHN)), _pool(PoolSpec()), _myBody(BodySpec(true)),
        _serpentBody(BodySpec(false)), _rear(Ms(Tune::kRearMs))
    {
    }

    void Reset() override
    {
        // Before _Reset: the Fragment reports, every dreamer wakes (rule 77). Only once armed: the bundle's release
        // sweeps every dream aura on the map, and a spawn's Reset must never wake another fight's dreamers.
        _ending = true;         // the release's wakes are no stake, a dying serpent no twin death
        if (_dream.Armed())
            _dream.Reset(me);
        Cleanup("reset", true);
        _Reset();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull", true);  // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _now = 0;

        Talk(SAY_AGGRO);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_COBRAHN;
        Mechanic::BeginEncounter(me, options);

        // The dream (rule 77): KT-WC's bundle from FangLordDream.h, with this fight's callbacks wired in before Arm.
        DreamPlanNow const plan = DreamPlanFor(me, LORD_COBRAHN);
        _portalSpot = plan.portal;
        _slumberEveryMs = plan.everyMs;
        DungeonKit::DreamFightSpec spec = LordDreamFight(me, LORD_COBRAHN);
        spec.portal.tag = TAG_PORTAL;
        spec.portal.onClosed = [this](uint32 taken) { OnPortalClosed(taken); };
        spec.dream.onEnter = [this](Player* dreamer) { OnDreamerEntered(dreamer); };
        spec.dream.onWake = [this](Player* player, ObjectGuid guid, DungeonKit::DreamWake why)
        {
            OnDreamerWoke(player, guid, why);
        };
        _dream.Arm(me, std::move(spec));

        Creature* serpent = SummonSerpent(Tune::kTwinRisePct, false);
        if (!_heroic)
        {
            // CB1 normal: one pool. The serpent first, so the pool's death tick kills it before him (his JustDied
            // despawns the summons).
            _pool.ClearMembers();
            if (serpent)
                _pool.Add(serpent);
            _pool.Add(me);
            _pool.Engage(me);
            _slumberAt = plan.firstMs > Tune::kSlumberCastMs ? plan.firstMs - Tune::kSlumberCastMs : 0;
        }
        else
            OpenDoors();        // CB4 heroic: the open door at the pull, the Fragment the whole fight

        _strikeAt = FirstRearMs();
        _healAt = Tune::kHealFirstMs;
        _boltAt = Tune::kBoltFirstMs;
        UpdatePark(true);
        Describe();
        _arena.Engage(me);
        LogCb("engage", Acore::StringFormat("heroic={} who={} places={} first-portal={}ms dream={}ms fragment={} "
            "serpent={}", _heroic ? 1 : 0, who ? who->GetName() : "-", plan.places, plan.firstMs, plan.dreamLimitMs,
            plan.fragment ? 1 : 0, serpent ? 1 : 0));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_dream.HoldsEvade(me, why))
            return;     // s10 #9 A, rule 77: a living group member dreams; he holds
        LogCb("evade", Acore::StringFormat("reason={} strikes={} staggers={} kicks={} rises={}", uint32(why),
            _strikes, _staggers, _kicks, _rises));
        _ending = true;
        if (_dream.Armed())
            _dream.Evaded(me);  // portal shut, Fragment stood down, every dreamer woken
        Cleanup("evade", true);
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        Talk(SAY_DEATH);
        LogCb("death", Acore::StringFormat("killer={} strikes={} staggers={} heals={} kicks={} portals={} "
            "dreamers={} crossings={} rises={} merged={}", killer ? killer->GetName() : "-", _strikes, _staggers,
            _healsLanded, _kicks, _portals, _dreamersTotal, _crossings, _rises, _merged ? 1 : 0));
        _ending = true;
        if (_dream.Armed())
            _dream.OwnerDied(me);   // the Fragment is lost with its lord (rule 79); the instance marks it at DONE
        // CB8: the twin dies with him (a held serpent is finished, a standing one too: the fight is over).
        if (Creature* serpent = Serpent(); serpent && serpent->IsAlive())
            _serpentBody.Finish(serpent, killer && killer->IsInMap(serpent) ? killer : nullptr);
        Cleanup("death", false);
        BossAI::JustDied(killer);
    }

    // His kit units (the serpent, the light's look, the Fragment) are tracked and kept passive: no zone in combat
    // (BossAI's default would pull them in before the dream's phase change; KT-WC's note).
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
        summon->SetReactState(REACT_PASSIVE);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        _dream.OnSummonDied(me, summon);    // the Fragment killed: reported (rule 79)
        if (summon && summon->GetEntry() == NPC_DREAM_SERPENT && summon->GetGUID() == _serpent)
            OnSerpentDied(killer);
        BossAI::SummonedCreatureDies(summon, killer);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Damage and heals: the pool (normal), the held bodies (heroic), the stagger
    // ----------------------------------------------------------------------------------------------------------------
    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        if (!_engaged || !me->IsAlive())
            return;
        if (!_heroic)
        {
            _pool.DamageTaken(me, attacker, damage, type);
            return;
        }
        // CB8: the second body down inside the window dies (and the first with it, in JustDied); the first is held.
        if (damage >= me->GetHealth() && !_myBody.Fallen()
            && OnLethal(_twin.Fallen() == Body::Serpent) == LethalCall::BothDie)
        {
            LogCb("twin-death", Acore::StringFormat("second=cobrahn left={}ms", _twin.LeftMs()));
            _twin.Close();
            return;
        }
        bool const was = _myBody.Fallen();
        _myBody.Intercept(me, damage);
        if (!was && _myBody.Fallen())
            OnFell(Body::Cobrahn);
    }

    void HealReceived(Unit* healer, uint32& heal) override
    {
        if (_engaged && !_heroic)
            _pool.HealReceived(me, healer, heal);
    }

    void SerpentDamageTaken(Creature* serpent, Unit* attacker, uint32& damage, DamageEffectType type) override
    {
        if (!_engaged || !serpent || !serpent->IsAlive() || serpent->GetGUID() != _serpent)
            return;
        // CB3: the dreamers' damage inside the rear (credited to a player: a pet's counts for its owner).
        if (damage && _strike.live && !_strike.merged && _now < _strike.startAt + Tune::kRearMs)
        {
            _rear.Record(attacker, damage);
            if (Staggered(RearTotal(), _heroic))
                Stagger("damage");
        }
        if (!_heroic)
        {
            _pool.DamageTaken(serpent, attacker, damage, type);
            return;
        }
        if (damage >= serpent->GetHealth() && !_serpentBody.Fallen()
            && OnLethal(_myBody.Fallen()) == LethalCall::BothDie)
        {
            LogCb("twin-death", Acore::StringFormat("second=serpent left={}ms", _twin.LeftMs()));
            return;     // it dies; SummonedCreatureDies queues his finish
        }
        bool const was = _serpentBody.Fallen();
        _serpentBody.Intercept(serpent, damage);
        if (!was && _serpentBody.Fallen())
            OnFell(Body::Serpent);
    }

    void SerpentHealReceived(Creature* serpent, Unit* healer, uint32& heal) override
    {
        if (_engaged && !_heroic && serpent)
            _pool.HealReceived(serpent, healer, heal);
    }

    // CB5: after the merge his bites stack Venom on the tank (every landed melee hit on his victim).
    void DamageDealt(Unit* victim, uint32& damage, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        if (!_engaged || !_merged || type != DIRECT_DAMAGE || !damage || !victim || victim != me->GetVictim()
            || !victim->IsPlayer())
            return;
        uint32 const stacks = DungeonKit::AddStacks(victim, SPELL_VENOM_BITE, 1, me, Tune::kVenomBiteCap);
        if (stacks >= Tune::kVenomBiteCap && !_venomCapLogged)
        {
            _venomCapLogged = true;
            LogCb("venom-cap", Acore::StringFormat("target={} stacks={}", victim->GetName(), stacks));
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest wailing cobrahn`
    // ----------------------------------------------------------------------------------------------------------------
    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_STRIKE:
                if (!_strike.live)
                    _strikeAt = _now;
                break;
            case ACTION_TEST_STAGGER:
                Stagger("test");
                break;
            case ACTION_TEST_SLUMBER:
                if (!_heroic && !_merged)
                    _slumberAt = _now;
                break;
            case ACTION_TEST_HEAL:
                _healAt = _now;
                break;
            case ACTION_TEST_BOLT:
                _boltAt = _now;
                break;
            case ACTION_TEST_MERGE:
                if (!_heroic && !_merged)
                    Merge("test");
                break;
            case ACTION_TEST_TWIN:
                if (Creature* serpent = Serpent(); _heroic && serpent && !_serpentBody.Fallen() && !_twin.Open())
                {
                    uint32 lethal = serpent->GetHealth();
                    _serpentBody.Intercept(serpent, lethal);
                    serpent->SetHealth(1);
                    OnFell(Body::Serpent);
                }
                break;
            case ACTION_TEST_SHUDDER:
                if (_heroic)
                    Shudder("test");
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
            case DATA_TEST_HEROIC:
                return _heroic ? 1 : 0;
            default:
                return 0;
        }
    }

    std::string DescribeState()
    {
        Creature* serpent = Serpent();
        return Acore::StringFormat("engaged={} heroic={} merged={} t={}s | strike in {} live={} slumber in {} heal in "
            "{} bolt in {} | bar={} | cobrahn={:.1f}%{} serpent={}{} twin={}({}ms) soul={} | dreamers={} portal={} "
            "crossing={} | strikes={} staggers={} heals={} kicks={} portals={} crossings={} rises={} shudders={}",
            _engaged ? 1 : 0, _heroic ? 1 : 0, _merged ? 1 : 0, _now / 1000, Until(_strikeAt, _now),
            _strike.live ? 1 : 0, Until(_slumberAt, _now), Until(_healAt, _now), Until(_boltAt, _now),
            BarName(_bar.bar), me->GetHealthPct(), _myBody.Fallen() ? " (fallen)" : "",
            serpent ? Acore::StringFormat("{:.1f}%", serpent->GetHealthPct()) : std::string("-"),
            _serpentBody.Fallen() ? " (fallen)" : "", BodyName(_twin.Fallen()), _twin.LeftMs(), _soulStacks,
            _dream.World().Count(), _dream.Portal().IsOpen() ? "open" : "shut", _crossing.IsOpen() ? "open" : "shut",
            _strikes, _staggers, _healsLanded, _kicks, _portals, _crossings, _rises, _shudders);
    }

    void UpdateAI(uint32 diff) override
    {
        WailingCavernsRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (_engaged && !_heroic)
        {
            // The pool keeps both bodies on its mirror and, once emptied, kills them (the serpent first).
            if (Creature* serpent = Serpent())
                _pool.Update(serpent);
            _pool.Update(me);
            if (!me->IsAlive())
                return;
        }
        if (_engaged && _finishPending)
        {
            FinishTwin();       // CB8: the serpent died inside the window while he lay held (queued, rule 41)
            return;
        }

        // A held body never calls UpdateVictim (the kit's HeldBody rule): the fight's beats run on.
        bool const fallen = _engaged && _myBody.Fallen();
        bool const fighting = !fallen && UpdateVictim();
        if (!fighting && !fallen && !_dream.Holding(me))
            return;
        if (!_engaged)
            return;
        if (fighting && !_arena.Update(me, diff))
            return;     // off his cavern, or nobody in it for 10 s: evading (the release wakes everyone)

        // The dream, the doors, the strikes and the heroic clocks move every tick, cast or not; while he holds
        // (every living player dreams) or lies held, only these run (rule 77: the dream-side beats).
        _now += diff;
        _dream.Update(me, diff);
        _crossing.Update(me, _dream.World(), diff);
        UpdateStrike();
        UpdateTwin(diff);
        UpdateHeroicClocks(diff);
        UpdatePark(false);
        if (!fighting)
            return;

        if (MergeDue(_heroic, _merged, me->GetHealthPct()))
        {
            Merge("health");
            return;
        }

        CheckBar();     // F-1c (R-1-N M1): a bar that failed on completion never gates the rest
        if (me->HasUnitState(UNIT_STATE_CASTING) || _bar.bar != Bar::None)
            return;
        if (!_merged)
        {
            switch (NextBar(!_heroic && _now >= _slumberAt, _now >= _healAt, _now >= _boltAt))
            {
                case Bar::Slumber:
                    TrySlumber();
                    break;
                case Bar::Heal:
                    TryHeal();
                    break;
                case Bar::Bolt:
                    TryBolt();
                    break;
                default:
                    break;
            }
        }
        if (!me->HasUnitState(UNIT_STATE_CASTING))
            DoMeleeAttackIfReady();
    }

    // A bar finished: its effect lands.
    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (!spell || !_engaged || _bar.bar == Bar::None || spell->Id != _bar.spell)
            return;
        Bar const bar = _bar.bar;
        ObjectGuid const target = _bar.target;
        _bar = BarState{};
        switch (bar)
        {
            case Bar::Slumber:
                OpenPortal();
                break;
            case Bar::Heal:
                HealLanded();
                break;
            case Bar::Bolt:
                BoltLanded(target);
                break;
            default:
                break;
        }
    }

    // Healing Touch kicked is the reward (normal) or expected (heroic); the other bars cannot be interrupted, and if
    // one fails anyway (a death, a charm) it is tried again in a second (rule 15). Heroic, his fall interrupts a heal
    // (HeldBody's LieDown, the body already fallen): logged, never a kick.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell || !_engaged || _bar.bar == Bar::None || spell->Id != _bar.spell || !me->IsAlive())
            return;     // a death interrupts the bar before JustDied: no kick counted on the corpse
        if (HealFailCountsAsKick(_bar.bar, _myBody.Fallen()))
        {
            ++_kicks;
            LogCb("heal-kicked", Acore::StringFormat("kicks={}", _kicks));
        }
        else if (_bar.bar == Bar::Heal)
            LogCb("heal-lost", "reason=fell (his hold's interrupt, not a kick)");     // F-1c (R-1-N N1)
        else
        {
            LogCb("bar-failed", Acore::StringFormat("bar={}", BarName(_bar.bar)));
            if (_bar.bar == Bar::Slumber)
                _slumberAt = _now + Tune::kBarRetryMs;
        }
        _bar = BarState{};
    }

private:
    struct BarState
    {
        Bar bar = Bar::None;
        uint32 spell = 0;
        ObjectGuid target;
    };

    struct Strike
    {
        bool live = false;
        bool merged = false;
        bool shimmered = false;
        uint32 startAt = 0;
        uint32 landAt = 0;
        Position from;
        float facing = 0.f;
        float length = 0.f;
        float pct = 0.f;
        std::string target;
        MechanicHandle dream;
        MechanicHandle awake;
    };

    static DungeonKit::SharedHealthPoolSpec PoolSpec()
    {
        DungeonKit::SharedHealthPoolSpec spec;
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        return spec;
    }

    // CB8: a held body. Cobrahn lies down rooted; the serpent's own AI keeps its root (the HeldBody's stand-up must
    // not lift it).
    static DungeonKit::HeldBodySpec BodySpec(bool cobrahn)
    {
        DungeonKit::HeldBodySpec spec;
        spec.holds = Tune::kTwinHolds;
        spec.holdLimit = Ms(0);            // the window is this script's (TwinDeathClock): a rise, never a finish
        spec.look = true;
        spec.root = cobrahn;
        spec.revivePct = Tune::kTwinRisePct;
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        return spec;
    }

    void LogCb(char const* mechanic, std::string const& detail = {}) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("hp={} t={}{}{}",
            uint32(me->GetHealthPct()), _now / 1000, detail.empty() ? "" : " ", detail));
    }

    Creature* Serpent() const
    {
        if (_serpent.IsEmpty())
            return nullptr;
        Creature* serpent = ObjectAccessor::GetCreature(*me, _serpent);
        return serpent && serpent->IsInWorld() ? serpent : nullptr;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The fight's players and the floor
    // ----------------------------------------------------------------------------------------------------------------

    // The players of his fight in either world: alive, not game masters, in combat with him or dreaming, near the
    // serpent's spot. Dreamers of another fight are never near (rule 76: sections apart).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        Position const spot = SpawnSpot();
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!Counts(p) || p->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) > kFightRangeYd)
                continue;
            if (p->IsInCombatWith(me) || DungeonKit::IsDreaming(p))
                out.push_back(p);
        }
        return out;
    }

    std::optional<float> FloorAt(Vec2 p, float refZ) const
    {
        float const h = me->GetMap()->GetHeight(kPhaseBoth, p.x, p.y, refZ + 3.f, true);
        if (h <= INVALID_HEIGHT || std::fabs(h - refZ) > Tune::kFloorProbeYd)
            return std::nullopt;
        if (!_room.Contains(p, h))
            return std::nullopt;
        return h;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // CB1 the Dream Serpent
    // ----------------------------------------------------------------------------------------------------------------

    // On his spawn in the dream. `risePct` applies when `rising` (the heroic Twin Death's rise of a serpent that died).
    Creature* SummonSerpent(float risePct, bool rising)
    {
        Creature* serpent = _dream.World().SummonDream(me, NPC_DREAM_SERPENT, SpawnSpot(), kPhaseDream);
        if (!serpent)
        {
            LogCb("serpent-summon-failed");
            return nullptr;
        }
        _serpent = serpent->GetGUID();
        _serpentGone = false;
        _serpentBody.Reset(serpent);
        serpent->SetControlled(true, UNIT_STATE_ROOT);
        serpent->CastSpell(serpent, SPELL_DREAM_SERPENT_LOOK, true);
        if (_heroic)
        {
            // Heroic: 200,000 at level 60 (WP-H's heroic copy of 301770; until it exists, set here: a no-op after).
            uint32 const health = Health::kCobrahn.heroic;
            if (serpent->GetLevel() < me->GetLevel())
                serpent->SetLevel(me->GetLevel());
            if (serpent->GetMaxHealth() != health)
            {
                serpent->SetCreateHealth(health);
                serpent->SetMaxHealth(health);
                serpent->SetHealth(health);
                LogCb("serpent-heroic-fallback", Acore::StringFormat("health={} level={}", health,
                    serpent->GetLevel()));
            }
        }
        if (rising)
            serpent->SetHealth(std::max<uint32>(1, serpent->CountPctFromMaxHealth(risePct)));
        for (ObjectGuid const& guid : _dream.World().Dreamers())
            if (Player* dreamer = ObjectAccessor::GetPlayer(*me, guid))
                serpent->EngageWithTarget(dreamer);
        return serpent;
    }

    void DespawnSerpent()
    {
        if (Creature* serpent = Serpent())
            serpent->DespawnOrUnsummon();
        _serpent.Clear();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // CB2 Serpent Strike and CB3 the stagger
    // ----------------------------------------------------------------------------------------------------------------
    Player* PickStrikeTarget(bool awakeOnly) const
    {
        std::vector<Player*> pool;
        for (Player* p : FightPlayers())
            if (!awakeOnly || !DungeonKit::IsDreaming(p))
                pool.push_back(p);
        if (pool.empty())
            return nullptr;
        return pool[urand(0, uint32(pool.size()) - 1)];     // uniform (rule 27); the tank included (s7 #30 h)
    }

    MechanicHandle RegisterLane(Position const& from, float facing, float length, uint32 warnMs, float pct, uint32 tag,
        DungeonKit::DreamSide side, bool venom)
    {
        Position const start(from.GetPositionX(), from.GetPositionY(), from.GetPositionZ(), facing);
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(start), facing, length, Tune::kLaneWidthYd,
            Ms(warnMs));
        if (!ref.IsValid())
            return {};
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_SERPENT_STRIKE).Weakened()
            .Within(_bounds).Tag(tag);
        if (venom)
            ref.Rider(SPELL_VENOM_STRIKE);
        ApplyDreamSide(ref, side);      // rule 78: the world it is drawn and judged in
        return ref.Handle();
    }

    void UpdateStrike()
    {
        if (_strike.live)
        {
            if (!_strike.merged && !_strike.shimmered && _now >= _strike.startAt + ShimmerDelayMs())
                Shimmer();
            if (_now >= _strike.landAt)
                LandStrike();
            return;
        }
        if (_now < _strikeAt)
            return;
        if (_merged)
            MergedStrike();
        else
            Rear();
    }

    // The serpent rears: the dream lane for the whole 3 s (it lands with the shimmer).
    void Rear()
    {
        Creature* serpent = Serpent();
        if (!serpent || _serpentBody.Fallen())
        {
            _strikeAt = _now + Tune::kBarRetryMs;  // a held serpent does not strike (CB8); tried each second
            return;
        }
        Player* target = PickStrikeTarget(false);
        if (!target)
        {
            _strikeAt = _now + Tune::kBarRetryMs;
            return;
        }
        Position const from = serpent->GetPosition();
        DungeonKit::LinePath const lane = StrikeLane(V(from), from.GetPositionZ(), V(target->GetPosition()),
            serpent->GetOrientation(), _room);
        float const pct = StrikePct(_heroic, false, _soulStacks);
        _strike = Strike{};
        _strike.live = true;
        _strike.startAt = _now;
        _strike.landAt = _now + Tune::kRearMs;
        _strike.from = from;
        _strike.facing = lane.facing;
        _strike.length = lane.length;
        _strike.pct = pct;
        _strike.target = target->GetName();
        _strike.dream = RegisterLane(from, lane.facing, lane.length, Tune::kRearMs, pct, TAG_STRIKE_DREAM,
            DungeonKit::DreamSide::Dream, _heroic);
        _rear.Clear();

        serpent->SetFacingTo(lane.facing);
        serpent->SetUInt32Value(UNIT_NPC_EMOTESTATE, kEmoteRear);
        if (serpent->CastSpell(serpent, SPELL_SERPENT_REAR, false) != SPELL_CAST_OK)
            LogCb("rear-bar-refused");      // the bar is the look; the lanes run on this clock

        StrikePeriod const period = StrikePeriodFor(_heroic, _soulStacks, _dream.World().Count() > 0);
        _strikeAt = _now + period.ms;
        ++_strikes;
        LogCb("strike-rear", Acore::StringFormat("target={} dreaming={} lane={:.1f} bearing={:.2f} pct={:.0f} "
            "next={}ms floored={} soul={} ok={}", _strike.target, DungeonKit::IsDreaming(target) ? 1 : 0,
            lane.length, lane.facing, pct, period.ms, period.floored ? 1 : 0, _soulStacks, _strike.dream ? 1 : 0));
    }

    // The awake world sees only the last 1.5 s: the same lane, registered to land with the dream's.
    void Shimmer()
    {
        _strike.shimmered = true;
        _strike.awake = RegisterLane(_strike.from, _strike.facing, _strike.length, Tune::kShimmerMs, _strike.pct,
            TAG_STRIKE_AWAKE, DungeonKit::DreamSide::Awake, _heroic);
        Talk(EMOTE_SHIMMER);
        LogCb("strike-shimmer", Acore::StringFormat("ok={}", _strike.awake ? 1 : 0));
    }

    void LandStrike()
    {
        bool const merged = _strike.merged;
        std::string const target = _strike.target;
        _strike.live = false;
        if (!merged)
            if (Creature* serpent = Serpent())
            {
                serpent->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0);
                serpent->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK_UNARMED);
            }
        LogCb("strike", Acore::StringFormat("target={} merged={} rear-damage={}", target, merged ? 1 : 0,
            merged ? 0 : RearTotal()));
    }

    // CB3: the strike canceled; both bodies Recoil.
    void Stagger(char const* why)
    {
        if (!_strike.live || _strike.merged)
            return;
        if (_strike.dream)
            Mechanic::Cancel(me, _strike.dream);
        if (_strike.awake)
            Mechanic::Cancel(me, _strike.awake);
        _strike.live = false;
        Creature* serpent = Serpent();
        if (serpent)
        {
            serpent->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0);
            serpent->CastSpell(serpent, SPELL_RECOIL, true);
        }
        me->CastSpell(me, SPELL_RECOIL, true);
        Talk(EMOTE_STAGGER);
        ++_staggers;
        Player* top = _rear.Top(me);
        LogCb("stagger", Acore::StringFormat("why={} damage={} need={} top={} staggers={} in={}ms", why, RearTotal(),
            Tune::kStaggerDamage(_heroic), top ? top->GetName() : "-", _staggers, _now - _strike.startAt));
    }

    uint64 RearTotal()
    {
        uint64 total = 0;
        for (auto const& entry : _rear.Ranking())
            total += entry.second;
        return total;
    }

    void CancelStrike(char const* why)
    {
        if (!_strike.live)
            return;
        if (_strike.dream)
            Mechanic::Cancel(me, _strike.dream);
        if (_strike.awake)
            Mechanic::Cancel(me, _strike.awake);
        _strike.live = false;
        if (Creature* serpent = Serpent())
            serpent->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0);
        LogCb("strike-canceled", Acore::StringFormat("why={}", why));
    }

    // CB5: after the merge a plain lane from him through a random player, 2 s, 40% + Weakened.
    void MergedStrike()
    {
        Player* target = PickStrikeTarget(true);
        _strikeAt = _now + Tune::kStrikeEveryMs;
        if (!target)
            return;
        Position const from = me->GetPosition();
        DungeonKit::LinePath const lane = StrikeLane(V(from), from.GetPositionZ(), V(target->GetPosition()),
            me->GetOrientation(), _room);
        float const pct = StrikePct(false, true, 0);
        _strike = Strike{};
        _strike.live = true;
        _strike.merged = true;
        _strike.startAt = _now;
        _strike.landAt = _now + Tune::kMergedWarnMs;
        _strike.target = target->GetName();
        _strike.awake = RegisterLane(from, lane.facing, lane.length, Tune::kMergedWarnMs, pct, TAG_STRIKE_MERGED,
            DungeonKit::DreamSide::Awake, false);
        ++_strikes;
        LogCb("strike-merged", Acore::StringFormat("target={} lane={:.1f} pct={:.0f} ok={}", _strike.target,
            lane.length, pct, _strike.awake ? 1 : 0));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // CB5 the merge (normal, 30%)
    // ----------------------------------------------------------------------------------------------------------------
    void Merge(char const* why)
    {
        _merged = true;
        CancelStrike("merge");
        if (_bar.bar != Bar::None)
        {
            _bar = BarState{};
            me->InterruptNonMeleeSpells(false);     // no kick counted: the bar is cleared first
        }
        _dream.Portal().Clear(me);                  // the portal shuts (no stake: the merge is no failure)
        _dream.World().WakeAll(me, DungeonKit::DreamWake::WakeAll);
        DespawnSerpent();
        CancelPark();
        me->CastSpell(me, SPELL_SERPENT_FORM, true);
        me->SetDisplayId(kDisplaySerpent);          // the serpent in the waking world (stock size: no scale)
        Talk(SAY_MERGE);
        _slumberAt = _healAt = _boltAt = kNever;
        _strikeAt = _now + Tune::kMergedFirstMs;
        Describe();
        LogCb("merge", Acore::StringFormat("why={} pool={}", why, _pool.Current()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // CB4 the dream: the normal portal, the heroic doors
    // ----------------------------------------------------------------------------------------------------------------
    void OpenPortal()
    {
        GameObject* portal = _dream.OpenPortal(me, _portalSpot);
        ++_portals;
        LogCb("portal", Acore::StringFormat("at=({:.1f}, {:.1f}, {:.1f}) ok={}", _portalSpot.GetPositionX(),
            _portalSpot.GetPositionY(), _portalSpot.GetPositionZ(), portal ? 1 : 0));
    }

    void OpenDoors()
    {
        float const o = _portalSpot.GetOrientation();
        GameObject* portal = me->SummonGameObject(GO_DREAM_PORTAL, _portalSpot.GetPositionX(),
            _portalSpot.GetPositionY(), _portalSpot.GetPositionZ(), o, 0.f, 0.f, std::sin(o / 2.f), std::cos(o / 2.f),
            3600);
        GameObject* light = _dream.World().SummonDreamObject(me, GO_WAKING_LIGHT, _portalSpot, kPhaseDream);
        if (portal)
            _portalGo = portal->GetGUID();
        if (light)
            _lightGo = light->GetGUID();
        if (Creature* look = _dream.World().SummonDream(me, NPC_WAKING_LIGHT, _portalSpot, kPhaseDream))
        {
            _lightLook = look->GetGUID();
            look->CastSpell(look, SPELL_WAKING_LIGHT_LOOK, true);
        }
        DungeonKit::CrossingSpec spec = CobrahnCrossing();
        spec.tag = TAG_CROSSING;
        spec.stacksOf = [this](Player* player) { return TerrorStacks(player); };
        spec.onCross = [this](Player* player, bool intoDream) { OnCrossed(player, intoDream); };
        bool const open = _crossing.Open(me, _dream.World(), portal, light, std::move(spec));
        Creature* fragment = _dream.SpawnCarried(me, _portalSpot, true);
        Talk(EMOTE_SLUMBER);
        ++_portals;
        LogCb("doors", Acore::StringFormat("open={} portal={} light={} fragment={}", open ? 1 : 0, portal ? 1 : 0,
            light ? 1 : 0, fragment ? 1 : 0));
    }

    void DespawnDoors()
    {
        if (GameObject* go = _portalGo.IsEmpty() ? nullptr : ObjectAccessor::GetGameObject(*me, _portalGo))
            go->DespawnOrUnsummon();
        if (GameObject* go = _lightGo.IsEmpty() ? nullptr : ObjectAccessor::GetGameObject(*me, _lightGo))
            go->DespawnOrUnsummon();
        if (Creature* look = _lightLook.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, _lightLook))
            look->DespawnOrUnsummon();
        _portalGo.Clear();
        _lightGo.Clear();
        _lightLook.Clear();
    }

    // The world's onEnter (the portal or the heroic door): the serpent takes the dreamer on (bots see it as an
    // attacker of theirs: playerbots' AttackersValue reads the threat lists).
    void OnDreamerEntered(Player* dreamer)
    {
        if (!dreamer)
            return;
        ++_dreamersTotal;
        if (Creature* serpent = Serpent())
            serpent->EngageWithTarget(dreamer);
        LogCb("dream-enter", Acore::StringFormat("dreamer={} bot={} dreamers={}", dreamer->GetName(),
            IsBotPlayer(dreamer) ? 1 : 0, _dream.World().Count()));
    }

    // The world's onWake (after the kit's Fragment report). The normal dream's 20 s end is the clean wake (the spec:
    // "then the dreamer wakes cleanly"); nothing else is a stake here (the stake is the strike itself).
    void OnDreamerWoke(Player* player, ObjectGuid guid, DungeonKit::DreamWake why)
    {
        if (player && !_ending && why == DungeonKit::DreamWake::Timer && player->IsAlive())
            player->CastSpell(player, SPELL_DREAM_WAKE, true);
        LogCb("dream-woke", Acore::StringFormat("dreamer={} why={}", guid.ToString(), DungeonKit::DreamWakeName(why)));
    }

    void OnPortalClosed(uint32 taken)
    {
        LogCb("portal-closed", Acore::StringFormat("taken={}", taken));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heroic: the crossing, CB10 the terrors, CB11 Shudder, CB9 One Soul
    // ----------------------------------------------------------------------------------------------------------------
    uint32 TerrorStacks(Player* player) const
    {
        if (!player)
            return 0;
        return DungeonKit::Stacks(player, DungeonKit::IsDreaming(player) ? SPELL_DEEP_TERRORS
            : SPELL_WAKING_NIGHTMARE);
    }

    void OnCrossed(Player* player, bool intoDream)
    {
        if (!player)
            return;
        uint32 const had = DungeonKit::Stacks(player, SPELL_WAKING_NIGHTMARE)
            + DungeonKit::Stacks(player, SPELL_DEEP_TERRORS);
        player->RemoveAurasDueToSpell(SPELL_WAKING_NIGHTMARE);
        player->RemoveAurasDueToSpell(SPELL_DEEP_TERRORS);
        _terrorClock[player->GetGUID()] = 0;
        ++_crossings;
        LogCb("cross", Acore::StringFormat("player={} bot={} into={} cleansed={} crossings={}", player->GetName(),
            IsBotPlayer(player) ? 1 : 0, intoDream ? "dream" : "awake", had, _crossings));
        Shudder("cross");
    }

    // CB11: 5% to everyone of the fight, both worlds (a both-world hit: its resolve caster in phase 3, rule 78).
    void Shudder(char const* why)
    {
        GuidSet targets;
        for (Player* p : FightPlayers())
            targets.insert(p->GetGUID());
        MechanicHandle const h = HitBothWorlds(targets, Tune::kShudderPct, SPELL_SHUDDER, SPELL_SCHOOL_SHADOW,
            TAG_SHUDDER);
        me->CastSpell(me, SPELL_SHUDDER_LOOK, true);
        if (Creature* serpent = Serpent())
            serpent->CastSpell(serpent, SPELL_SHUDDER_LOOK, true);
        ++_shudders;
        LogCb("shudder", Acore::StringFormat("why={} hit={} ok={} shudders={}", why, targets.size(), h ? 1 : 0,
            _shudders));
    }

    // The kit's RegistryHit (DungeonKitFields.h) in both worlds: a RunOut measured from him on exactly these players,
    // NoTelegraph, warn 0, with the both-world phase mask so its hidden resolve caster sees the dreamers too.
    MechanicHandle HitBothWorlds(GuidSet const& targets, float pct, uint32 spellId, uint8 school, uint32 tag)
    {
        GuidSet found;
        float reach = 0.f;
        float dz = 0.f;
        for (ObjectGuid const& guid : targets)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, guid);
            if (!Counts(player))
                continue;
            found.insert(guid);
            reach = std::max(reach, me->GetExactDist2d(player));
            dz = std::max(dz, std::fabs(player->GetPositionZ() - me->GetPositionZ()));
        }
        if (found.empty())
            return {};
        float constexpr kMarginYd = 10.f;
        BossMechanics::Eligibility who;
        who.carriers = found;
        MechanicRef ref = Mechanic::RunOut(me, nullptr, reach + kMarginYd, Ms(0));
        ref.Targets(found).From(BossMechanics::MeasuredFrom::Owner).NoTelegraph().ZTolerance(dz + kMarginYd)
            .Damage(pct).TankDamage(pct).School(school).Spell(spellId).Tag(tag);
        ApplyDreamSide(ref, DungeonKit::DreamSide::Both, who);
        return ref.Handle();
    }

    void UpdateHeroicClocks(uint32 diff)
    {
        if (!_heroic)
            return;
        _pollMs += diff;
        if (_pollMs >= Tune::kPollMs)
        {
            uint32 const elapsed = _pollMs;
            _pollMs = 0;
            UpdateTerrors(elapsed);
        }
        _soulMs += diff;
        if (_soulMs >= Tune::kSoulReassertMs)
        {
            _soulMs = 0;
            UpdateSoul();
        }
    }

    // CB10: a stack of the world's terror every 5 s a player stays in it (each player's own clock, reset by a
    // crossing); no cap but the client counter (logged).
    void UpdateTerrors(uint32 elapsed)
    {
        std::map<ObjectGuid, uint32> next;
        for (Player* p : FightPlayers())
        {
            uint32 clock = 0;
            if (auto it = _terrorClock.find(p->GetGUID()); it != _terrorClock.end())
                clock = it->second;
            uint32 const ticks = TerrorTicks(clock, elapsed);
            next[p->GetGUID()] = clock;
            if (!ticks)
                continue;
            bool const dreaming = DungeonKit::IsDreaming(p);
            uint32 const spell = dreaming ? SPELL_DEEP_TERRORS : SPELL_WAKING_NIGHTMARE;
            p->RemoveAurasDueToSpell(dreaming ? SPELL_WAKING_NIGHTMARE : SPELL_DEEP_TERRORS);  // never both worlds'
            uint32 const stacks = DungeonKit::AddStacks(p, spell, int32(ticks), me, Tune::kTerrorCeiling);
            if (stacks % Tune::kCrossAtStacks == 0 || stacks >= Tune::kTerrorCeiling)
                LogCb("terror", Acore::StringFormat("player={} world={} stacks={}{}", p->GetName(),
                    dreaming ? "dream" : "awake", stacks, stacks >= Tune::kTerrorCeiling ? " ceiling" : ""));
        }
        _terrorClock.swap(next);    // the dead and the gone drop out (their auras went with the death)
    }

    // CB9: both bodies carry One Soul, one stack per 5% between them (reasserted every second, rule 25).
    void UpdateSoul()
    {
        Creature* serpent = Serpent();
        float const serpentPct = serpent && serpent->IsAlive() ? serpent->GetHealthPct() : 0.f;
        uint32 const stacks = OneSoulStacks(me->GetHealthPct(), serpentPct);
        for (Unit* body : { static_cast<Unit*>(me), static_cast<Unit*>(serpent) })
        {
            if (!body || !body->IsAlive())
                continue;
            uint32 const have = DungeonKit::Stacks(body, SPELL_ONE_SOUL);
            if (have != stacks)
                DungeonKit::AddStacks(body, SPELL_ONE_SOUL, int32(stacks) - int32(have), body, Tune::kSoulCeiling);
        }
        if (stacks != _soulStacks)
            LogCb("one-soul", Acore::StringFormat("stacks={} cobrahn={:.1f} serpent={:.1f}", stacks,
                me->GetHealthPct(), serpentPct));
        _soulStacks = stacks;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // CB8 Twin Death (heroic)
    // ----------------------------------------------------------------------------------------------------------------
    void OnFell(Body body)
    {
        _twin.Fell(body);
        if (body == Body::Serpent)
            CancelStrike("serpent-fell");
        LogCb("twin-fall", Acore::StringFormat("body={} window={}ms", BodyName(body), Tune::kTwinWindowMs));
    }

    // The serpent's death (SummonedCreatureDies). Heroic, he lies held: both die (his finish queued to the next
    // update, rule 41). Heroic, he stands (no hold left, a GM's kill): the serpent's window opens, and it comes back
    // at 30% if he is not down inside it. Normal: the pool's death tick or a GM (logged).
    void OnSerpentDied(Unit* killer)
    {
        if (_ending || !_engaged)
            return;
        if (!_heroic)
        {
            LogCb("serpent-died", Acore::StringFormat("killer={} pool={}", killer ? killer->GetName() : "-",
                _pool.Current()));
            return;
        }
        if (_myBody.Fallen())
        {
            _finishPending = true;
            _finishBy = killer ? killer->GetGUID() : ObjectGuid::Empty;
            return;
        }
        _serpentGone = true;
        if (!_twin.Open())
            OnFell(Body::Serpent);
        LogCb("serpent-died-standing", Acore::StringFormat("killer={}", killer ? killer->GetName() : "-"));
    }

    // Both down inside the window: he dies to the serpent's killer (or the loot recipient, or anyone on the map, so
    // the credit and the bind land; the pool's rule).
    void FinishTwin()
    {
        _finishPending = false;
        Unit* killer = _finishBy.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*me, _finishBy);
        if (killer && !killer->IsInMap(me))
            killer = nullptr;
        if (!killer)
            killer = me->GetLootRecipient();
        if (!killer)
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource(); Counts(p))
                {
                    killer = p;
                    break;
                }
        LogCb("twin-death", Acore::StringFormat("second=serpent killer={}", killer ? killer->GetName() : "-"));
        _twin.Close();
        me->LowerPlayerDamageReq(me->GetMaxHealth());
        _myBody.Finish(me, killer);
    }

    void UpdateTwin(uint32 diff)
    {
        if (!_heroic || !_twin.Update(diff))
            return;
        Body const body = _twin.Fallen();
        _twin.Close();
        if (body == Body::Cobrahn)
        {
            _myBody.Revive(me, Tune::kTwinRisePct);
            me->CastSpell(me, SPELL_TWIN_RISE, true);
        }
        else if (_serpentGone)
        {
            if (Creature* serpent = SummonSerpent(Tune::kTwinRisePct, true))
            {
                serpent->CastSpell(serpent, SPELL_TWIN_RISE, true);
                Describe();     // the kill-together pair names the new body
            }
        }
        else if (Creature* serpent = Serpent())
        {
            _serpentBody.Revive(serpent, Tune::kTwinRisePct);
            serpent->SetControlled(true, UNIT_STATE_ROOT);
            serpent->CastSpell(serpent, SPELL_TWIN_RISE, true);
        }
        Talk(EMOTE_TWIN_RISE);
        ++_rises;
        LogCb("twin-rise", Acore::StringFormat("body={} pct={:.0f} rises={}", BodyName(body), Tune::kTwinRisePct,
            _rises));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bars (the druid body): Druid's Slumber (normal), Healing Touch, Lightning Bolt
    // ----------------------------------------------------------------------------------------------------------------
    bool StartBar(Bar bar, uint32 spell, Unit* target)
    {
        SpellCastResult const r = me->CastSpell(target, spell, false);
        if (r != SPELL_CAST_OK)
        {
            LogCb("bar-refused", Acore::StringFormat("bar={} result={}", BarName(bar), uint32(r)));
            return false;
        }
        _bar.bar = bar;
        _bar.spell = spell;
        _bar.target = target ? target->GetGUID() : ObjectGuid::Empty;
        return true;
    }

    // F-1c (R-1-N M1, R-1-S M1, as Skum's CheckBoltBar): a bar whose cast ended without OnSpellCast or OnSpellFailed
    // (the engine fails it on completion when the target dreams, died, or left line of sight or range) is cleared and
    // logged; a lost Slumber is tried again in a second, as OnSpellFailed does. No kick counts. It cannot fire on the
    // bar's first tick: StartBar records the bar only after CastSpell returned OK, with the spell already current.
    void CheckBar()
    {
        if (!BarLost(_bar.bar, me->FindCurrentSpellBySpellId(_bar.spell) != nullptr))
            return;
        LogCb("bar-lost", Acore::StringFormat("bar={} (the cast ended without landing)", BarName(_bar.bar)));
        if (_bar.bar == Bar::Slumber)
            _slumberAt = _now + Tune::kBarRetryMs;
        _bar = BarState{};
    }

    void TrySlumber()
    {
        _slumberAt = _now + _slumberEveryMs;
        Talk(EMOTE_SLUMBER);
        if (!StartBar(Bar::Slumber, SPELL_DRUIDS_SLUMBER, me))
            _slumberAt = _now + Tune::kBarRetryMs;
        else
            LogCb("slumber", Acore::StringFormat("next={}ms", _slumberEveryMs));
    }

    void TryHeal()
    {
        _healAt = _now + Tune::kHealEveryMs;
        if (StartBar(Bar::Heal, SPELL_HEALING_TOUCH, me))
        {
            Mechanic::NoteNextCastIn(me, SPELL_HEALING_TOUCH, Ms(Tune::kHealEveryMs));
            LogCb("heal-cast");
        }
        else
            _healAt = _now + Tune::kBarRetryMs;
    }

    void TryBolt()
    {
        _boltAt = _now + Tune::kBoltEveryMs;
        Unit* victim = me->GetVictim();
        if (!victim || !victim->IsPlayer())
            return;     // a pet holds him: melee only this round
        if (!StartBar(Bar::Bolt, SPELL_LIGHTNING_BOLT, victim))
            _boltAt = _now + Tune::kBarRetryMs;
    }

    // CB6: normal, he heals 5% (into the pool); heroic, the standing body with less health heals 10%.
    void HealLanded()
    {
        Creature* serpent = Serpent();
        bool const serpentUp = serpent && serpent->IsAlive() && !_serpentBody.Fallen();
        Body const body = HealTarget(_heroic, me->GetHealthPct(), !_myBody.Fallen(),
            serpentUp ? serpent->GetHealthPct() : 100.f, serpentUp);
        Creature* unit = body == Body::Cobrahn ? me : body == Body::Serpent ? serpent : nullptr;
        if (!unit)
            return;
        int32 const bp = int32(HealAmount(_heroic, unit->GetMaxHealth()));
        unit->CastCustomSpell(unit, SPELL_HEALING_TOUCH_HEAL, &bp, nullptr, nullptr, true);
        ++_healsLanded;
        LogCb("heal", Acore::StringFormat("body={} amount={} heals={}", BodyName(body), bp, _healsLanded));
    }

    void BoltLanded(ObjectGuid targetGuid)
    {
        Player* target = targetGuid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, targetGuid);
        if (!Counts(target) || DungeonKit::IsDreaming(target))
            return;     // it crossed during the bar: the bolt never crosses (rule 78)
        float const pct = BoltPct(_heroic, _soulStacks);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_LIGHTNING_BOLT_HIT;
        spec.weakened = false;
        spec.tag = TAG_BOLT;
        DungeonKit::RegistryHit(me, GuidSet{ target->GetGUID() }, spec);
        LogCb("bolt", Acore::StringFormat("target={} pct={:.0f}", target->GetName(), pct));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The tank's spot (s7 #20 A): east or west of the serpent's spot, off the lanes' origin
    // ----------------------------------------------------------------------------------------------------------------
    void UpdatePark(bool force)
    {
        if (_merged)
            return;
        if (!force && _now < _parkAt + Tune::kParkRenewMs)
            return;
        _parkAt = _now;     // a refresh every 25 s, a retry as often when no floor was found
        CancelPark();
        Position const spot = SpawnSpot();
        std::optional<Position> best;
        float bestD = 0.f;
        for (Vec2 const& c : ParkCandidates(V(spot)))
        {
            std::optional<float> const z = FloorAt(c, spot.GetPositionZ());
            if (!z)
                continue;
            float const d = DungeonKit::Distance(V(me->GetPosition()), c);
            if (!best || d < bestD)
            {
                best = Position(c.x, c.y, *z, 0.f);
                bestD = d;
            }
        }
        if (!best)
        {
            LogCb("park-none", "no floor east or west of the serpent");
            return;
        }
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(*best), Tune::kParkRadiusYd,
            Ms(Tune::kParkLifeMs));
        ref.Park(me).NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(TAG_PARK);
        _park = ref.Handle();
        if (force)
            LogCb("park", Acore::StringFormat("at=({:.1f}, {:.1f}) from={:.1f}", best->GetPositionX(),
                best->GetPositionY(), bestD));
    }

    void CancelPark()
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = {};
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bots and the cleanup
    // ----------------------------------------------------------------------------------------------------------------
    void Describe()
    {
        BossMechanics::Descriptor d;
        // s7 #28 A: Healing Touch is the kick (normal a reward, heroic expected); the bolt, the portal bar and the
        // serpent's rear cannot be interrupted (do not spend a kick on them).
        d.interrupts.emplace_back(uint32(NPC_COBRAHN), uint32(SPELL_HEALING_TOUCH), Tune::kHealKickPriority,
            Ms(Tune::kHealEveryMs));
        d.interrupts.emplace_back(uint32(NPC_COBRAHN), uint32(SPELL_DRUIDS_SLUMBER), uint8(0));
        d.interrupts.emplace_back(uint32(NPC_COBRAHN), uint32(SPELL_LIGHTNING_BOLT), uint8(0));
        d.interrupts.emplace_back(uint32(NPC_DREAM_SERPENT), uint32(SPELL_SERPENT_REAR), uint8(0));
        // Venom (Poison) is a dispel reward on both difficulties.
        d.dispels.emplace_back(uint32(SPELL_VENOM_BITE), uint8(1));
        d.dispels.emplace_back(uint32(SPELL_VENOM_STRIKE), uint8(1));
        Creature* serpent = Serpent();
        if (_heroic && serpent)
        {
            // The heroic bot plan (Build spec, drill row 4): the bodies leveled within 5%, evened at 5%, each held at
            // 3% until both are there (then the burst inside the 10 s window).
            BossMechanics::KillTogetherSpec together;
            together.units = { me->GetGUID(), serpent->GetGUID() };
            together.priority = 0;
            together.who = BossMechanics::Who::Dps;
            together.levelPct = 5.f;
            together.evenPct = 5.f;
            together.floorPct = 3.f;
            Mechanic::AddKillTogether(d, together);
        }
        else if (serpent)
            d.targets.emplace_back(uint32(NPC_DREAM_SERPENT), int8(0), BossMechanics::Who::Dps);   // the dreamers'
        _dream.Describe(d);     // s10 #12 A: the bots never attack the Fragment of Nightmare
        Mechanic::Describe(me, std::move(d));
    }

    // RB-1: everything of the pull in one place: the bar, the strike, the park, the doors, the bodies, the serpent,
    // every aura this fight put on a player or a body, the clocks and counters, the leash. The dream bundle's end
    // paths run before this. `restoreLook`: the merged display back to his own (not on his death: the corpse stays a
    // serpent).
    void Cleanup(char const* why, bool restoreLook)
    {
        bool const casting = _bar.bar != Bar::None;
        _bar = BarState{};
        if (casting && me->IsAlive())
            me->InterruptNonMeleeSpells(false);
        CancelStrike(why);
        _strike = Strike{};
        CancelPark();
        _crossing.Clear(me);
        DespawnDoors();
        Creature* serpent = Serpent();
        _serpentBody.Reset(serpent);
        if (me->IsAlive())
            _myBody.Reset(me);
        _twin.Close();
        DespawnSerpent();
        _pool.Reset();
        for (uint32 spell : { uint32(SPELL_RECOIL), uint32(SPELL_ONE_SOUL) })
            me->RemoveAurasDueToSpell(spell);
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                for (uint32 spell : { uint32(SPELL_VENOM_BITE), uint32(SPELL_VENOM_STRIKE),
                    uint32(SPELL_WAKING_NIGHTMARE), uint32(SPELL_DEEP_TERRORS) })
                    p->RemoveAurasDueToSpell(spell);
        if (_merged && restoreLook && me->IsAlive())
            me->RestoreDisplayId();
        if (_engaged)
            LogCb("cleanup", Acore::StringFormat("why={}", why));
        _engaged = false;
        _merged = false;
        _now = 0;
        _strikeAt = _slumberAt = _healAt = _boltAt = kNever;
        _parkAt = 0;
        _pollMs = _soulMs = 0;
        _soulStacks = 0;
        _terrorClock.clear();
        _rear.Clear();
        _finishPending = false;
        _finishBy.Clear();
        _serpentGone = false;
        _venomCapLogged = false;
        _strikes = _staggers = _healsLanded = _kicks = _portals = _dreamersTotal = _crossings = _rises = 0;
        _shudders = 0;
        _arena.Reset();
        _ending = false;
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    DungeonKit::DreamFight _dream;
    DungeonKit::DreamCrossing _crossing;
    DungeonKit::SharedHealthPool _pool;
    DungeonKit::HeldBody _myBody;
    DungeonKit::HeldBody _serpentBody;
    DungeonKit::DamageLedger _rear;
    TwinDeathClock _twin;
    Strike _strike;
    BarState _bar;
    Position _portalSpot;
    ObjectGuid _serpent;
    ObjectGuid _portalGo;
    ObjectGuid _lightGo;
    ObjectGuid _lightLook;
    ObjectGuid _finishBy;
    MechanicHandle _park;
    std::map<ObjectGuid, uint32> _terrorClock;
    uint32 _now = 0;
    uint32 _strikeAt = kNever;
    uint32 _slumberAt = kNever;
    uint32 _healAt = kNever;
    uint32 _boltAt = kNever;
    uint32 _slumberEveryMs = 30000;
    uint32 _parkAt = 0;
    uint32 _pollMs = 0;
    uint32 _soulMs = 0;
    uint32 _soulStacks = 0;
    uint32 _strikes = 0;
    uint32 _staggers = 0;
    uint32 _healsLanded = 0;
    uint32 _kicks = 0;
    uint32 _portals = 0;
    uint32 _dreamersTotal = 0;
    uint32 _crossings = 0;
    uint32 _rises = 0;
    uint32 _shudders = 0;
    bool _finishPending = false;
    bool _serpentGone = false;          // heroic: the serpent died standing (no hold left); it comes back at the rise
    bool _venomCapLogged = false;
    bool _merged = false;
    bool _ending = false;               // an end path (reset, evade, death) is releasing the dream
    bool _heroic = false;
    bool _engaged = false;
};

namespace
{
    boss_lord_cobrahn_rework* CobrahnAI(ChatHandler* handler)
    {
        Creature* boss = WailingCavernsTest::FindBoss(handler, NPC_COBRAHN);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_lord_cobrahn_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Lord Cobrahn does not run boss_lord_cobrahn_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_lord_cobrahn_rework* ai = CobrahnAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Lord Cobrahn is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("cobrahn {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return WailingCavernsTest::ShowBossInfo(handler, NPC_COBRAHN, BOSS_COBRAHN);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_lord_cobrahn_rework* ai = CobrahnAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("cobrahn: {}", ai->DescribeState());
        return true;
    }

    bool HandleStrike(ChatHandler* handler) { return Fire(handler, ACTION_TEST_STRIKE, "strike"); }
    bool HandleStagger(ChatHandler* handler) { return Fire(handler, ACTION_TEST_STAGGER, "stagger"); }
    bool HandleSlumber(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SLUMBER, "slumber"); }
    bool HandleHeal(ChatHandler* handler) { return Fire(handler, ACTION_TEST_HEAL, "heal"); }
    bool HandleBolt(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BOLT, "bolt"); }
    bool HandleMerge(ChatHandler* handler) { return Fire(handler, ACTION_TEST_MERGE, "merge"); }
    bool HandleTwin(ChatHandler* handler) { return Fire(handler, ACTION_TEST_TWIN, "twin"); }
    bool HandleShudder(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SHUDDER, "shudder"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "strike",  HandleStrike,  SEC_GAMEMASTER, Console::No },
            { "stagger", HandleStagger, SEC_GAMEMASTER, Console::No },
            { "slumber", HandleSlumber, SEC_GAMEMASTER, Console::No },
            { "heal",    HandleHeal,    SEC_GAMEMASTER, Console::No },
            { "bolt",    HandleBolt,    SEC_GAMEMASTER, Console::No },
            { "merge",   HandleMerge,   SEC_GAMEMASTER, Console::No },
            { "twin",    HandleTwin,    SEC_GAMEMASTER, Console::No },
            { "shudder", HandleShudder, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_lord_cobrahn_rework()
{
    if (kBound)
    {
        RegisterDungeonReworkCreatureAI(boss_lord_cobrahn_rework, WailingCavernsRework::kInstanceScriptName);
        RegisterDungeonReworkCreatureAI(npc_wc_dream_serpent, WailingCavernsRework::kInstanceScriptName);
    }
    WailingCavernsTest::RegisterBoss("cobrahn", TestCommands());
}
