/*
 * mod-dungeon-bosses, Wailing Caverns D7: Lord Serpentis (3673), the beast master, and his Stable (Zephyra, Ripclaw,
 * Old Coil), the third Shared Dream lord, normal (level 20) and heroic (60). Build spec:
 * docs/dungeons/wailing-caverns-rework.md "## Lord Serpentis" (Build spec) and "## The Shared Dream"; handoff section
 * 3.5 D7 digest, rules 76-84, the kick table, 3.6, 3.8 (the island), 3.9 row 7; s7 #8 A, #12 A, #23 A, #28 A, #29 A,
 * #30 (e) A; s10. Replaces SmartAI 3673 rows 0-4 (the S0 rev drops them: Lightning Bolt 9532, Druid's Slumber 8040 and
 * Healing Touch 6778 became this slice's copies, the aggro line is said here from his stock group 1, the death's
 * instance data 3 = 3 is the rework instance's slot 5 DONE). His creature_text group 0 is the instance's (said at
 * Cobrahn's DONE). Bound by S0's apps/dbc-tools source/npcs/wailing_caverns/lord_serpentis.py binding; the numbers in
 * SerpentisLogic.h; the texts and the twins' spellclick rows in rev_lord_serpentis_wailing_caverns.sql.
 *
 * The rules (SerpentisLogic.h's header has the whole kit): the Stable (a pet at the pull, 70% and 40%; no melee; they
 * circle him), Kill Command (each awake pet's own shape on the named player), Druid's Slumber and Soothe the Beast (the
 * dreamer soothes a pet's twin: it sleeps 20 s; the stake makes the pets feral), Healing Touch (the kick), Lightning
 * Bolt, his 30 yd side; heroic: the raise with Kingsblood and King's Guard.
 *
 * The Shared Dream is KT-WC's kit through FangLordDream.h, wired as D1 Lady Anacondra's (STAGE-D1-REPORT "Lord wiring
 * notes"): one DungeonKit::DreamFight armed at the pull from LordDreamFight(me, LORD_SERPENTIS) with this fight's
 * callbacks added before Arm; every end path through the bundle, guarded by Armed() and an _ending flag; the Soothe is
 * a DungeonKit::ClickJobs job per twin (SootheJob, s10 #8 A), its completions queued and handled after its Update.
 *
 * The pets are npc_wc_serpentis_pet (one AI, three entries): passive, never melee, never evade; a heroic pet holds its
 * lethal hit as a body (DungeonKit::HeldBody) so he can raise it. The twins (301793-301795) are friendly phase 2
 * look-alikes with no script: the click targets.
 *
 * Every firing logs one INFO line "wailing-caverns-build serpentis <mechanic> hp=<pct> t=<s> ..."; `.dbtest wailing
 * serpentis <mechanic>` fires one (kc, slumber, heal, bolt, call, feral, fall) and `state` prints the clocks and pets.
 *
 * Mirrored code: none from another core. The dream wiring follows D1 (this repository's
 * boss_lady_anacondra_rework.cpp).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBodies.h"
#include "DungeonKitFields.h"
#include "FangLordDream.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SerpentisLogic.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WailingCavernsKit.h"
#include "WailingCavernsRework.h"
#include "WailingCavernsTestCommand.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace Acore::ChatCommands;
using namespace WailingCavernsRework;
using namespace WailingCavernsSerpentis;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "serpentis";

    // Registered once bound: S0's lord_serpentis.py binds 3673 to boss_lord_serpentis_rework; this WP's DT rows declare
    // the slice, the pets and the twins in the same change.
    bool constexpr kBound = true;

    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    float constexpr kFloorProbeYd = 4.f;
    uint32 constexpr kPetCorpseMs = 60000;          // a dead pet's corpse (normal; his death) stays this long

    enum SerpentisActions : int32
    {
        ACTION_TEST_KILL_COMMAND = 1,
        ACTION_TEST_SLUMBER,
        ACTION_TEST_HEAL,
        ACTION_TEST_BOLT,
        ACTION_TEST_CALL,
        ACTION_TEST_FERAL,
        ACTION_TEST_FALL,
    };

    enum SerpentisData : uint32
    {
        DATA_TEST_ENGAGED = 1,
        DATA_TEST_FERAL,
        DATA_TEST_SOOTHES,
        DATA_TEST_KICKS,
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

    // Sets `spellId`'s stacks on `target` to `want` (0 removes it); rule 25: called again every poll.
    void SetStacks(Unit* target, uint32 spellId, uint32 want)
    {
        if (!target)
            return;
        uint32 const have = DungeonKit::Stacks(target, spellId);
        if (have != want)
            DungeonKit::AddStacks(target, spellId, int32(want) - int32(have), nullptr, 0);
    }
}

// ====================================================================================================================
// A pet of the Stable (Zephyra 301790, Ripclaw 301791, Old Coil 301792): passive, no melee, never evades on its own;
// Serpentis moves it (circling him, the pounce) and owns every rule. Heroic: its lethal hit leaves it lying still (a
// held body) until he raises it; normal: a real death.
// ====================================================================================================================
struct npc_wc_serpentis_pet : public ScriptedAI
{
    explicit npc_wc_serpentis_pet(Creature* creature) : ScriptedAI(creature), _body(BodySpec(creature)) { }

    static DungeonKit::HeldBodySpec BodySpec(Creature* creature)
    {
        DungeonKit::HeldBodySpec spec;
        spec.holds = DungeonKit::IsHeroicMap(creature) ? Tune::kHeroicHolds : 0;   // heroic: raised, no cap
        spec.look = true;
        spec.root = true;
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        return spec;
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }      // his evade despawns it

    void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        _body.Intercept(me, damage);
    }

    void UpdateAI(uint32 diff) override
    {
        WailingCavernsRework::NoAssist(me);     // rule 29: every boss add, every tick
        _body.Update(me, diff);
    }

    bool Fallen() const { return _body.Fallen(); }
    uint32 Falls() const { return _body.Falls(); }
    bool Raise() { return _body.Revive(me, 100.f); }
    bool DieWithHim() { return _body.Finish(me); }

private:
    DungeonKit::HeldBody _body;
};

namespace
{
    npc_wc_serpentis_pet* PetAI(Creature* pet)
    {
        return pet && pet->IsAIEnabled ? dynamic_cast<npc_wc_serpentis_pet*>(pet->AI()) : nullptr;
    }
}

struct boss_lord_serpentis_rework : public BossAI
{
    explicit boss_lord_serpentis_rework(Creature* creature)
        : BossAI(creature, BOSS_SERPENTIS), _arena(LeashArena(), Options()), _bounds(FloorBounds(BOSS_SERPENTIS))
    {
    }

    static DungeonKit::ArenaGuardOptions Options()
    {
        DungeonKit::ArenaGuardOptions o = LeashOptions(kKey);
        o.noTargetInsideArena = SerpentisArena();   // the evade: nobody in his half 10 s; he holds at the 30 yd edge
        o.noTargetInsideZoneName = "half";
        return o;
    }

    void Reset() override
    {
        // Before _Reset: the Fragment reports, every dreamer wakes (rule 77). Only once armed: the bundle's release
        // sweeps every dream aura on the map, and a spawn's Reset must never wake another fight's dreamers (D1).
        _ending = true;
        if (_dream.Armed())
            _dream.Reset(me);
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

        Cleanup("pull");    // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _now = 0;

        Talk(SAY_AGGRO);    // stock group 1 (group 0 is the instance's)
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_SERPENTIS;
        Mechanic::BeginEncounter(me, options);

        // The dream (rule 77): KT-WC's bundle from FangLordDream.h, with this fight's job wired in before Arm.
        DreamPlanNow const plan = DreamPlanFor(me, LORD_SERPENTIS);
        _portalPlaces = plan.places;
        _slumberEveryMs = plan.everyMs;
        _slumberAt = plan.firstMs > Tune::kSlumberCastMs ? plan.firstMs - Tune::kSlumberCastMs : 0;
        DungeonKit::DreamFightSpec spec = LordDreamFight(me, LORD_SERPENTIS);
        spec.portal.tag = TAG_PORTAL;
        spec.dream.onEnter = [this](Player* dreamer) { OnDreamerEntered(dreamer); };    // every entry (D3 note 4)
        spec.portal.onClosed = [this](uint32 taken) { OnPortalClosed(taken); };
        spec.dream.onWake = [this](Player* player, ObjectGuid guid, DungeonKit::DreamWake why)
        {
            OnDreamerWoke(player, guid, why);
        };
        _dream.Arm(me, std::move(spec));

        _kcAt = Tune::kKillCommandFirstMs;
        _healAt = Tune::kHealFirstMs;
        _boltAt = Tune::kBoltFirstMs;
        Describe();
        _arena.Engage(me);
        CallDuePets();      // Zephyra at the pull (LS1)
        LogLs("engage", Acore::StringFormat("heroic={} who={} places={} first-portal={}ms dream={}ms fragment={}",
            _heroic ? 1 : 0, who ? who->GetName() : "-", plan.places, plan.firstMs, plan.dreamLimitMs,
            plan.fragment ? 1 : 0));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_dream.HoldsEvade(me, why))
            return;     // s10 #9 A, rule 77: a living group member dreams; he holds
        LogLs("evade", Acore::StringFormat("reason={} kcs={} soothes={} kicks={} raises={}", uint32(why), _kcs,
            _sootheCount, _kicks, _raises));
        _ending = true;
        if (_dream.Armed())
            _dream.Evaded(me);  // portal shut, Fragment stood down, every dreamer woken
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        Talk(SAY_DEATH);
        LogLs("death", Acore::StringFormat("killer={} kcs={} soothes={} heals={} kicks={} portals={} dreamers={} "
            "raises={} feral={}", killer ? killer->GetName() : "-", _kcs, _sootheCount, _healsLanded, _kicks, _portals,
            _dreamersTotal, _raises, _feralTotal));
        _ending = true;
        if (_dream.Armed())
            _dream.OwnerDied(me);   // the Fragment is lost with its lord (rule 79); the instance marks it at DONE
        PetsDieWithHim();           // s7 #30 (e) A
        Cleanup("death");
        BossAI::JustDied(killer);
    }

    // Kit units (the pets, the twins, the Fragment) are tracked and kept passive: no zone in combat from BossAI
    // (KT-WC's note); the pets are put in combat by CallPet.
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
        summon->SetReactState(REACT_PASSIVE);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        _dream.OnSummonDied(me, summon);    // the Fragment killed: reported (rule 79)
        if (std::optional<PetKind> const kind = PetOfEntry(summon->GetEntry()))
            PetDied(*kind, summon);
        BossAI::SummonedCreatureDies(summon, killer);
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_KILL_COMMAND:
                _kcAt = _now;
                break;
            case ACTION_TEST_SLUMBER:
                _slumberAt = _now;
                break;
            case ACTION_TEST_HEAL:
                _healAt = _now;
                break;
            case ACTION_TEST_BOLT:
                _boltAt = _now;
                break;
            case ACTION_TEST_CALL:
                for (PetInfo const& p : kPets)
                    if (!(_calledMask & (1u << uint32(p.kind))))
                    {
                        CallPet(p.kind, "test");
                        break;
                    }
                break;
            case ACTION_TEST_FERAL:
                Feral(1, "test");
                break;
            case ACTION_TEST_FALL:
            {
                PetStates const states = States();
                if (std::optional<std::size_t> const i = KillPick(false, states))
                    if (Creature* pet = PetCreature(PetKind(*i)))
                        Unit::DealDamage(me, pet, pet->GetHealth(), nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NORMAL,
                            nullptr, false, true);
                break;
            }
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
            case DATA_TEST_FERAL:
                return _feralCharges;
            case DATA_TEST_SOOTHES:
                return _sootheCount;
            case DATA_TEST_KICKS:
                return _kicks;
            default:
                return 0;
        }
    }

    // `.dbtest wailing serpentis state`.
    std::string DescribeState()
    {
        std::string pets;
        PetStates const states = States();
        for (PetInfo const& p : kPets)
        {
            PetState const& s = states[std::size_t(p.kind)];
            PetRec const& r = _pets[std::size_t(p.kind)];
            pets += Acore::StringFormat(" {}({} hp={:.0f} kb={}{}{}{})", p.key, !r.called ? "uncalled" : r.gone ? "dead"
                : !s.up ? "lying" : s.asleep ? "asleep" : "awake", s.healthPct, s.kingsblood,
                r.raiseAt != kNever ? Acore::StringFormat(" raise-in={}", Until(r.raiseAt, _now)) : std::string(),
                r.jobId ? " job" : "", r.twin.IsEmpty() ? "" : " twin");
        }
        return Acore::StringFormat("engaged={} heroic={} t={}s | kc in {} slumber in {} heal in {} bolt in {} | bar={} "
            "| feral={} guard={} | pets:{} | dreamers={} portal={} jobs={} | kcs={} soothes={} heals={} kicks={} "
            "portals={} raises={}", _engaged ? 1 : 0, _heroic ? 1 : 0, _now / 1000, Until(_kcAt, _now),
            Until(_slumberAt, _now), Until(_healAt, _now), Until(_boltAt, _now), BarName(_bar.bar), _feralCharges,
            DungeonKit::Stacks(me, SPELL_KINGS_GUARD), pets, _dream.World().Count(),
            _dream.Portal().IsOpen() ? "open" : "shut", _soothe.Count(), _kcs, _sootheCount, _healsLanded, _kicks,
            _portals, _raises);
    }

    void UpdateAI(uint32 diff) override
    {
        WailingCavernsRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        bool const fighting = UpdateVictim();
        if (!fighting && !_dream.Holding(me))
            return;
        if (!_engaged)
            return;
        if (fighting && !_arena.Update(me, diff))
            return;     // off his side, or nobody in his half for 10 s: evading (the release wakes everyone)

        // The dream, the soothes, the pets and the landings move every tick, cast or not; while he holds (every living
        // player dreams) only these run (rule 77: the dream-side beats).
        _now += diff;
        _dream.Update(me, diff);
        _soothe.Update(me, diff);
        FlushSoothes();
        UpdatePets(diff);
        UpdateLandings();
        CloseDreamIfOver();
        if (!fighting)
            return;

        CallDuePets();
        if (_now >= _kcAt)
            KillCommand("timer");

        CheckBar();     // R-1-S M1: a bar that ended with no hook is cleared before the gate
        if (me->HasUnitState(UNIT_STATE_CASTING) || _bar.bar != Bar::None)
            return;
        switch (NextBar(_now >= _slumberAt, _now >= _healAt, _now >= _boltAt))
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
        if (!me->HasUnitState(UNIT_STATE_CASTING))
            DoMeleeAttackIfReady();     // the Build spec: his steady bolt between other casts, melee between bolts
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
                HealLanded(target);
                break;
            case Bar::Bolt:
                BoltLanded(target);
                break;
            default:
                break;
        }
    }

    // Healing Touch kicked is the reward (rule 81); the other bars cannot be interrupted, and if one fails anyway (a
    // death, a charm) it is tried again in a second.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell || !_engaged || _bar.bar == Bar::None || spell->Id != _bar.spell || !me->IsAlive())
            return;     // a death interrupts the bar before JustDied: no kick counted on the corpse
        if (_bar.bar == Bar::Heal)
        {
            ++_kicks;
            LogLs("heal-kicked", Acore::StringFormat("kicks={}", _kicks));
        }
        else
        {
            LogLs("bar-failed", Acore::StringFormat("bar={}", BarName(_bar.bar)));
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

    struct PetRec
    {
        ObjectGuid guid;
        ObjectGuid twin;
        bool called = false;
        bool gone = false;          // dead for good (normal; his death)
        bool fallen = false;        // heroic: lying still
        uint32 callOrder = 0;
        uint32 raiseAt = kNever;
        uint32 kingsblood = 0;
        uint32 jobId = 0;           // its twin's Soothe job while the dream is live
        uint32 holdUntil = 0;       // not re-sent to circle him before this (a Kill Command's turn, the pounce)
        bool sleepSeen = false;     // the sleep's start has been handled (stopped, the emote)
    };

    struct Landing
    {
        PetKind kind = PetKind::Zephyra;
        ObjectGuid pet;
        Position spot;
        uint32 landAt = 0;
    };

    struct Soothe
    {
        ObjectGuid taker;
        ObjectGuid twin;
    };

    void LogLs(char const* mechanic, std::string const& detail = {}) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("hp={} t={}{}{}",
            uint32(me->GetHealthPct()), _now / 1000, detail.empty() ? "" : " ", detail));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The pets
    // ----------------------------------------------------------------------------------------------------------------
    Creature* PetCreature(PetKind kind) const
    {
        PetRec const& r = _pets[std::size_t(kind)];
        return r.guid.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, r.guid);
    }

    Creature* TwinCreature(PetKind kind) const
    {
        PetRec const& r = _pets[std::size_t(kind)];
        return r.twin.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, r.twin);
    }

    PetStates States() const
    {
        PetStates out{};
        for (PetInfo const& p : kPets)
        {
            PetRec const& r = _pets[std::size_t(p.kind)];
            PetState& s = out[std::size_t(p.kind)];
            s.callOrder = r.callOrder;
            s.kingsblood = r.kingsblood;
            Creature* pet = r.called && !r.gone ? PetCreature(p.kind) : nullptr;
            if (!pet || !pet->IsAlive())
                continue;
            s.out = true;
            s.up = !r.fallen;
            s.asleep = s.up && pet->HasAura(SPELL_SOOTHED);
            s.healthPct = pet->GetHealthPct();
        }
        return out;
    }

    bool AnyPetUp() const
    {
        PetStates const s = States();
        return std::any_of(s.begin(), s.end(), [](PetState const& p) { return p.up; });
    }

    void CallDuePets()
    {
        uint32 const due = PetsToCall(me->GetHealthPct(), _calledMask);
        for (PetInfo const& p : kPets)
            if (due & (1u << uint32(p.kind)))
                CallPet(p.kind, "health");
    }

    // LS1: a pet joins (a living one stays out when the next is called, s7 #30 (e) A).
    void CallPet(PetKind kind, char const* why)
    {
        PetInfo const& info = PetInfoOf(kind);
        PetRec& r = _pets[std::size_t(kind)];
        _calledMask |= 1u << uint32(kind);
        r = PetRec{};
        r.called = true;
        r.callOrder = ++_callSerial;
        Position const at = me->GetNearPosition(3.f, info.followAngle);
        TempSummon* pet = me->SummonCreature(info.entry, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, kPetCorpseMs);
        if (!pet)
        {
            r.gone = true;
            LogLs("pet-call-failed", Acore::StringFormat("pet={}", info.key));
            return;
        }
        r.guid = pet->GetGUID();
        uint32 const health = Health::kSerpentisPet(_heroic);
        if (pet->GetMaxHealth() != health)
        {
            // The template's (normal) or WP-H's heroic copy should already carry it: logged so the playtest sees it.
            LogLs("pet-health-override", Acore::StringFormat("pet={} template={} want={} level={}", info.key,
                pet->GetMaxHealth(), health, pet->GetLevel()));
            pet->SetMaxHealth(health);
            pet->SetFullHealth();
        }
        pet->SetReactState(REACT_PASSIVE);
        DoZoneInCombat(pet);        // on the group's threat lists: the bots see it (the kill order)
        pet->GetMotionMaster()->MoveFollow(me, info.followYd, info.followAngle);
        if (Creature* twin = _dream.World().SummonDream(me, info.twinEntry, at, kPhaseDream))
        {
            r.twin = twin->GetGUID();
            twin->CastSpell(twin, SPELL_DREAM_SELF, true);
        }
        if (kind == PetKind::Ripclaw)
            Talk(SAY_CALL_RIPCLAW);
        else if (kind == PetKind::OldCoil)
            Talk(SAY_CALL_OLD_COIL);
        if (_dreamLive)
            OpenJob(kind);
        RefreshKillOrder(true);
        LogLs("pet-call", Acore::StringFormat("pet={} why={} order={} health={} twin={}", info.key, why, r.callOrder,
            pet->GetMaxHealth(), r.twin.IsEmpty() ? 0 : 1));
    }

    // Normal: a pet killed for good (its twin goes, its job closes).
    void PetDied(PetKind kind, Creature* pet)
    {
        PetRec& r = _pets[std::size_t(kind)];
        if (r.guid != pet->GetGUID() || r.gone)
            return;
        r.gone = true;
        r.raiseAt = kNever;
        CloseJob(kind);
        if (Creature* twin = TwinCreature(kind))
            twin->DespawnOrUnsummon();
        r.twin.Clear();
        if (_engaged && !_ending)
        {
            RefreshKillOrder(true);
            LogLs("pet-died", Acore::StringFormat("pet={} falls={}", PetInfoOf(kind).key,
                PetAI(pet) ? PetAI(pet)->Falls() : 0));
        }
    }

    // His death: every pet still standing or lying dies with him (s7 #30 (e) A); the corpses stay a minute.
    void PetsDieWithHim()
    {
        for (PetInfo const& p : kPets)
        {
            Creature* pet = PetCreature(p.kind);
            if (!pet || !pet->IsAlive())
                continue;
            if (npc_wc_serpentis_pet* ai = PetAI(pet))
                ai->DieWithHim();
            else
                Unit::Kill(me, pet);
            summons.Despawn(pet);   // out of the list: the corpse is not despawned with his summons
            LogLs("pet-dies-with-him", Acore::StringFormat("pet={}", p.key));
        }
    }

    // The pets' poll: the falls and the raises (heroic), the sleep's start, circling him, the stack looks, King's
    // Guard and the kill order (rule 25: every aura reasserted each poll).
    void UpdatePets(uint32 diff)
    {
        for (PetInfo const& p : kPets)
        {
            PetRec& r = _pets[std::size_t(p.kind)];
            if (!r.called || r.gone)
                continue;
            Creature* pet = PetCreature(p.kind);
            if (!pet || !pet->IsAlive())
                continue;
            npc_wc_serpentis_pet* ai = PetAI(pet);
            if (ai && ai->Fallen() && !r.fallen)
                PetFell(p.kind, pet);
            if (r.fallen && _now >= r.raiseAt)
                RaisePet(p.kind, pet);
        }

        _petPollMs += diff;
        if (_petPollMs < Tune::kPollMs)
            return;
        _petPollMs = 0;

        PetStates const states = States();
        for (PetInfo const& p : kPets)
        {
            PetRec& r = _pets[std::size_t(p.kind)];
            PetState const& s = states[std::size_t(p.kind)];
            Creature* pet = s.out ? PetCreature(p.kind) : nullptr;
            if (!pet)
                continue;
            SetStacks(pet, SPELL_KINGSBLOOD, _heroic ? std::min(r.kingsblood, Tune::kKingsbloodCeiling) : 0);
            SetStacks(pet, SPELL_FERAL, s.up ? std::min(_feralCharges, Tune::kFeralCeiling) : 0);
            if (!s.up)
                continue;
            if (s.asleep)
            {
                if (!r.sleepSeen)
                {
                    r.sleepSeen = true;
                    pet->GetMotionMaster()->Clear();
                    pet->GetMotionMaster()->MoveIdle();
                    pet->StopMoving();
                }
                continue;
            }
            r.sleepSeen = false;
            if (_now >= r.holdUntil && pet->GetMotionMaster()->GetCurrentMovementGeneratorType() != FOLLOW_MOTION_TYPE)
                pet->GetMotionMaster()->MoveFollow(me, PetInfoOf(p.kind).followYd, PetInfoOf(p.kind).followAngle);
        }
        uint32 const guard = KingsGuardStacks(_heroic, AwakeCount(states));
        if (guard != _guardShown)
        {
            LogLs("kings-guard", Acore::StringFormat("stacks={} taken={:.2f}", guard, KingsGuardTakenFactor(guard)));
            _guardShown = guard;
        }
        SetStacks(me, SPELL_KINGS_GUARD, guard);
        RefreshKillOrder(false);
    }

    // Heroic: the pet lies still; he raises it 20 s later.
    void PetFell(PetKind kind, Creature* pet)
    {
        PetRec& r = _pets[std::size_t(kind)];
        r.fallen = true;
        r.raiseAt = _now + Tune::kRaiseDelayMs;
        pet->RemoveAurasDueToSpell(SPELL_SOOTHED);
        CloseJob(kind);
        if (Creature* twin = TwinCreature(kind))
            twin->SetStandState(UNIT_STAND_STATE_DEAD);
        RefreshKillOrder(true);
        LogLs("pet-fall", Acore::StringFormat("pet={} kingsblood={} raise-in={}ms", PetInfoOf(kind).key, r.kingsblood,
            Tune::kRaiseDelayMs));
    }

    // Heroic "I can do anything!": full health, +1 Kingsblood (no cap), the stock yell.
    void RaisePet(PetKind kind, Creature* pet)
    {
        PetRec& r = _pets[std::size_t(kind)];
        npc_wc_serpentis_pet* ai = PetAI(pet);
        r.raiseAt = kNever;
        if (!ai || !ai->Raise())
        {
            LogLs("raise-refused", Acore::StringFormat("pet={}", PetInfoOf(kind).key));
            return;
        }
        r.fallen = false;
        if (r.kingsblood < Tune::kKingsbloodCeiling)
            ++r.kingsblood;
        else
            LogLs("kingsblood-ceiling", Acore::StringFormat("pet={} stacks={}", PetInfoOf(kind).key, r.kingsblood));
        ++_raises;
        pet->SetFullHealth();
        SetStacks(pet, SPELL_KINGSBLOOD, r.kingsblood);
        pet->CastSpell(pet, SPELL_RAISE_LOOK, true);
        if (Creature* twin = TwinCreature(kind))
            twin->SetStandState(UNIT_STAND_STATE_STAND);
        Talk(SAY_AGGRO);    // "I am the serpent king! I can do anything!" (the spec: the stock line)
        if (_dreamLive)
            OpenJob(kind);
        RefreshKillOrder(true);
        LogLs("raise", Acore::StringFormat("pet={} kingsblood={} hit={:.0f}% raises={}", PetInfoOf(kind).key,
            r.kingsblood, KillCommandPct(true, r.kingsblood), _raises));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LS2 Kill Command
    // ----------------------------------------------------------------------------------------------------------------

    // The awake players he may name: alive, in his fight, not dreaming, within 30 yd of his spawn (LS6).
    std::vector<Player*> Eligible() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (Counts(p) && !DungeonKit::IsDreaming(p) && p->IsInCombatWith(me)
                && InLeash(V(p->GetPosition()), p->GetPositionZ()))
                out.push_back(p);
        }
        return out;
    }

    void KillCommand(char const* why)
    {
        _kcAt = _now + Tune::kKillCommandEveryMs(_heroic);
        std::vector<Player*> const eligible = Eligible();
        bool const feral = _feralCharges > 0;
        uint32 const count = NamedCount(_heroic, feral, uint32(eligible.size()));
        if (!count)
        {
            LogLs("kill-command-none", "nobody awake within his 30 yd");
            return;
        }
        DungeonKit::PickRule rule = RandomPlayerRule();
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource(); p && std::find(eligible.begin(), eligible.end(), p) == eligible.end())
                rule.exclude.push_back(p->GetGUID().GetRawValue());
        std::vector<Player*> named = DungeonKit::PickPlayers(me, rule, count);
        named.erase(std::remove_if(named.begin(), named.end(), [&eligible](Player* p)
        {
            return std::find(eligible.begin(), eligible.end(), p) == eligible.end();
        }), named.end());
        if (named.empty())
        {
            LogLs("kill-command-none", "no pick");
            return;
        }
        if (feral)
            --_feralCharges;
        ++_kcs;
        Talk(EMOTE_KILL_COMMAND, named.front());
        me->HandleEmoteCommand(EMOTE_ONESHOT_POINT);
        for (Player* p : named)
            me->CastSpell(p, SPELL_KILL_COMMAND, true);     // the mark (triggered: it lands, the kick table)

        PetStates const states = States();
        uint32 shapes = 0;
        std::string answered;
        for (PetInfo const& info : kPets)
        {
            PetState const& s = states[std::size_t(info.kind)];
            Creature* pet = Awake(s) ? PetCreature(info.kind) : nullptr;
            if (!pet)
                continue;
            PetRec& r = _pets[std::size_t(info.kind)];
            r.holdUntil = _now + Tune::kKillCommandWarnMs + (info.kind == PetKind::Ripclaw ? Tune::kPounceReturnMs : 0);
            pet->GetMotionMaster()->Clear();
            pet->GetMotionMaster()->MoveIdle();
            pet->SetFacingToObject(named.front());
            float const pct = KillCommandPct(_heroic, s.kingsblood);
            for (Player* p : named)
                if (PetShapeAt(info, pet, p, pct))
                    ++shapes;
            answered += Acore::StringFormat(" {}={:.0f}%", info.key, pct);
        }
        std::string names;
        for (Player* p : named)
            names += " " + p->GetName();
        LogLs("kill-command", Acore::StringFormat("why={} named={}{} feral={} left={} shapes={} pets:{}", why,
            named.size(), names, feral ? 1 : 0, _feralCharges, shapes, answered.empty() ? " none" : answered));
        if (feral && !_feralCharges)
            LogLs("feral-over");
    }

    // One pet's answer to one named player: its shape on a 2 s warning (rule 78: awake only on normal, both worlds on
    // heroic, the spec's "the dream bites back"), then its look at the landing.
    bool PetShapeAt(PetInfo const& info, Creature* pet, Player* target, float pct)
    {
        Position const from = pet->GetPosition();
        Position const to = target->GetPosition();
        float const facing = DungeonKit::BearingTo(V(from), V(to));
        BossMechanics::ZoneSpec spec;
        switch (info.shape)
        {
            case PetShape::Cone:
                spec = BossMechanics::Shapes::Cone(BossMechanics::Anchor(Position(from.GetPositionX(),
                    from.GetPositionY(), from.GetPositionZ(), facing)), Tune::kConeDeg, Tune::kConeYd);
                break;
            case PetShape::Circle:
                spec = BossMechanics::Shapes::Circle(BossMechanics::Anchor(to), Tune::kPounceYd);
                break;
            case PetShape::Lane:
                spec = BossMechanics::Shapes::LineFacing(BossMechanics::Anchor(from), facing, Tune::kLaneYd,
                    Tune::kLaneWidthYd);
                break;
        }
        MechanicRef ref = Mechanic::Zone(me, spec, Ms(Tune::kKillCommandWarnMs));
        if (!ref.IsValid())
            return false;
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(info.hitSpell).Weakened().Within(_bounds)
            .Tag(info.tag);
        ApplyDreamSide(ref, _heroic ? DungeonKit::DreamSide::Both : DungeonKit::DreamSide::Awake);
        Landing l;
        l.kind = info.kind;
        l.pet = pet->GetGUID();
        l.spot = to;
        l.landAt = _now + Tune::kKillCommandWarnMs;
        _landings.push_back(l);
        return true;
    }

    // The pets' looks as their shapes land: Zephyra breathes, Ripclaw leaps to the spot (rule 80: inside his leash and
    // 3 yd off the west rim, else he pounces in place), Old Coil lunges.
    void UpdateLandings()
    {
        for (auto it = _landings.begin(); it != _landings.end();)
        {
            if (_now < it->landAt)
            {
                ++it;
                continue;
            }
            Landing const l = *it;
            it = _landings.erase(it);
            Creature* pet = ObjectAccessor::GetCreature(*me, l.pet);
            if (!pet || !pet->IsAlive() || _pets[std::size_t(l.kind)].fallen)
                continue;
            PetInfo const& info = PetInfoOf(l.kind);
            if (l.kind == PetKind::Ripclaw)
            {
                if (LandingOk(V(l.spot), l.spot.GetPositionZ()))
                    pet->GetMotionMaster()->MoveJump(l.spot, Tune::kPounceJumpSpeedXY, Tune::kPounceJumpSpeedZ);
                else
                    LogLs("pounce-in-place", Acore::StringFormat("spot=({:.1f}, {:.1f}) rule 80", l.spot.GetPositionX(),
                        l.spot.GetPositionY()));
            }
            else
                pet->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK1H);
            pet->CastSpell(pet, info.lookSpell, true);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LS3 the dream: the portal, the twins, the soothes, the stake
    // ----------------------------------------------------------------------------------------------------------------

    std::optional<float> FloorAt(Vec2 p, float refZ) const
    {
        float const h = me->GetMap()->GetHeight(kPhaseBoth, p.x, p.y, refZ + 3.f, true);
        if (h <= INVALID_HEIGHT || std::fabs(h - refZ) > kFloorProbeYd)
            return std::nullopt;
        if (!InLeash(p, h))
            return std::nullopt;
        return h;
    }

    // s7 #21 A: the plan's spot while he stands 10-20 yd from it, else the floor point 15 yd from him nearest it.
    Position PortalSpot() const
    {
        DreamPlanNow const plan = DreamPlanFor(me, LORD_SERPENTIS);
        Vec2 const him = V(me->GetPosition());
        if (PlanSpotFits(DungeonKit::Distance(him, V(plan.portal))))
            return plan.portal;
        for (Vec2 const& c : PortalRing(him, V(plan.portal)))
            if (std::optional<float> const z = FloorAt(c, me->GetPositionZ()))
                return Position(c.x, c.y, *z, std::atan2(him.y - c.y, him.x - c.x));
        LogLs("portal-spot-fallback", "no floor 15 yd round him: the plan's spot");
        return plan.portal;
    }

    void OpenPortal()
    {
        Position const at = PortalSpot();
        GameObject* portal = _dream.OpenPortal(me, at);
        ++_portals;
        _dreamLive = portal != nullptr;
        uint32 jobs = 0;
        if (_dreamLive)
        {
            // The twins prowl where their pets stand (position is real); a job on every pet standing.
            for (PetInfo const& p : kPets)
            {
                Creature* pet = PetCreature(p.kind);
                Creature* twin = TwinCreature(p.kind);
                if (pet && twin && pet->IsAlive() && !_pets[std::size_t(p.kind)].fallen)
                    twin->NearTeleportTo(pet->GetPositionX(), pet->GetPositionY(), pet->GetPositionZ(),
                        pet->GetOrientation());
                if (OpenJob(p.kind))
                    ++jobs;
            }
        }
        LogLs("portal", Acore::StringFormat("at=({:.1f}, {:.1f}, {:.1f}) places={} ok={} jobs={} fragment={}",
            at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), _portalPlaces, portal ? 1 : 0, jobs,
            _dream.Carried().IsUp() ? 1 : 0));
    }

    // The twin's Soothe job (s10 #8 A): humans click it for the kit's 2 s cast; the dreaming bots assigned to this pet
    // (SootheOrder) hold a 2 s Soak on it, drawn in the dream (drill row 7).
    bool OpenJob(PetKind kind)
    {
        PetRec& r = _pets[std::size_t(kind)];
        if (r.jobId && _soothe.IsOpen(r.jobId))
            return true;
        r.jobId = 0;
        Creature* pet = PetCreature(kind);
        Creature* twin = TwinCreature(kind);
        if (!pet || !pet->IsAlive() || !twin || r.gone || r.fallen)
            return false;
        DungeonKit::ClickJobSpec spec = SootheJob([this](Player* taker, Creature* twin)
        {
            _soothes.push_back({ taker ? taker->GetGUID() : ObjectGuid::Empty, twin ? twin->GetGUID()
                : ObjectGuid::Empty });
        });
        spec.tag = TAG_SOOTHE;
        spec.closeOnDone = true;
        spec.botCarriers = [this, kind](Creature* /*owner*/) { return BotsFor(kind); };
        r.jobId = _soothe.Open(me, twin, std::move(spec));
        if (!r.jobId)
            return false;
        _soothe.NameForBots(me, r.jobId);
        return true;
    }

    void CloseJob(PetKind kind)
    {
        PetRec& r = _pets[std::size_t(kind)];
        if (r.jobId && _soothe.IsOpen(r.jobId))
            _soothe.Close(me, r.jobId);
        r.jobId = 0;
    }

    // The dreaming bots (guid order) this pet's job is for: the k-th bot soothes SootheOrder's k-th open pet.
    std::vector<ObjectGuid> BotsFor(PetKind kind) const
    {
        std::vector<ObjectGuid> bots;
        for (ObjectGuid const& guid : _dream.World().Dreamers())
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid); p && IsBotPlayer(p))
                bots.push_back(guid);
        std::sort(bots.begin(), bots.end());
        PetStates const states = States();
        std::vector<std::size_t> order;
        for (std::size_t i : SootheOrder(_heroic, states))
            if (_pets[i].jobId && _soothe.IsOpen(_pets[i].jobId))
                order.push_back(i);
        std::vector<ObjectGuid> out;
        for (std::size_t k = 0; k < bots.size(); ++k)
            if (std::optional<std::size_t> const pet = SootherPet(order, k); pet && *pet == std::size_t(kind))
                out.push_back(bots[k]);
        return out;
    }

    // The soothes caught by the click jobs this tick (deferred out of ClickJobs::Update): the pet sleeps 20 s, the
    // dreamer wakes clean (the job).
    void FlushSoothes()
    {
        if (_soothes.empty())
            return;
        std::vector<Soothe> soothes;
        soothes.swap(_soothes);
        for (Soothe const& s : soothes)
        {
            Creature* twin = s.twin.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, s.twin);
            std::optional<PetKind> const kind = twin ? PetOfTwin(twin->GetEntry()) : std::nullopt;
            if (!kind)
                continue;
            PetRec& r = _pets[std::size_t(*kind)];
            r.jobId = 0;    // the kit closed it
            Creature* pet = PetCreature(*kind);
            if (pet && pet->IsAlive() && !r.fallen)
            {
                pet->CastSpell(pet, SPELL_SOOTHED, true);
                r.sleepSeen = false;
                if (npc_wc_serpentis_pet* ai = PetAI(pet))
                    ai->Talk(EMOTE_PET_SOOTHED);
                ++_sootheCount;
                ++_cycleSoothes;
            }
            Player* taker = s.taker.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, s.taker);
            LogLs("soothe", Acore::StringFormat("pet={} by={} bot={} soothes={}", PetInfoOf(*kind).key,
                taker ? taker->GetName() : "?", taker && IsBotPlayer(taker) ? 1 : 0, _sootheCount));
            if (taker)
                _dream.World().Wake(me, taker, DungeonKit::DreamWake::Job);
        }
        RefreshKillOrder(true);
    }

    // The dream is over (the portal shut, nobody dreaming): the jobs close.
    void CloseDreamIfOver()
    {
        if (!_dreamLive || _dream.Portal().IsOpen() || _dream.World().Count())
            return;
        _dreamLive = false;
        _soothe.Clear(me);
        for (PetRec& r : _pets)
            r.jobId = 0;
        LogLs("dream-over", Acore::StringFormat("soothes={}", _cycleSoothes));
        _cycleSoothes = 0;
    }

    // The world's onEnter: with no pet to soothe there is nothing to do (a clean wake).
    void OnDreamerEntered(Player* dreamer)
    {
        if (!dreamer)
            return;
        ++_dreamersTotal;
        bool const job = std::any_of(_pets.begin(), _pets.end(), [this](PetRec const& r)
        {
            return r.jobId && _soothe.IsOpen(r.jobId);
        });
        LogLs("dreamer", Acore::StringFormat("dreamer={} bot={} jobs={}", dreamer->GetName(),
            IsBotPlayer(dreamer) ? 1 : 0, _soothe.Count()));
        if (!job)
            _dream.World().Wake(me, dreamer, DungeonKit::DreamWake::Job);
    }

    // The world's onWake (after the kit's Fragment report): a dreamer who woke without a soothe is the stake.
    void OnDreamerWoke(Player* /*player*/, ObjectGuid guid, DungeonKit::DreamWake why)
    {
        bool const stake = _engaged && !_ending && StakeOnWake(why) && AnyPetUp();
        LogLs("dream-woke", Acore::StringFormat("dreamer={} why={} stake={}", guid.ToString(),
            DungeonKit::DreamWakeName(why), stake ? 1 : 0));
        if (stake)
            Feral(1, "dream-unfinished");
    }

    // The portal's onClosed: every place nobody took is a failure.
    void OnPortalClosed(uint32 taken)
    {
        uint32 const untaken = _portalPlaces > taken ? _portalPlaces - taken : 0;
        LogLs("portal-closed", Acore::StringFormat("taken={} places={}", taken, _portalPlaces));
        if (!_engaged || _ending || !untaken || !AnyPetUp())
            return;
        Feral(untaken, "portal-empty");
    }

    void Feral(uint32 failures, char const* why)
    {
        uint32 const before = _feralCharges;
        _feralCharges = FeralAfter(_heroic, _feralCharges, failures);
        _feralTotal += failures;
        if (!before && _feralCharges)
            Talk(EMOTE_FERAL);
        if (_heroic && _feralCharges == Tune::kFeralCeiling)
            LogLs("feral-ceiling", Acore::StringFormat("charges={}", _feralCharges));
        LogLs("feral", Acore::StringFormat("why={} failures={} charges={} named={}", why, failures, _feralCharges,
            _heroic ? "everyone" : "2"));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bars: Druid's Slumber, Healing Touch, Lightning Bolt
    // ----------------------------------------------------------------------------------------------------------------
    // R-1-S M1 / R-1-N M1: a bar can end with neither OnSpellCast nor OnSpellFailed (Spell::_cast re-runs CheckCast at
    // the bar's end and only finishes on a failure: the heal's pet died, the bolt's victim died, left line of sight or
    // entered the dream; Spell::update cancels when the target leaves the map). A bar with no cast of its spell
    // running is lost: cleared (no kick counted, no effect), Slumber retried in a second as OnSpellFailed does.
    void CheckBar()
    {
        if (_bar.bar == Bar::None || me->FindCurrentSpellBySpellId(_bar.spell))
            return;
        LogLs("bar-lost", Acore::StringFormat("bar={} (the cast ended without landing)", BarName(_bar.bar)));
        if (_bar.bar == Bar::Slumber)
            _slumberAt = _now + Tune::kBarRetryMs;
        _bar = BarState{};
    }

    // R-1-S n1: a kicked Healing Touch locks his Nature school (the heal and the bolt both): the bars wait it out in
    // silence, one line a lockout.
    bool SchoolLocked(Bar bar, uint32 spell)
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spell);
        if (!info || !me->GetSpellHistory()->IsSchoolLocked(info->GetSchoolMask()))
            return false;
        if (!_lockLogged)
            LogLs("bar-locked", Acore::StringFormat("bar={} (school locked by a kick; retried each second)",
                BarName(bar)));
        _lockLogged = true;
        return true;
    }

    bool StartBar(Bar bar, uint32 spell, Unit* target, int32 const* bp0 = nullptr)
    {
        if (SchoolLocked(bar, spell))
            return false;
        SpellCastResult const r = bp0 ? me->CastCustomSpell(target, spell, bp0, nullptr, nullptr, false)
            : me->CastSpell(target, spell, false);
        if (r != SPELL_CAST_OK)
        {
            LogLs("bar-refused", Acore::StringFormat("bar={} result={}", BarName(bar), uint32(r)));
            return false;
        }
        _bar.bar = bar;
        _bar.spell = spell;
        _bar.target = target ? target->GetGUID() : ObjectGuid::Empty;
        _lockLogged = false;
        return true;
    }

    void TrySlumber()
    {
        _slumberAt = _now + _slumberEveryMs;
        Talk(EMOTE_SLUMBER);
        if (!StartBar(Bar::Slumber, SPELL_DRUIDS_SLUMBER, me))
            _slumberAt = _now + Tune::kBarRetryMs;
        else
            LogLs("slumber", Acore::StringFormat("next={}ms", _slumberEveryMs));
    }

    // LS4: his most wounded pet standing, else himself.
    void TryHeal()
    {
        _healAt = _now + Tune::kHealEveryMs;
        std::optional<std::size_t> const pick = HealTarget(States());
        Unit* target = pick ? static_cast<Unit*>(PetCreature(PetKind(*pick))) : nullptr;
        if (!target)
            target = me;
        int32 const bp = int32(HealAmount(_heroic, target->GetMaxHealth()));
        if (StartBar(Bar::Heal, SPELL_HEALING_TOUCH, target, &bp))
        {
            Mechanic::NoteNextCastIn(me, SPELL_HEALING_TOUCH, Ms(Tune::kHealEveryMs));
            LogLs("heal-cast", Acore::StringFormat("target={} amount={}", target == me ? "himself"
                : PetInfoOf(PetKind(*pick)).key, bp));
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

    // A heal that landed (missed by the group): heroic also wakes every sleeping pet.
    void HealLanded(ObjectGuid target)
    {
        ++_healsLanded;
        uint32 woke = 0;
        if (_heroic)
            for (PetInfo const& p : kPets)
                if (Creature* pet = PetCreature(p.kind); pet && pet->IsAlive() && pet->HasAura(SPELL_SOOTHED))
                {
                    pet->RemoveAurasDueToSpell(SPELL_SOOTHED);
                    ++woke;
                }
        if (woke)
            RefreshKillOrder(true);
        LogLs("heal", Acore::StringFormat("target={} pct={:.0f} woke={} heals={}", target == me->GetGUID() ? "himself"
            : target.ToString(), Tune::kHealPct(_heroic), woke, _healsLanded));
    }

    void BoltLanded(ObjectGuid targetGuid)
    {
        Player* target = targetGuid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, targetGuid);
        if (!Counts(target) || DungeonKit::IsDreaming(target))
            return;     // it crossed during the bar: RegistryHit cannot reach a dreamer (D3 note 2, rule 78)
        DungeonKit::RegistryHitSpec spec;
        spec.pct = Tune::kBoltPct(_heroic);
        spec.tankPct = Tune::kBoltPct(_heroic);
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_LIGHTNING_BOLT_HIT;
        spec.weakened = false;
        spec.tag = TAG_BOLT;
        DungeonKit::RegistryHit(me, GuidSet{ target->GetGUID() }, spec);
        LogLs("bolt", Acore::StringFormat("target={} pct={:.0f}", target->GetName(), spec.pct));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bots and the cleanup
    // ----------------------------------------------------------------------------------------------------------------
    void Describe()
    {
        BossMechanics::Descriptor d;
        // s7 #28 A: Healing Touch is the kick (normal a reward, heroic expected); the bolt and the portal bar cannot
        // be interrupted (do not spend a kick on them).
        d.interrupts.emplace_back(uint32(NPC_SERPENTIS), uint32(SPELL_HEALING_TOUCH), Tune::kHealKickPriority,
            Ms(Tune::kHealEveryMs));
        d.interrupts.emplace_back(uint32(NPC_SERPENTIS), uint32(SPELL_DRUIDS_SLUMBER), uint8(0));
        d.interrupts.emplace_back(uint32(NPC_SERPENTIS), uint32(SPELL_LIGHTNING_BOLT), uint8(0));
        _dream.Describe(d);     // s10 #12 A: the bots never attack the Fragment of Nightmare
        // The twins are friendly look-alikes: never a target.
        for (PetInfo const& p : kPets)
            d.ignores.emplace_back(p.twinEntry);
        Mechanic::Describe(me, std::move(d));
        _killPick.Clear();
    }

    // The bots' kill order (Build spec "Bots"): one pet by guid above him, re-issued when the pick changes (F39).
    void RefreshKillOrder(bool force)
    {
        std::optional<std::size_t> const pick = KillPick(_heroic, States());
        ObjectGuid const guid = pick ? _pets[*pick].guid : ObjectGuid::Empty;
        if (!force && guid == _killPick)
            return;
        bool const changed = guid != _killPick;
        _killPick = guid;
        uint64 const raw = guid.GetRawValue();
        Mechanic::EditDescriptor(me, [raw](BossMechanics::Descriptor& d)
        {
            d.targets.clear();
            if (raw)
                d.targets.push_back(BossMechanics::TargetEntry::ForUnit(raw, 1));
        });
        if (changed)
            LogLs("kill-order", Acore::StringFormat("pick={}", pick ? PetInfoOf(PetKind(*pick)).key : "serpentis"));
    }

    // RB-1: everything of the pull in one place: the bar, the landings, the jobs and soothes, the pets and their twins,
    // King's Guard, the clocks and counters, the leash. The dream bundle's end paths run before this.
    void Cleanup(char const* why)
    {
        bool const casting = _bar.bar != Bar::None;
        _bar = BarState{};
        if (casting && me->IsAlive())
            me->InterruptNonMeleeSpells(false);
        _landings.clear();
        _soothe.Clear(me);
        _soothes.clear();
        for (PetInfo const& p : kPets)
        {
            if (Creature* twin = TwinCreature(p.kind))
                twin->DespawnOrUnsummon();
            Creature* pet = PetCreature(p.kind);
            if (pet && pet->IsAlive() && std::string_view(why) != "death")
                pet->DespawnOrUnsummon();
        }
        _pets = {};
        if (me->HasAura(SPELL_KINGS_GUARD))
            me->RemoveAurasDueToSpell(SPELL_KINGS_GUARD);
        if (_engaged)
            LogLs("cleanup", Acore::StringFormat("why={}", why));
        _engaged = false;
        _dreamLive = false;
        _now = 0;
        _kcAt = _slumberAt = _healAt = _boltAt = kNever;
        _petPollMs = 0;
        _calledMask = 0;
        _callSerial = 0;
        _feralCharges = 0;
        _guardShown = 0;
        _killPick.Clear();
        _kcs = _sootheCount = _cycleSoothes = _healsLanded = _kicks = _portals = _dreamersTotal = _raises = 0;
        _lockLogged = false;
        _feralTotal = 0;
        _arena.Reset();
        _ending = false;
    }

    DungeonKit::ArenaGuard _arena;
    BossMechanics::SpotBounds _bounds;
    DungeonKit::DreamFight _dream;
    DungeonKit::ClickJobs _soothe;
    std::array<PetRec, kPetCount> _pets{};
    std::vector<Landing> _landings;
    std::vector<Soothe> _soothes;
    BarState _bar;
    ObjectGuid _killPick;
    uint32 _now = 0;
    uint32 _kcAt = kNever;
    uint32 _slumberAt = kNever;
    uint32 _healAt = kNever;
    uint32 _boltAt = kNever;
    uint32 _slumberEveryMs = 30000;
    uint32 _portalPlaces = 1;
    uint32 _petPollMs = 0;
    uint32 _calledMask = 0;
    uint32 _callSerial = 0;
    uint32 _feralCharges = 0;
    uint32 _feralTotal = 0;
    uint32 _guardShown = 0;
    uint32 _kcs = 0;
    uint32 _sootheCount = 0;
    uint32 _cycleSoothes = 0;
    uint32 _healsLanded = 0;
    uint32 _kicks = 0;
    uint32 _portals = 0;
    uint32 _dreamersTotal = 0;
    uint32 _raises = 0;
    bool _dreamLive = false;            // a portal opened and its dream is not over (the jobs are open)
    bool _ending = false;               // an end path (reset, evade, death) is releasing the dream
    bool _heroic = false;
    bool _engaged = false;
    bool _lockLogged = false;           // R-1-S n1: one bar-locked line a lockout
};

namespace
{
    boss_lord_serpentis_rework* SerpentisAI(ChatHandler* handler)
    {
        Creature* boss = WailingCavernsTest::FindBoss(handler, NPC_SERPENTIS);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_lord_serpentis_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Lord Serpentis does not run boss_lord_serpentis_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_lord_serpentis_rework* ai = SerpentisAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Lord Serpentis is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("serpentis {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return WailingCavernsTest::ShowBossInfo(handler, NPC_SERPENTIS, BOSS_SERPENTIS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_lord_serpentis_rework* ai = SerpentisAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("serpentis: {}", ai->DescribeState());
        return true;
    }

    bool HandleKillCommand(ChatHandler* handler) { return Fire(handler, ACTION_TEST_KILL_COMMAND, "kc"); }
    bool HandleSlumber(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SLUMBER, "slumber"); }
    bool HandleHeal(ChatHandler* handler) { return Fire(handler, ACTION_TEST_HEAL, "heal"); }
    bool HandleBolt(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BOLT, "bolt"); }
    bool HandleCall(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CALL, "call"); }
    bool HandleFeral(ChatHandler* handler) { return Fire(handler, ACTION_TEST_FERAL, "feral"); }
    bool HandleFall(ChatHandler* handler) { return Fire(handler, ACTION_TEST_FALL, "fall"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,        SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,       SEC_GAMEMASTER, Console::No },
            { "kc",      HandleKillCommand, SEC_GAMEMASTER, Console::No },
            { "slumber", HandleSlumber,     SEC_GAMEMASTER, Console::No },
            { "heal",    HandleHeal,        SEC_GAMEMASTER, Console::No },
            { "bolt",    HandleBolt,        SEC_GAMEMASTER, Console::No },
            { "call",    HandleCall,        SEC_GAMEMASTER, Console::No },
            { "feral",   HandleFeral,       SEC_GAMEMASTER, Console::No },
            { "fall",    HandleFall,        SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_lord_serpentis_rework()
{
    if (kBound)
    {
        RegisterDungeonReworkCreatureAI(boss_lord_serpentis_rework, WailingCavernsRework::kInstanceScriptName);
        RegisterDungeonReworkCreatureAI(npc_wc_serpentis_pet, WailingCavernsRework::kInstanceScriptName);
    }
    WailingCavernsTest::RegisterBoss("serpentis", TestCommands());
}
