/*
 * mod-dungeon-bosses, Stormwind Stockade D6: Bazil Thredd (1716), "This Prison Is Ours, with Smoke and Knives" (ruling
 * 29). Build spec docs/dungeons/stormwind-stockade-rework.md "Bazil Thredd" (SP 1390-1778, Build spec 1675), handoff
 * section 3.5 D6 digest, 3.6, 3.8, section 7 and section 10 (#20: he runs out through his door at the pull and fights
 * in Hamhock's hall on every difficulty). Bound by apps/dbc-tools source/npcs/stormwind_stockade/bazil_thredd.py
 * (SmartAI off; the S0 rev drops his stock rows 0-3: Dual Wield, line 0, Smoke Bomb 7964, Battle Shout 9128, all
 * replaced here; 7964 and 9128 are never cast or edited). He is summoned by the instance at Hamhock's DONE with his
 * Insurgent and Convict (ruling 46, s7 #11 A). Pure rules: BazilLogic.h. The hard mode's hooks: BazilFight.h (this file
 * implements its registry and the fight the package sees).
 *
 *   The pull     the verdict to DATA_HARD_MODE_VERDICT at EVERY pull (RB-24: kVerdictArmed only with D6H's package
 *                built, then 375,000 health), the stock aggro line, then the run out: passive, he runs 34.3 yd out of
 *                his chamber through his door to the hall's center (about 4.3 s), then fights there; his leash is the
 *                hall (StockadeRework::BazilArena, an area, not a radius: dragged into his chamber or out of a hall
 *                door he resets at full health, rule 47)
 *   BT1 Rally    10 s, then every 25 s, and once at 50% (the Last Rally): a 1.5 s shout (yell line 9 / 13), every
 *                living rioter gains Riled (+25% damage done, cap 3 / no cap), then a wave through his door (normal 6,
 *                heroic 6 + 1 per earlier Rally) less one per three rescued guards: those are stopped at the door by
 *                the roster (each runs to a rescued guard, duels him 4 s, swings only, and falls; never in the fight;
 *                PT1 ruling A, the guard yells "Hold the door!" once per Rally); ordinary threat, the tank first
 *                (rule 19); kill order above him
 *   BT2 Smoke    8 s, then every 15 s: a 1.5 s palm (emote 10), then a 5 yd cloud at his feet (a persistent registry
 *                zone on a cloud stalker, 25 s / until a Flurry clears it), a burst to everyone (8% / 15% Nature), a
 *                choke tick inside (10% / 20% every 2 s), players inside miss half (Choking), he takes 75% less inside
 *                (Shrouded); the bots' tank drag-out rule keeps him out
 *   BT3 Dash     normal below 50%, heroic from the pull, every 15 s halfway between bombs: he dashes into the nearest
 *                cloud and chases his victim out again
 *   BT4 Marks    20 s, then every 20 s: he vanishes (emote 11), 1 / 1 + 1 per earlier cast marks (tank included,
 *                unmarked first, RB-70), a 4 yd circle on each spot struck in turn 2 s, then 1.5 s apart: 40% / 60%
 *                Physical + Weakened; he steps out behind the spot (rule 44, on the hall's floor) when not busy; a
 *                marked player in smoke gets no circle and no time; heroic marks past the players are dropped, the
 *                hard mode's fall on guards (HM9, the package's choice)
 *   BT5 Ambush   heroic: a rioter that reaches a cloud vanishes, marks a player (2 s, 4 yd, 60% Physical, no
 *                Weakened: s7 #28 A) and steps out behind the spot
 *   BT6 Flurry   normal below 50% every 12 s, heroic from 12 s every 12 s: a 1.5 s wind-up (emote 12), then 3 s of
 *                blades: an 8 yd 90 degree TankExempt frontal (s7 #24 A; BM-S's protect list turns only TankExempt
 *                sources), 10% / 15% every 0.5 s to anyone in it, the same on his victim by script (rule 17); heroic:
 *                every cloud the cone touches is blown away
 *   BT7          stock melee, dual wield (674 kept, cast out of combat)
 *
 * Every timer runs on the AI's own clock from the pull; his casts never overlap (a DungeonKit::CastQueue). Every firing
 * logs one INFO line "stockade-build bazil <mechanic> ... hp=<pct> t=<s>" (LS P15).
 */

#include "ArenaGuard.h"
#include "BazilFight.h"
#include "BazilLogic.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureTextMgr.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitFlow.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StockadeKit.h"
#include "StockadeRework.h"
#include "StockadeTestCommand.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace StockadeRework;
using namespace StockadeBazil;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::Vec2;

namespace
{
    char constexpr kKey[] = "bazil";

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    Vec2 XY(WorldObject const* o)
    {
        return DungeonKit::PlaneOf(o);
    }

    Vec2 XY(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    bool Counts(Player const* p)
    {
        return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster();
    }

    enum BazilCasts : uint32
    {
        CAST_RALLY = 1,
        CAST_LAST_RALLY,
        CAST_SMOKE,
        CAST_FLURRY,
        CAST_DASH,
    };

    // Plain stalkers: never joined to the fight (BossAI::JustSummoned would zone them into combat).
    bool IsProp(uint32 entry)
    {
        return entry == NPC_CLOUD_STALKER || entry == NPC_FIRE_STALKER || entry == NPC_ROOM_SMOKE_STALKER
            || entry == NPC_LANTERN_STALKER || entry == NPC_CHAIN_ANCHOR;
    }

    // Create health is the base the engine rebuilds max health from (the Gnomeregan, Uldaman and Deadmines hard
    // modes' way).
    void SetCreatureHealth(Creature* creature, uint32 health)
    {
        if (!creature || !health || !creature->IsAlive())
            return;
        creature->SetCreateHealth(health);
        creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
        creature->UpdateMaxHealth();
        creature->SetHealth(creature->GetMaxHealth());
    }

    // An aura of `caster` on `target` kept up (refreshed, or applied), for `ms` when given (the mark's clock).
    void KeepAura(Unit* caster, Unit* target, uint32 spellId, int32 ms = 0)
    {
        if (!caster || !target || !target->IsAlive())
            return;
        Aura* aura = target->GetAura(spellId, caster->GetGUID());
        if (!aura)
            aura = caster->AddAura(spellId, target);
        else if (!ms)
            aura->RefreshDuration();
        if (aura && ms > 0)
        {
            aura->SetMaxDuration(ms);
            aura->SetDuration(ms);
        }
    }

    BazilHardModeFactory& Factory()
    {
        static BazilHardModeFactory factory;
        return factory;
    }
}

// Bazil Thredd 1716
struct boss_bazil_thredd_rework : public BossAI, public BazilFight
{
    explicit boss_bazil_thredd_rework(Creature* creature)
        : BossAI(creature, BOSS_BAZIL), _arena(BazilArena(), LeashOptions(kKey)),
        _queue(0)
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        Cleanup(false);
        _Reset();
        if (me->IsAlive())
            me->SetFullHealth();    // RB-71
        DualWield();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded (required bosses)

        Cleanup(false);     // a `.dbtest` firing out of combat may have left something behind
        if (!_baseHealth)
            _baseHealth = me->GetMaxHealth();
        bool const heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _clockMs = 0;
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_BAZIL;
        Mechanic::BeginEncounter(me, options);
        _rescuedMask = StockadeRework::RescuedMask(instance);

        // RB-24: the package is made at the pull, then the instance hears whether it was; every pull sends a verdict.
        if (heroic && instance && instance->GetData(DATA_HARD_MODE) != 0)
        {
            _package = CreateBazilHardMode(*this);
            if (!_package)
                Log("hardmode-missing", "the flag is armed but no package was made: plain heroic");
        }
        bool const hardMode = _package != nullptr;
        if (instance)
            instance->SetData(DATA_HARD_MODE_VERDICT, hardMode ? kVerdictArmed : kVerdictPlain);
        if (hardMode)
            SetCreatureHealth(me, Health::kStormTheRoom);
        _mode = ModeFor(heroic, hardMode);
        ArmClocks();
        if (_package)
            _package->OnEngage(*this);
        _halfLatch.Arm({ Tune::kLastRallyPct });
        if (_package)
            _packageLatch.Arm(_package->HealthThresholds());
        Describe();
        if (!hardMode)
            Talk(SAY_AGGRO, who);   // the hard mode's start line is the package's (group 14)
        OnBossPull(me, kKey, hardMode);     // after the health the hard mode set
        Log("engage", Acore::StringFormat("mode={} rescued={} mask=0x{:03X} at=({:.1f}, {:.1f})", ModeName(_mode),
            StockadeRework::RescuedCount(_rescuedMask), _rescuedMask, me->GetPositionX(), me->GetPositionY()));
        // The run out starts on the next tick: the engine's MoveChase follows this hook in Unit::Attack.
        _runOutPending = true;
    }

    // During the run out he does not turn to fight (the engine's AttackStart on a hit would chase).
    void AttackStart(Unit* who) override
    {
        if (_runOutPending || _runningOut)
            return;
        BossAI::AttackStart(who);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_engaged)
            Log("evade", Acore::StringFormat("reason={}", uint32(why)));
        Cleanup(false);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // RB-71
    }

    void JustDied(Unit* killer) override
    {
        Log("death", Acore::StringFormat("mode={} rallies={} clouds={} marks={} flurries={} dashes={} ambushes={} "
            "killer={}", ModeName(_mode), _rallies, _cloudSerial, _markCasts, _flurries, _dashes, _ambushes,
            killer ? killer->GetName() : std::string("none")));
        Cleanup(true);
        BossAI::JustDied(killer);   // slot 3 DONE: the loot bit, slot 6 and the dialogue guard are the instance's
    }

    // His summons: the rioters join the fight (BossAI zones them in); the stalkers and the door's stopped rioters
    // never do.
    void JustSummoned(Creature* summon) override
    {
        if (!summon)
            return;
        if (_quietSummon || IsProp(summon->GetEntry()))
        {
            summons.Summon(summon);
            if (IsProp(summon->GetEntry()))
                summon->SetReactState(REACT_PASSIVE);
            return;
        }
        BossAI::JustSummoned(summon);
        if (summon->GetEntry() == NPC_STOCKADE_RIOTER)
            TrackRioter(summon);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (type != POINT_MOTION_TYPE && type != EFFECT_MOTION_TYPE)
            return;
        if (id == kPointRunOut && _runningOut)
            EndRunOut(false);
        else if (id == kPointDash && _dash)
            EndDash("arrived");
    }

    // Rule 15: a bar that failed (it cannot be kicked, but a failure is still possible) takes its mechanic with it
    // and tries again in 1 s.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell || !_engaged || !me->IsAlive())
            return;
        switch (spell->Id)
        {
            case SPELL_SMOKE_BOMB:
                if (_bombDropAt)
                {
                    _bombDropAt = 0;
                    _queue.Interrupted(_clockMs);
                    _queue.Schedule(CAST_SMOKE, _clockMs + Tune::kRetryMs, Tune::kPrioritySmoke);
                    Log("smoke-bomb-failed");
                }
                break;
            case SPELL_RALLY:
                // R-1-BZ m2: a Rally bar that failed sends no Riled and no wave; the same Rally tries again in 1 s and
                // the regular cadence is put back as it was before this bar.
                if (_rallyEndsAt)
                {
                    _rallyEndsAt = 0;
                    _queue.Interrupted(_clockMs);
                    if (!_rallyLast)
                        _rallyDueMs = _rallyBarDueMs;
                    _queue.Schedule(_rallyLast ? CAST_LAST_RALLY : CAST_RALLY, _clockMs + Tune::kRetryMs,
                        _rallyLast ? Tune::kPriorityLastRally : Tune::kPriorityRally);
                    Log(_rallyLast ? "last-rally-failed" : "rally-failed");
                }
                break;
            case SPELL_FLURRY:
                if (_flurry && !_flurry->live)
                {
                    Mechanic::Cancel(me, _flurry->cone);
                    _flurry.reset();
                    _queue.Interrupted(_clockMs);
                    if (_flurryOn)
                        _queue.Schedule(CAST_FLURRY, _clockMs + Tune::kRetryMs, Tune::kPriorityFlurry);
                    Log("flurry-failed");
                }
                break;
            default:
                break;
        }
    }

    void UpdateAI(uint32 diff) override
    {
        StockadeRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!_engaged && !me->IsInCombat())
            DualWield();
        // R-1-BZ M1: the run out starts before UpdateVictim. A pull by damage or threat (a ranged opener, a Charge, a
        // pet, a taunt) engages him with no victim, and UpdateVictim's AttackStart is swallowed while the run out is
        // pending, so it would return false every tick and he would stand in his chamber. StartRunOut makes him
        // passive, and a passive UpdateVictim holds while he is in combat.
        if (_engaged && _runOutPending && me->IsEngaged())
        {
            _runOutPending = false;
            StartRunOut();
        }
        if (!UpdateVictim())
            return;
        if (!_engaged)
            return;
        _clockMs += diff;
        FlushGuardStrikes();

        if (_runningOut)
        {
            UpdateRunOut();
            if (_package)
                _package->OnUpdate(*this, diff);
            return;
        }
        if (!_arena.Update(me, diff))
            return;     // off the hall, or nobody on it for 10 s: evading

        UpdateSmokeAuras(diff);
        UpdateClouds();
        UpdateRioters(diff);
        UpdateStrikes();
        UpdateFlurry();
        UpdateDash();
        UpdateBomb();
        UpdateRally();
        if (_package)
            _package->OnUpdate(*this, diff);
        if (!_engaged)
            return;
        UpdateThresholds();
        if (_clockMs >= _nextMarkMs)
            StartMarks(false);
        StartQueuedCast();

        if (me->HasUnitState(UNIT_STATE_CASTING) || _dash)
            return;
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BazilFight (the hard mode's view, BazilFight.h)
    // ----------------------------------------------------------------------------------------------------------------

    Creature* Boss() override { return me; }
    InstanceScript* Instance() override { return instance; }
    bool Heroic() const override { return HeroicValues(_mode); }
    bool HardMode() const override { return _package != nullptr; }
    Mode FightMode() const override { return _mode; }
    uint64 ClockMs() const override { return _engaged ? _clockMs : 0; }
    uint32 RescuedMask() const override { return _rescuedMask; }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        if (!me->IsInWorld())
            return out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (Counts(player) && player->IsInMap(me))
                out.push_back(player);
        }
        return out;
    }

    std::vector<ObjectGuid> Rioters() const override
    {
        std::vector<ObjectGuid> out;
        for (RioterLive const& r : _rioters)
            if (Creature const* c = me->GetMap()->GetCreature(r.guid))
                if (c->IsAlive())
                    out.push_back(r.guid);
        return out;
    }

    std::vector<Cloud> Clouds() const override
    {
        std::vector<Cloud> out;
        out.reserve(_clouds.size());
        for (CloudLive const& c : _clouds)
            out.push_back({ c.id, c.at, c.radius });
        return out;
    }

    bool InCloud(Position const& at) const override
    {
        return InsideAnyCloud(CloudSpots(), XY(at));
    }

    bool InSmoke(Position const& at) const override
    {
        if (_package)
            if (std::optional<bool> const dark = _package->SmokeAt(*this, at))
                return *dark;
        return InCloud(at);
    }

    bool ClearCloud(uint32 id, char const* why) override
    {
        return RemoveCloud(id, why ? why : "package", true);
    }

    Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs, bool zoneInCombat) override
    {
        if (!_engaged)
            return nullptr;
        _quietSummon = !zoneInCombat;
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
        if (_engaged)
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
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("{}{}hp={:.0f} t={:.1f}", detail,
            detail.empty() ? "" : " ", me->GetHealthPct(), double(_clockMs) / 1000.0));
    }

    bool Engaged() const { return _engaged; }

    // ----------------------------------------------------------------------------------------------------------------
    // The pull: the run out (s10 #20)
    // ----------------------------------------------------------------------------------------------------------------

    Position FloorAt(Vec2 p, float zHint) const
    {
        float z = me->GetMap()->GetHeight(p.x, p.y, zHint + 2.f);
        if (z <= INVALID_HEIGHT || std::fabs(z - zHint) > 3.f)
            z = zHint;
        return Position(p.x, p.y, z, 0.f);
    }

    void StartRunOut()
    {
        _runningOut = true;
        _runOutUntil = _clockMs + Tune::kRunOutMaxMs;
        me->SetReactState(REACT_PASSIVE);
        me->AttackStop();
        Position const to = FloorAt(kHallFightSpot.XY(), kHallFightSpot.z);
        me->GetMotionMaster()->MovePoint(kPointRunOut, to.GetPositionX(), to.GetPositionY(), to.GetPositionZ(),
            FORCED_MOVEMENT_RUN, 0.f, kHallFightSpot.o);
        Log("run-out", Acore::StringFormat("from=({:.1f}, {:.1f}) to=({:.1f}, {:.1f})", me->GetPositionX(),
            me->GetPositionY(), to.GetPositionX(), to.GetPositionY()));
    }

    void UpdateRunOut()
    {
        if (DungeonKit::Distance(XY(me), kHallFightSpot.XY()) <= Tune::kRunOutArriveYd)
            EndRunOut(false);
        else if (_clockMs >= _runOutUntil)
            EndRunOut(true);
    }

    // `late`: the walk did not arrive in time; he is placed on the spot (logged), so the hall's leash never reads a
    // blocked walk as a drag.
    void EndRunOut(bool late)
    {
        if (!_runningOut)
            return;
        _runningOut = false;
        if (late && !LeashHolds(XY(me), me->GetPositionZ()))
        {
            Position const to = FloorAt(kHallFightSpot.XY(), kHallFightSpot.z);
            me->NearTeleportTo(to.GetPositionX(), to.GetPositionY(), to.GetPositionZ(), kHallFightSpot.o);
        }
        me->SetReactState(REACT_AGGRESSIVE);
        _arena.Engage(me);
        if (Unit* victim = me->SelectVictim())
            BossAI::AttackStart(victim);
        Log("in-the-hall", Acore::StringFormat("late={} at=({:.1f}, {:.1f})", late ? 1 : 0, me->GetPositionX(),
            me->GetPositionY()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The clocks and the cast queue
    // ----------------------------------------------------------------------------------------------------------------

    void ArmClocks()
    {
        _queue.Reset();
        _rallyDueMs = Tune::kRallyFirstMs;
        _smokeDueMs = Tune::kSmokeFirstMs;
        _queue.Schedule(CAST_RALLY, _rallyDueMs, Tune::kPriorityRally);
        _queue.Schedule(CAST_SMOKE, _smokeDueMs, Tune::kPrioritySmoke);
        _nextMarkMs = Tune::kMarkFirstMs;
        if (HeroicValues(_mode))
        {
            _flurryOn = _dashOn = true;
            _flurryDueMs = Tune::kFlurryHeroicFirstMs;
            _dashDueMs = Tune::kDashFirstMs;
            _queue.Schedule(CAST_FLURRY, _flurryDueMs, Tune::kPriorityFlurry);
            _queue.Schedule(CAST_DASH, _dashDueMs, Tune::kPriorityDash);
        }
        Mechanic::NoteNextCastIn(me, SPELL_SMOKE_BOMB, Ms(Tune::kSmokeFirstMs));
    }

    void UpdateThresholds()
    {
        float const pct = me->GetHealthPct();
        if (!_halfLatch.Crossed(pct).empty())
            OnHalf();
        if (_package)
            for (float const t : _packageLatch.Crossed(pct))
            {
                Log("threshold", Acore::StringFormat("pct={:.0f}", t));
                _package->OnHealthPct(*this, t);
                if (!_engaged)
                    return;
            }
    }

    // 50%: the Last Rally at once; on normal the Flurry and the dashes begin (heroic has them from the pull).
    void OnHalf()
    {
        _queue.Schedule(CAST_LAST_RALLY, _clockMs, Tune::kPriorityLastRally);
        if (!HeroicValues(_mode))
        {
            _flurryOn = _dashOn = true;
            _flurryDueMs = _clockMs + Tune::kFlurryAfterHalfMs;
            _dashDueMs = DashSlotAtOrAfter(_clockMs);
            _queue.Schedule(CAST_FLURRY, _flurryDueMs, Tune::kPriorityFlurry);
            _queue.Schedule(CAST_DASH, _dashDueMs, Tune::kPriorityDash);
        }
        Log("half", Acore::StringFormat("flurry@{:.1f} dash@{:.1f}", double(_flurryDueMs) / 1000.0,
            double(_dashDueMs) / 1000.0));
    }

    void StartQueuedCast()
    {
        if (me->HasUnitState(UNIT_STATE_CASTING) || _dash || _runningOut)
            return;
        std::optional<uint32> const next = _queue.Next(_clockMs);
        if (!next)
            return;
        switch (*next)
        {
            case CAST_RALLY:
                StartRally(CAST_RALLY);
                break;
            case CAST_LAST_RALLY:
                StartRally(CAST_LAST_RALLY);
                break;
            case CAST_SMOKE:
                StartSmokeBomb();
                break;
            case CAST_FLURRY:
                StartFlurry();
                break;
            case CAST_DASH:
                StartDash();
                break;
            default:
                _queue.Cancel(*next);
                break;
        }
    }

    // A bar (not triggered, so players see it); false when refused (rule 15: the caller retries).
    bool Bar(uint32 spellId)
    {
        SpellCastResult const result = me->CastSpell(me, spellId, false);
        if (result == SPELL_CAST_OK)
            return true;
        Log("bar-refused", Acore::StringFormat("spell={} result={}", spellId, uint32(result)));
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BT1 Rally
    // ----------------------------------------------------------------------------------------------------------------

    void StartRally(uint32 castId)
    {
        bool const last = castId == CAST_LAST_RALLY;
        if (!Bar(SPELL_RALLY))
        {
            _queue.Schedule(castId, _clockMs + Tune::kRetryMs, last ? Tune::kPriorityLastRally : Tune::kPriorityRally);
            return;
        }
        // Started takes the id off the queue: the next regular Rally is scheduled after it (RB-17).
        _queue.Started(castId, _clockMs, Tune::kRallyCastMs);
        if (!last)
        {
            _rallyBarDueMs = _rallyDueMs;   // put back if the bar fails (OnSpellFailed)
            _rallyDueMs = NextDue(_rallyDueMs, Tune::kRallyEveryMs, _clockMs);
            _queue.Schedule(CAST_RALLY, _rallyDueMs, Tune::kPriorityRally);
        }
        Talk(last ? YELL_LAST_RALLY : YELL_RALLY);
        _rallyEndsAt = _clockMs + Tune::kRallyCastMs;
        _rallyLast = last;
    }

    // The shout ends: Riled on every living rioter, then the wave (unless the hard mode's stream replaces it).
    void UpdateRally()
    {
        if (!_rallyEndsAt || _clockMs < _rallyEndsAt)
            return;
        _rallyEndsAt = 0;
        uint32 const riled = RileRioters();
        uint32 const prior = _rallies++;
        bool const replaced = _package && _package->ReplacesRally();
        Wave wave;
        uint32 summoned = 0;
        uint32 stopped = 0;
        if (!replaced)
        {
            wave = WaveFor(_mode, prior, StockadeRework::RescuedCount(_rescuedMask));
            if (wave.ceiling)
                Log("wave-ceiling", Acore::StringFormat("want={} ceiling={}", WaveWant(_mode, prior),
                    Tune::kWaveCeiling));
            summoned = SummonWave(wave.coming);
            stopped = SummonStopped(wave.coming, wave.stopped);
        }
        Log(_rallyLast ? "last-rally" : "rally", Acore::StringFormat("n={} riled={} want={} coming={} summoned={} "
            "stopped={} stoppedShown={} replaced={} live={}", prior + 1, riled, wave.want, wave.coming, summoned,
            wave.stopped, stopped, replaced ? 1 : 0, LiveRioters()));
        if (_package)
            _package->OnRally(*this);
    }

    uint32 RileRioters()
    {
        uint32 riled = 0;
        uint32 const cap = HeroicValues(_mode) ? Tune::kRiledCeiling : Tune::kRiledCap.normal;
        bool ceiling = false;
        for (RioterLive& r : _rioters)
        {
            Creature* c = me->GetMap()->GetCreature(r.guid);
            if (!c || !c->IsAlive())
                continue;
            RiledStep const step = NextRiled(_mode, r.riled);
            ceiling = ceiling || step.ceiling;
            r.riled = DungeonKit::AddStacks(c, SPELL_RILED, int32(step.stacks) - int32(r.riled), me, cap);
            ++riled;
        }
        if (ceiling)
            Log("riled-ceiling", Acore::StringFormat("ceiling={}", Tune::kRiledCeiling));
        return riled;
    }

    uint32 LiveRioters() const
    {
        return uint32(Rioters().size());
    }

    uint32 SummonWave(uint32 coming)
    {
        uint32 const live = LiveRioters();
        uint32 const n = DungeonKit::CappedWaveSize(coming, live, Tune::kLiveRioterCeiling);
        if (n < coming)
            Log("rioter-ceiling", Acore::StringFormat("live={} ceiling={} cut={}", live, Tune::kLiveRioterCeiling,
                coming - n));
        std::vector<Position> at;
        for (uint32 i = 0; i < n; ++i)
        {
            Position p = FloorAt(RioterSpot(i), kRioterEntry.z);
            p.SetOrientation(kRioterEntry.o);
            at.push_back(p);
        }
        DungeonKit::WaveSpec spec;
        spec.entry = NPC_STOCKADE_RIOTER;
        spec.health = RioterHealth(_mode, StockadeRework::RescuedCount(_rescuedMask));   // rioter waves A
        spec.type = TEMPSUMMON_CORPSE_TIMED_DESPAWN;
        spec.despawn = Ms(5000);
        return uint32(DungeonKit::SummonWave(me, spec, at, summons).size());
    }

    // A rioter of the fight (a wave's or the package's): ordinary threat, the tank first (rule 19), every fight player
    // on its list (BossAI::JustSummoned zoned it in), reported to the package.
    void TrackRioter(Creature* rioter)
    {
        RioterLive r;
        r.guid = rioter->GetGUID();
        _rioters.push_back(r);
        rioter->SetReactState(REACT_AGGRESSIVE);
        if (Unit* tank = me->GetVictim())
        {
            rioter->GetThreatMgr().AddThreat(tank, 10.f);
            if (rioter->IsAIEnabled)
                rioter->AI()->AttackStart(tank);
        }
        if (_package)
            _package->OnRioterSummoned(*this, rioter);
    }

    // SP BT1: one rioter per three guards is stopped at the door. Shown (never fought): each comes through the door,
    // runs to a rescued guard of the roster, duels him (UpdateStopped) and falls. No roster guard in the world: none
    // shown (logged).
    uint32 SummonStopped(uint32 after, uint32 count)
    {
        uint32 shown = 0;
        std::vector<Creature*> guards;
        for (uint32 bit = 0; bit < kHostageCount && instance; ++bit)
            if (_rescuedMask & (1u << bit))
                if (Creature* g = StockadeRework::RescuedGuard(instance, bit))
                    if (g->IsAlive())
                        guards.push_back(g);
        if (guards.empty())
            return 0;
        for (uint32 i = 0; i < count; ++i)
        {
            Creature* guard = guards[(_stopSerial++) % guards.size()];
            Position at = FloorAt(RioterSpot(after + i), kRioterEntry.z);
            _quietSummon = true;
            TempSummon* rioter = me->SummonCreature(NPC_STOCKADE_RIOTER, at, TEMPSUMMON_TIMED_DESPAWN,
                StoppedDespawnMs());
            _quietSummon = false;
            if (!rioter)
                continue;
            rioter->SetReactState(REACT_PASSIVE);
            rioter->SetUnitFlag(UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC));
            Vec2 const to = DungeonKit::Advance(XY(guard), DungeonKit::BearingTo(XY(guard), XY(at)),
                Tune::kStopReachYd);
            rioter->GetMotionMaster()->MovePoint(0, to.x, to.y, guard->GetPositionZ(), FORCED_MOVEMENT_RUN);
            StoppedRioter stop;
            stop.guid = rioter->GetGUID();
            stop.guard = guard->GetGUID();
            stop.rally = _rallies;
            stop.runFrom = _clockMs;
            _stopped.push_back(stop);
            ++shown;
        }
        return shown;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BT2 Smoke Bomb and the clouds
    // ----------------------------------------------------------------------------------------------------------------

    struct CloudLive
    {
        uint32 id = 0;
        Position at;
        float radius = Tune::kCloudRadiusYd;
        uint64 endMs = 0;           // 0: until cleared (heroic)
        MechanicHandle zone;
        ObjectGuid stalker;
    };

    std::vector<CloudSpot> CloudSpots() const
    {
        std::vector<CloudSpot> out;
        out.reserve(_clouds.size());
        for (CloudLive const& c : _clouds)
            out.push_back({ c.id, XY(c.at), c.radius });
        return out;
    }

    void StartSmokeBomb()
    {
        if (!Bar(SPELL_SMOKE_BOMB))
        {
            _queue.Schedule(CAST_SMOKE, _clockMs + Tune::kRetryMs, Tune::kPrioritySmoke);
            return;
        }
        _queue.Started(CAST_SMOKE, _clockMs, Tune::kSmokeCastMs);
        _smokeDueMs = NextDue(_smokeDueMs, Tune::kSmokeEveryMs, _clockMs);
        _queue.Schedule(CAST_SMOKE, _smokeDueMs, Tune::kPrioritySmoke);
        Mechanic::NoteNextCastIn(me, SPELL_SMOKE_BOMB, Ms(_smokeDueMs - _clockMs));
        Talk(EMOTE_SMOKE_BOMB);
        _bombDropAt = _clockMs + Tune::kSmokeCastMs;
    }

    void UpdateBomb()
    {
        if (!_bombDropAt || _clockMs < _bombDropAt)
            return;
        _bombDropAt = 0;
        AddCloud(me->GetPosition(), "smoke-bomb");
        uint32 hit = 0;
        for (Player* p : FightPlayers())
        {
            me->CastSpell(p, SPELL_SMOKE_BURST, true);
            ++hit;
        }
        Log("smoke-burst", Acore::StringFormat("players={} pct={:.0f}", hit,
            Tune::kBurstPct.Get(HeroicValues(_mode))));
    }

    uint32 AddCloud(Position const& where, char const* why)
    {
        if (std::optional<uint32> const old = CloudOverCeiling(CloudSpots()))
        {
            Log("cloud-ceiling", Acore::StringFormat("ceiling={} replaced={}", Tune::kCloudCeiling, *old));
            RemoveCloud(*old, "ceiling", false);
        }
        bool const heroic = HeroicValues(_mode);
        CloudLive c;
        c.id = ++_cloudSerial;
        c.at = FloorAt(XY(where), where.GetPositionZ());
        uint32 const life = Tune::kCloudLifeMs.Get(heroic);
        c.endMs = life ? _clockMs + life : 0;
        float const pct = Tune::kChokePct.Get(heroic);
        MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Circle(c.at, c.radius), Ms(Tune::kChokeTickMs));
        ref.Persistent(Ms(life ? life : Tune::kCloudForeverMs), Ms(Tune::kChokeTickMs)).Damage(pct).TankDamage(pct)
            .School(SPELL_SCHOOL_NATURE).Spell(SPELL_CHOKING_TICK).NoFillTimer().Within(BazilFloorBounds())
            .Tag(kTagSmoke).NoCross();
        c.zone = ref.Handle();
        if (TempSummon* stalker = me->SummonCreature(NPC_CLOUD_STALKER, c.at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            stalker->SetReactState(REACT_PASSIVE);
            stalker->CastSpell(stalker, SPELL_SMOKE_CLOUD, true);
            c.stalker = stalker->GetGUID();
        }
        _clouds.push_back(c);
        Log("cloud", Acore::StringFormat("{} id={} at=({:.1f}, {:.1f}) life={} clouds={} zone={}", why, c.id,
            c.at.GetPositionX(), c.at.GetPositionY(), life ? int64(life / 1000) : int64(-1), _clouds.size(),
            c.zone.IsValid() ? 1 : 0));
        if (_package)
            _package->OnCloudAdded(*this, { c.id, c.at, c.radius });
        return c.id;
    }

    // `poof`: the cloud is blown away (a Flurry, a torch): its stalker plays the clear look before it goes.
    bool RemoveCloud(uint32 id, char const* why, bool poof)
    {
        auto it = std::find_if(_clouds.begin(), _clouds.end(), [id](CloudLive const& c) { return c.id == id; });
        if (it == _clouds.end())
            return false;
        CloudLive const c = *it;
        _clouds.erase(it);
        if (c.zone)
            Mechanic::Cancel(me, c.zone);
        if (Creature* stalker = me->GetMap()->GetCreature(c.stalker))
        {
            stalker->RemoveAurasDueToSpell(SPELL_SMOKE_CLOUD);
            if (poof)
                stalker->CastSpell(stalker, SPELL_CLOUD_CLEARED, true);
            stalker->DespawnOrUnsummon(Ms(poof ? Tune::kCloudFadeLookMs : 0));
        }
        Log("cloud-cleared", Acore::StringFormat("id={} why={} clouds={}", id, why, _clouds.size()));
        if (_package)
            _package->OnCloudCleared(*this, id, why);
        return true;
    }

    // The normal clouds' 25 s life.
    void UpdateClouds()
    {
        std::vector<uint32> due;
        for (CloudLive const& c : _clouds)
            if (c.endMs && _clockMs >= c.endMs)
                due.push_back(c.id);
        for (uint32 id : due)
            RemoveCloud(id, "faded", false);
    }

    // Choking on players in smoke (they miss half), Shrouded on him (75% less), kept up every 0.5 s.
    void UpdateSmokeAuras(uint32 diff)
    {
        _smokePollMs += diff;
        if (_smokePollMs < Tune::kSmokePollMs)
            return;
        _smokePollMs = 0;
        for (Player* p : FightPlayers())
            if (InSmoke(p->GetPosition()))
                KeepAura(me, p, SPELL_CHOKING);
        bool const shrouded = InSmoke(me->GetPosition());
        if (shrouded)
            KeepAura(me, me, SPELL_SHROUDED);
        if (shrouded != _shrouded)
        {
            _shrouded = shrouded;
            Log(shrouded ? "shrouded" : "shrouded-ends", Acore::StringFormat("at=({:.1f}, {:.1f})",
                me->GetPositionX(), me->GetPositionY()));
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BT3 Dash
    // ----------------------------------------------------------------------------------------------------------------

    struct DashLive
    {
        uint64 endAt = 0;
    };

    bool StartDash()
    {
        std::optional<Position> target;
        if (_package)
            target = _package->DashTarget(*this);
        if (!target)
        {
            std::vector<CloudSpot> const clouds = CloudSpots();
            if (std::optional<std::size_t> const i = NearestCloud(clouds, XY(me)))
                target = _clouds[*i].at;
        }
        bool const ok = target && OnHallFloor(XY(*target));
        if (ok)
            _queue.Started(CAST_DASH, _clockMs, Tune::kDashBusyMs);
        if (_dashOn)
        {
            _dashDueMs = NextDue(_dashDueMs, Tune::kDashEveryMs, _clockMs);
            _queue.Schedule(CAST_DASH, _dashDueMs, Tune::kPriorityDash);
        }
        if (!ok)
        {
            Log("dash-skipped", target ? "off the hall's floor" : "no cloud");
            return false;
        }
        me->CastSpell(me, SPELL_DASH, true);
        me->GetMotionMaster()->MoveCharge(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(),
            Tune::kDashSpeedYdPerS, kPointDash);
        _dash = DashLive{ _clockMs + Tune::kDashTimeoutMs };
        ++_dashes;
        Log("dash", Acore::StringFormat("to=({:.1f}, {:.1f}) clouds={}", target->GetPositionX(),
            target->GetPositionY(), _clouds.size()));
        return true;
    }

    void UpdateDash()
    {
        if (_dash && _clockMs >= _dash->endAt)
            EndDash("timeout");
    }

    // He chases his victim out of the cloud again (the tank's drag-out).
    void EndDash(char const* why)
    {
        if (!_dash)
            return;
        _dash.reset();
        if (Unit* victim = me->GetVictim())
            me->GetMotionMaster()->MoveChase(victim);
        Log("dash-ends", Acore::StringFormat("{} in-smoke={}", why, InSmoke(me->GetPosition()) ? 1 : 0));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BT4 Out of the Smoke, BT5 the ambush, HM9 the guards' marks
    // ----------------------------------------------------------------------------------------------------------------

    enum class StrikeKind : uint8
    {
        Mark,
        Guard,
    };

    struct StrikeLive
    {
        ObjectGuid target;
        Position spot;
        uint64 strikeAt = 0;
        MechanicHandle circle;
        StrikeKind kind = StrikeKind::Mark;
    };

    GuidSet LiveMarked() const
    {
        GuidSet out;
        for (StrikeLive const& s : _strikes)
            out.insert(s.target);
        for (RioterLive const& r : _rioters)
            if (r.hidden)
                out.insert(r.marked);
        return out;
    }

    // RB-70: unmarked players first, then anyone not picked yet; the tank is in every pick (SP BT4, rule 17).
    std::vector<Player*> PickMarks(uint32 count)
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        DungeonKit::ExcludeGuids(rule, LiveMarked());
        std::vector<Player*> picks = DungeonKit::PickPlayers(me, rule, count);
        if (picks.size() < count)
        {
            DungeonKit::PickRule again;
            again.nonTank = false;
            GuidSet taken;
            for (Player* p : picks)
                taken.insert(p->GetGUID());
            DungeonKit::ExcludeGuids(again, taken);
            for (Player* p : DungeonKit::PickPlayers(me, again, uint32(count - picks.size())))
                picks.push_back(p);
        }
        return picks;
    }

    // A strike with no warning on a player standing in smoke (SP BT4: "no circle and no time: the hit lands").
    void SmokeHit(Position const& spot, float pct, uint32 spellId, bool weakened, uint32 tag)
    {
        MechanicRef ref = Mechanic::Circle(me, spot, Tune::kSmokeHitRadiusYd, Ms(Tune::kSmokeHitMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(spellId).NoTelegraph().Tag(tag);
        if (weakened)
            ref.Weakened();
    }

    uint32 StartMarks(bool test)
    {
        uint32 const cast = _markCasts++;
        if (!test)
            _nextMarkMs = NextDue(_nextMarkMs, Tune::kMarkEveryMs, _clockMs);
        uint32 const marks = MarkCount(_mode, cast);
        if (MarkCeilingReached(_mode, cast))
            Log("marks-ceiling", Acore::StringFormat("ceiling={}", Tune::kMarksCeiling));
        std::vector<Player*> const players = FightPlayers();
        MarkSplit const split = SplitMarks(marks, uint32(players.size()));
        std::vector<Player*> const picks = PickMarks(split.onPlayers);
        std::vector<ObjectGuid> guards;
        if (_package && split.extra)
        {
            guards = _package->ExtraMarkTargets(*this, split.extra);
            if (guards.size() > split.extra)
                guards.resize(split.extra);
        }
        Talk(EMOTE_MARK, picks.empty() ? nullptr : picks.front());
        bool const heroic = HeroicValues(_mode);
        float const pct = Tune::kMarkPct.Get(heroic);
        uint32 k = 0;
        uint32 inSmoke = 0;
        for (Player* p : picks)
        {
            Position const spot = p->GetPosition();
            if (InSmoke(spot))
            {
                SmokeHit(spot, pct, SPELL_OUT_OF_THE_SMOKE, true, kTagMark);
                ++inSmoke;
                continue;
            }
            uint32 const delay = StrikeDelayMs(k++);
            KeepAura(me, p, SPELL_MARKED, int32(delay));
            MechanicRef ref = Mechanic::Circle(me, spot, Tune::kMarkRadiusYd, Ms(delay));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_OUT_OF_THE_SMOKE).Weakened()
                .Color(BossMechanics::Color::Red).Within(BazilFloorBounds()).Tag(kTagMark);
            _strikes.push_back({ p->GetGUID(), spot, _clockMs + delay, ref.Handle(), StrikeKind::Mark });
        }
        for (ObjectGuid const& guid : guards)
        {
            Creature* guard = me->GetMap()->GetCreature(guid);
            if (!guard || !guard->IsAlive())
                continue;
            uint32 const delay = StrikeDelayMs(k++);
            MarkGuard(guard, delay);
        }
        if (k)
            KeepAura(me, me, SPELL_INTO_THE_SMOKE, int32(StrikeDelayMs(k - 1)));
        Log("out-of-the-smoke", Acore::StringFormat("cast={} marks={} players={} picked={} in-smoke={} guards={} "
            "pct={:.0f}", cast + 1, marks, players.size(), picks.size(), inSmoke, guards.size(), pct));
        return uint32(picks.size() + guards.size());
    }

    // HM9: a guard's mark is a 1-body Soak on his spot (bots: L13); struck in turn with the players' marks.
    void MarkGuard(Creature* guard, uint32 delay)
    {
        Map* map = me->GetMap();
        ObjectGuid const bossGuid = me->GetGUID();
        ObjectGuid const guardGuid = guard->GetGUID();
        uint32 const gen = _generation;
        Position const spot = guard->GetPosition();
        MechanicRef ref = Mechanic::Soak(me, spot, Tune::kMarkRadiusYd, 1, Ms(delay));
        // R-1-BZ m1: only a player soaks (a pet or guardian on the spot would save the guard and take nothing).
        BossMechanics::Eligibility eligible;
        eligible.playersOnly = true;
        ref.Eligible(eligible).Color(BossMechanics::Color::Yellow).Within(BazilFloorBounds()).Tag(kTagGuardMark)
            .OnResolve([map, bossGuid, gen, guardGuid](BossMechanics::ResolveResult const& r)
            {
                // Rule 11: never act inside the registry's callback; queued for the next tick.
                if (boss_bazil_thredd_rework* ai = AIOf(map, bossGuid, gen))
                    ai->_guardStrikes.push_back({ guardGuid, r.hits.empty() ? ObjectGuid::Empty : r.hits.front() });
            });
        _strikes.push_back({ guardGuid, spot, _clockMs + delay, ref.Handle(), StrikeKind::Guard });
    }

    struct GuardStrike
    {
        ObjectGuid guard;
        ObjectGuid soakedBy;
    };

    void FlushGuardStrikes()
    {
        std::vector<GuardStrike> const due = std::move(_guardStrikes);
        _guardStrikes.clear();
        for (GuardStrike const& g : due)
        {
            // Only a player who is still here takes the strike and saves the guard (m1: the soak is players only).
            Player* soaker = g.soakedBy ? ObjectAccessor::GetPlayer(*me, g.soakedBy) : nullptr;
            if (soaker)
                me->CastSpell(soaker, SPELL_GUARDED_STRIKE, true);
            ObjectGuid const savedBy = soaker ? g.soakedBy : ObjectGuid::Empty;
            Log("guard-mark", Acore::StringFormat("guard={} soaked={}", g.guard.GetCounter(), savedBy ? 1 : 0));
            if (_package)
                _package->OnGuardStruck(*this, g.guard, savedBy);
        }
    }

    // He steps out of the smoke behind a struck spot: never mid-cast, mid-Flurry, mid-dash or on the run out.
    bool CanStep() const
    {
        return !me->HasUnitState(UNIT_STATE_CASTING) && !_flurry && !_dash && !_runningOut;
    }

    void StepOut(Position const& spot)
    {
        if (!CanStep())
            return;
        Vec2 const s = StrikeSpot(XY(me), XY(spot));
        Position const to = FloorAt(s, spot.GetPositionZ());
        me->NearTeleportTo(to.GetPositionX(), to.GetPositionY(), to.GetPositionZ(), DungeonKit::BearingTo(s,
            XY(spot)));
    }

    void UpdateStrikes()
    {
        for (auto it = _strikes.begin(); it != _strikes.end();)
        {
            if (_clockMs < it->strikeAt)
            {
                ++it;
                continue;
            }
            StepOut(it->spot);
            it = _strikes.erase(it);
        }
        if (_strikes.empty())
            me->RemoveAurasDueToSpell(SPELL_INTO_THE_SMOKE, me->GetGUID());
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The rioters: Riled's reassert (rule 25), the door's stopped ones, BT5 heroic ambushes
    // ----------------------------------------------------------------------------------------------------------------

    struct RioterLive
    {
        ObjectGuid guid;
        uint32 riled = 0;
        bool hidden = false;
        uint64 revealAt = 0;
        uint64 readyAt = 0;
        Position spot;
        Vec2 hiddenAt;
        ObjectGuid marked;
    };

    // A rioter stopped at the door (PT1 ruling A: the run, then the duel with his guard, then the fall).
    struct StoppedRioter
    {
        ObjectGuid guid;
        ObjectGuid guard;
        uint32 rally = 0;           // the Rally that brought him (_rallies after it, from 1)
        uint64 runFrom = 0;
        uint64 duelFrom = 0;        // 0: still running
        uint32 beats = 0;           // swings played so far
    };

    void UpdateRioters(uint32 diff)
    {
        UpdateStopped();
        _rioterPollMs += diff;
        _reassertMs += diff;
        bool const reassert = _reassertMs >= Tune::kReassertMs;
        if (reassert)
            _reassertMs = 0;
        bool const poll = _rioterPollMs >= Tune::kAmbushPollMs;
        if (poll)
            _rioterPollMs = 0;
        uint32 const cap = HeroicValues(_mode) ? Tune::kRiledCeiling : Tune::kRiledCap.normal;
        uint32 hidden = 0;
        for (RioterLive const& r : _rioters)
            hidden += r.hidden ? 1 : 0;
        for (auto it = _rioters.begin(); it != _rioters.end();)
        {
            Creature* c = me->GetMap()->GetCreature(it->guid);
            if (!c || !c->IsAlive())
            {
                it = _rioters.erase(it);
                continue;
            }
            if (reassert && it->riled && DungeonKit::Stacks(c, SPELL_RILED) != it->riled)
                DungeonKit::AddStacks(c, SPELL_RILED, int32(it->riled) - int32(DungeonKit::Stacks(c, SPELL_RILED)),
                    me, cap);
            if (it->hidden && _clockMs >= it->revealAt)
                Reveal(*it, c);
            else if (poll && !it->hidden && HeroicValues(_mode) && _clockMs >= it->readyAt && InCloud(c->GetPosition())
                && (!_package || _package->RioterMayAmbush(*this, c)))
            {
                if (hidden < Tune::kAmbushCeiling)
                {
                    if (StartAmbush(*it, c))
                        ++hidden;
                }
                else if (!_ambushCeilingLogged)
                {
                    _ambushCeilingLogged = true;
                    Log("ambush-ceiling", Acore::StringFormat("ceiling={}", Tune::kAmbushCeiling));
                }
            }
            ++it;
        }
    }

    // PT1 (user 2026-12-18, ruling A): the door duel. He runs to his guard, they trade swings (emotes only: both are
    // out of every fight, nobody takes damage, nothing enters combat, rule 30), the guard yells once per Rally, then
    // the rioter falls.
    void UpdateStopped()
    {
        for (auto it = _stopped.begin(); it != _stopped.end();)
        {
            Creature* rioter = me->GetMap()->GetCreature(it->guid);
            Creature* guard = me->GetMap()->GetCreature(it->guard);
            if (!rioter || !rioter->IsAlive())
            {
                it = _stopped.erase(it);
                continue;
            }
            bool const guardUp = guard && guard->IsAlive();
            if (!it->duelFrom)
            {
                uint32 const runMs = uint32(_clockMs - it->runFrom);
                bool const arrived = guardUp && rioter->GetExactDist2d(guard) <= Tune::kStopReachYd +
                    Tune::kStopArriveSlackYd;
                if (!StopRunOver(arrived, runMs))
                {
                    ++it;
                    continue;
                }
                StartDuel(*it, rioter, guard, arrived, runMs);
            }
            uint32 const duelMs = uint32(_clockMs - it->duelFrom);
            for (uint32 const due = DuelBeatsDue(duelMs); it->beats < due; ++it->beats)
            {
                Creature* swinger = DuelBeatIsGuard(it->beats) ? guard : rioter;
                Creature* other = swinger == guard ? rioter : guard;
                if (!swinger || !swinger->IsAlive())
                    continue;
                if (other && other->IsAlive())
                    swinger->SetFacingToObject(other);
                swinger->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK1H);
            }
            if (!DuelOver(duelMs))
            {
                ++it;
                continue;
            }
            Log("door-duel-fall", Acore::StringFormat("rioter={} guard={} rally={} swings={}", it->guid.GetCounter(),
                it->guard.GetCounter(), it->rally, it->beats));
            rioter->KillSelf(false);    // no player and no boss: nothing enters combat (rule 30)
            it = _stopped.erase(it);
        }
    }

    void StartDuel(StoppedRioter& stop, Creature* rioter, Creature* guard, bool arrived, uint32 runMs)
    {
        stop.duelFrom = _clockMs;
        stop.beats = 0;
        rioter->StopMoving();
        bool const guardUp = guard && guard->IsAlive();
        if (guardUp)
        {
            rioter->SetFacingToObject(guard);
            guard->SetFacingToObject(rioter);
        }
        bool const yell = guardUp && HoldDoorYellDue(stop.rally, _holdDoorYelledRally) &&
            sCreatureTextMgr->TextExist(guard->GetEntry(), GUARD_YELL_HOLD_DOOR);
        if (yell)
        {
            _holdDoorYelledRally = stop.rally;
            sCreatureTextMgr->SendChat(guard, GUARD_YELL_HOLD_DOOR);
        }
        Log("door-duel", Acore::StringFormat("rioter={} guard={} rally={} arrived={} run_ms={} yell={}",
            stop.guid.GetCounter(), stop.guard.GetCounter(), stop.rally, arrived ? 1 : 0, runMs, yell ? 1 : 0));
    }

    // BT5: the rioter vanishes and marks a player (unmarked first); one standing in smoke is struck at once.
    bool StartAmbush(RioterLive& r, Creature* rioter)
    {
        std::vector<Player*> const picks = PickMarks(1);
        if (picks.empty())
        {
            r.readyAt = _clockMs + Tune::kAmbushCooldownMs;
            return false;
        }
        Player* target = picks.front();
        Position const spot = target->GetPosition();
        ++_ambushes;
        r.marked = target->GetGUID();
        r.spot = spot;
        r.hiddenAt = XY(rioter);
        if (InSmoke(spot))
        {
            SmokeHit(spot, Tune::kAmbushPct, SPELL_AMBUSH, false, kTagAmbush);
            r.revealAt = _clockMs;
            r.hidden = true;
            Hide(rioter);
            Log("ambush-in-smoke", Acore::StringFormat("rioter={} target={}", rioter->GetGUID().GetCounter(),
                target->GetName()));
            return true;
        }
        KeepAura(me, target, SPELL_MARKED, int32(Tune::kAmbushWarnMs));
        MechanicRef ref = Mechanic::Circle(me, spot, Tune::kMarkRadiusYd, Ms(Tune::kAmbushWarnMs));
        ref.Damage(Tune::kAmbushPct).TankDamage(Tune::kAmbushPct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_AMBUSH)
            .Color(BossMechanics::Color::Red).Within(BazilFloorBounds()).Tag(kTagAmbush);
        _tracked.push_back(ref.Handle());
        r.hidden = true;
        r.revealAt = _clockMs + Tune::kAmbushWarnMs;
        Hide(rioter);
        Log("ambush", Acore::StringFormat("rioter={} target={} at=({:.1f}, {:.1f})", rioter->GetGUID().GetCounter(),
            target->GetName(), spot.GetPositionX(), spot.GetPositionY()));
        return true;
    }

    void Hide(Creature* rioter)
    {
        rioter->CastSpell(rioter, SPELL_INTO_THE_SMOKE, true);
        rioter->AttackStop();
        rioter->StopMoving();
        rioter->SetReactState(REACT_PASSIVE);
        rioter->SetControlled(true, UNIT_STATE_ROOT);
        rioter->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        rioter->SetDisplayId(kInvisibleDisplay);
    }

    // It steps out behind the spot (rule 44: on the hall's floor) and fights on.
    void Reveal(RioterLive& r, Creature* rioter)
    {
        r.hidden = false;
        r.readyAt = _clockMs + Tune::kAmbushCooldownMs;
        Vec2 const s = StrikeSpot(r.hiddenAt, XY(r.spot));
        Position const to = FloorAt(s, r.spot.GetPositionZ());
        rioter->NearTeleportTo(to.GetPositionX(), to.GetPositionY(), to.GetPositionZ(),
            DungeonKit::BearingTo(s, XY(r.spot)));
        rioter->RestoreDisplayId();
        rioter->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        rioter->SetControlled(false, UNIT_STATE_ROOT);
        rioter->RemoveAurasDueToSpell(SPELL_INTO_THE_SMOKE);
        rioter->SetReactState(REACT_AGGRESSIVE);
        Unit* target = ObjectAccessor::GetPlayer(*me, r.marked);
        if ((!target || !target->IsAlive()) && rioter->IsAIEnabled)
            target = rioter->SelectVictim();
        if (target && rioter->IsAIEnabled)
            rioter->AI()->AttackStart(target);
        r.marked.Clear();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BT6 Flurry
    // ----------------------------------------------------------------------------------------------------------------

    struct FlurryLive
    {
        uint64 liveAt = 0;
        uint64 endAt = 0;
        uint64 nextTick = 0;
        uint32 ticks = 0;
        bool live = false;
        MechanicHandle cone;
    };

    void StartFlurry()
    {
        if (!Bar(SPELL_FLURRY))
        {
            if (_flurryOn)
                _queue.Schedule(CAST_FLURRY, _clockMs + Tune::kRetryMs, Tune::kPriorityFlurry);
            return;
        }
        _queue.Started(CAST_FLURRY, _clockMs, Tune::kFlurryWindupMs + Tune::kFlurryMs);
        if (_flurryOn)
        {
            _flurryDueMs = NextDue(_flurryDueMs, Tune::kFlurryEveryMs, _clockMs);
            _queue.Schedule(CAST_FLURRY, _flurryDueMs, Tune::kPriorityFlurry);
        }
        Talk(EMOTE_FLURRY);
        float const pct = Tune::kFlurryPct.Get(HeroicValues(_mode));
        // BM-S Q4 / F-1 QUEUE: TankExempt, so the bot tank learns the source and the frontal protect list can turn it;
        // the tank's share is the script's tick below (rule 17).
        MechanicRef ref = Mechanic::Cone(me, me, Tune::kFlurryConeDeg, Tune::kFlurryLengthYd,
            Ms(Tune::kFlurryWindupMs), BossMechanics::TankExempt::Yes);
        ref.Persistent(Ms(Tune::kFlurryMs), Ms(Tune::kFlurryTickMs)).Damage(pct).School(SPELL_SCHOOL_NORMAL)
            .Spell(SPELL_FLURRY_TICK).Within(BazilFloorBounds()).Tag(kTagFlurry);
        FlurryLive f;
        f.liveAt = _clockMs + Tune::kFlurryWindupMs;
        f.endAt = f.liveAt + Tune::kFlurryMs;
        f.nextTick = f.liveAt;
        f.cone = ref.Handle();
        _flurry = f;
        ++_flurries;
        Log("flurry", Acore::StringFormat("pct={:.0f} cone={:.0f} clouds={}", pct, Tune::kFlurryConeDeg,
            _clouds.size()));
    }

    void UpdateFlurry()
    {
        if (!_flurry || _clockMs < _flurry->liveAt)
            return;
        float const facing = me->GetOrientation();
        if (!_flurry->live)
        {
            _flurry->live = true;
            me->CastSpell(me, SPELL_FLURRY_BLADES, true);
            if (_package)
                _package->OnFlurry(*this, facing, Tune::kFlurryConeDeg, Tune::kFlurryLengthYd);
        }
        while (_flurry && _flurry->ticks < Tune::kFlurryTicks && _clockMs >= _flurry->nextTick)
        {
            FlurryTick(facing);
            if (!_flurry)
                return;
            ++_flurry->ticks;
            _flurry->nextTick += Tune::kFlurryTickMs;
        }
        if (_flurry && _flurry->ticks >= Tune::kFlurryTicks && _clockMs >= _flurry->endAt)
        {
            _flurry.reset();
            me->RemoveAurasDueToSpell(SPELL_FLURRY_BLADES);
        }
    }

    void FlurryTick(float facing)
    {
        Unit* victim = me->GetVictim();
        if (victim && victim->IsAlive() && DungeonKit::InFrontalCone(XY(me), facing, XY(victim), Tune::kFlurryConeDeg,
            Tune::kFlurryLengthYd, Tune::kFlurryReachYd + me->GetCombatReach() + victim->GetCombatReach()))
            me->CastSpell(victim, SPELL_FLURRY_TANK, true);
        if (HeroicValues(_mode))
        {
            std::vector<uint32> const touched = CloudsTouchedBy(XY(me), facing, CloudSpots());
            for (uint32 id : touched)
                RemoveCloud(id, "flurry", true);
        }
        if (_package)
            _package->OnFlurryTick(*this, facing, Tune::kFlurryConeDeg, Tune::kFlurryLengthYd);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data: kill order rioters above him; no interrupts or dispels (SP)
    // ----------------------------------------------------------------------------------------------------------------

    void Describe()
    {
        using BossMechanics::Who;
        BossMechanics::Descriptor d;
        d.targets.emplace_back(NPC_STOCKADE_RIOTER, kKillRioter, Who::Dps);
        d.targets.emplace_back(NPC_BAZIL, kKillBazil, Who::Any);
        // A rioter in the smoke cannot be hit (BT5).
        d.ignores.emplace_back(NPC_STOCKADE_RIOTER, BossMechanics::Condition::HasAura(SPELL_INTO_THE_SMOKE));
        d.ignores.emplace_back(NPC_CLOUD_STALKER);
        d.ignores.emplace_back(NPC_RESCUED_GUARD);
        d.ignores.emplace_back(NPC_DIALOGUE_GUARD);
        if (_package)
            _package->DescribeExtra(*this, d);
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest stockade bazil` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Rally,
        Smoke,
        Dash,
        Marks,
        Flurry,
        Ambush,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (!_engaged)
            return "Bazil must be in combat (the clocks run only in the fight).";
        if (_runningOut)
            return "Bazil is still running out to the hall; try again in a moment.";
        if (mechanic == TestMechanic::Marks)
            return StartMarks(true) ? std::string() : "No target for Out of the Smoke.";
        if (mechanic == TestMechanic::Ambush)
        {
            if (!HeroicValues(_mode))
                return "The ambush is heroic only.";
            for (RioterLive& r : _rioters)
                if (Creature* c = me->GetMap()->GetCreature(r.guid))
                    if (c->IsAlive() && !r.hidden)
                        return StartAmbush(r, c) ? std::string() : "No target for the ambush.";
            return "No rioter to send into the smoke (fire `rally` first).";
        }
        if (me->HasUnitState(UNIT_STATE_CASTING) || _dash || _flurry)
            return "Bazil is busy; try again in a moment.";
        switch (mechanic)
        {
            case TestMechanic::Rally:
                StartRally(CAST_RALLY);
                break;
            case TestMechanic::Smoke:
                StartSmokeBomb();
                break;
            case TestMechanic::Dash:
                return StartDash() ? std::string() : "No cloud to dash into (fire `smoke` first).";
            case TestMechanic::Flurry:
                StartFlurry();
                break;
            default:
                break;
        }
        return {};
    }

    std::string TestCloud(Position const& at)
    {
        if (!_engaged)
            return "Bazil must be in combat (the clouds are cleared with the fight).";
        AddCloud(at, "test");
        return {};
    }

    std::string TestState() const
    {
        auto due = [this](uint32 id)
        {
            std::optional<uint64> const at = _queue.DueAt(id);
            return at ? Acore::StringFormat("{:.1f}s", double(*at) / 1000.0) : std::string("-");
        };
        std::string out = Acore::StringFormat("clock={:.1f}s mode={} package={} registered={} runningOut={} "
            "rescued={} rallies={} rally@{} smoke@{} flurry@{} dash@{} marks@{:.1f}s clouds={} rioters={} strikes={} "
            "shrouded={} flurryLive={} dash={}", double(_clockMs) / 1000.0, ModeName(_mode), _package ? 1 : 0,
            BazilHardModeRegistered() ? 1 : 0, _runningOut ? 1 : 0, StockadeRework::RescuedCount(_rescuedMask),
            _rallies, due(CAST_RALLY), due(CAST_SMOKE), due(CAST_FLURRY), due(CAST_DASH),
            double(_nextMarkMs) / 1000.0, _clouds.size(), _rioters.size(), _strikes.size(), _shrouded ? 1 : 0,
            _flurry ? 1 : 0, _dash ? 1 : 0);
        if (_package)
            out += " | " + _package->Describe();
        return out;
    }

private:
    // The live AI of this boss on `map`, if it is still the same pull (`gen`). Captures are the map and guids only.
    static boss_bazil_thredd_rework* AIOf(Map* map, ObjectGuid bossGuid, uint32 gen)
    {
        Creature* boss = map ? map->GetCreature(bossGuid) : nullptr;
        if (!boss || !boss->IsAlive() || !boss->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_bazil_thredd_rework*>(boss->AI());
        return ai && ai->_generation == gen ? ai : nullptr;
    }

    void DualWield()
    {
        if (me->IsAlive() && !me->HasAura(SPELL_DUAL_WIELD))
            me->CastSpell(me, SPELL_DUAL_WIELD, true);
    }

    // RB-1: every pull's state undone, in one place (Reset, evade, death, a new pull). OnEnd first, with the fight
    // still usable (BazilFight.h).
    void Cleanup(bool won)
    {
        if (_package)
        {
            _package->OnEnd(*this, won);
            _package.reset();
        }
        ++_generation;      // callbacks of an older pull stop
        for (CloudLive const& c : _clouds)
            if (c.zone)
                Mechanic::Cancel(me, c.zone);
        _clouds.clear();
        for (StrikeLive const& s : _strikes)
            if (s.circle)
                Mechanic::Cancel(me, s.circle);
        _strikes.clear();
        if (_flurry)
            Mechanic::Cancel(me, _flurry->cone);
        _flurry.reset();
        for (MechanicHandle const& h : _tracked)
            Mechanic::Cancel(me, h);
        _tracked.clear();
        _guardStrikes.clear();
        _rioters.clear();
        _stopped.clear();
        _holdDoorYelledRally = 0;
        _dash.reset();
        summons.DespawnAll();   // rioters, the stopped ones, cloud stalkers, the package's units
        if (instance)
            for (uint32 const spell : { uint32(SPELL_CHOKING), uint32(SPELL_MARKED) })
                instance->DoRemoveAurasDueToSpellOnPlayers(spell);
        for (uint32 const spell : { uint32(SPELL_SHROUDED), uint32(SPELL_INTO_THE_SMOKE),
                uint32(SPELL_FLURRY_BLADES) })
            me->RemoveAurasDueToSpell(spell);
        if (me->IsAlive() && !won && _baseHealth && me->GetMaxHealth() != _baseHealth)
            SetCreatureHealth(me, _baseHealth);
        if (me->IsAlive())
            me->SetReactState(REACT_AGGRESSIVE);    // the run out's passive
        _queue.Reset();
        _halfLatch.Clear();
        _packageLatch.Clear();
        _arena.Reset();
        _engaged = false;
        _runOutPending = false;
        _runningOut = false;
        _runOutUntil = 0;
        _clockMs = 0;
        _mode = Mode::Normal;
        _rallyDueMs = _smokeDueMs = _flurryDueMs = _dashDueMs = 0;
        _nextMarkMs = Tune::kMarkFirstMs;
        _rallyEndsAt = 0;
        _rallyBarDueMs = 0;
        _rallyLast = false;
        _bombDropAt = 0;
        _rallies = _markCasts = _flurries = _dashes = _ambushes = 0;
        _cloudSerial = 0;
        _stopSerial = 0;
        _smokePollMs = _rioterPollMs = _reassertMs = 0;
        _shrouded = false;
        _flurryOn = false;
        _dashOn = false;
        _ambushCeilingLogged = false;
        _quietSummon = false;
        _rescuedMask = 0;
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::CastQueue _queue;
    std::unique_ptr<BazilHardMode> _package;
    ThresholdLatch _halfLatch;
    ThresholdLatch _packageLatch;
    std::vector<CloudLive> _clouds;
    std::vector<StrikeLive> _strikes;
    std::vector<RioterLive> _rioters;
    std::vector<StoppedRioter> _stopped;
    uint32 _holdDoorYelledRally = 0;    // PT1: the Rally whose door duel the guard already yelled for
    std::vector<GuardStrike> _guardStrikes;
    std::vector<MechanicHandle> _tracked;
    std::optional<FlurryLive> _flurry;
    std::optional<DashLive> _dash;
    Mode _mode = Mode::Normal;
    uint64 _clockMs = 0;                // ms since the pull: every timer of the fight
    uint64 _runOutUntil = 0;
    uint64 _rallyDueMs = 0;
    uint64 _smokeDueMs = 0;
    uint64 _flurryDueMs = 0;
    uint64 _dashDueMs = 0;
    uint64 _nextMarkMs = Tune::kMarkFirstMs;
    uint64 _rallyEndsAt = 0;
    uint64 _rallyBarDueMs = 0;     // the regular Rally's due time before the bar in flight advanced it
    uint64 _bombDropAt = 0;
    uint32 _baseHealth = 0;
    uint32 _rescuedMask = 0;
    uint32 _generation = 0;
    uint32 _rallies = 0;
    uint32 _markCasts = 0;
    uint32 _flurries = 0;
    uint32 _dashes = 0;
    uint32 _ambushes = 0;
    uint32 _cloudSerial = 0;
    uint32 _stopSerial = 0;
    uint32 _smokePollMs = 0;
    uint32 _rioterPollMs = 0;
    uint32 _reassertMs = 0;
    bool _engaged = false;
    bool _runOutPending = false;
    bool _runningOut = false;
    bool _rallyLast = false;
    bool _shrouded = false;
    bool _flurryOn = false;             // the Flurry's beat runs (heroic from the pull, normal below 50%)
    bool _dashOn = false;               // the dashes' beat runs (the same)
    bool _ambushCeilingLogged = false;
    bool _quietSummon = false;
};

// The Stockade Rioter (301526): melees what it is given; Bazil drives everything else (Riled, the ambush, the door's
// stop). It neither calls nor answers assistance (the trash beyond the hall's doors stays out of the fight).
struct npc_stockade_rioter : public ScriptedAI
{
    explicit npc_stockade_rioter(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        StockadeRework::NoAssist(me);
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// BazilFight.h's registry.
namespace StockadeBazil
{
    void RegisterBazilHardMode(BazilHardModeFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<BazilHardMode> CreateBazilHardMode(BazilFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    bool BazilHardModeRegistered()
    {
        return static_cast<bool>(Factory());
    }

    BazilFight* FindBazilFight(Map* map)
    {
        InstanceMap* instanceMap = map ? map->ToInstanceMap() : nullptr;
        InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
        if (!script || map->GetId() != kMapStockade)
            return nullptr;
        Creature* boss = map->GetCreature(script->GetGuidData(kGuidBossBase + BOSS_BAZIL));
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_bazil_thredd_rework*>(boss->AI());
        return ai && ai->Engaged() ? ai : nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest stockade bazil <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_bazil_thredd_rework* BazilAI(ChatHandler* handler)
    {
        Creature* boss = StockadeTest::FindBoss(handler, NPC_BAZIL);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_bazil_thredd_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Bazil Thredd is not running boss_bazil_thredd_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_bazil_thredd_rework::TestMechanic mechanic, char const* what)
    {
        boss_bazil_thredd_rework* ai = BazilAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Bazil Thredd: {} fired.", what);
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return StockadeTest::ShowBossInfo(handler, NPC_BAZIL, BOSS_BAZIL);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_bazil_thredd_rework* ai = BazilAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Bazil Thredd: {}", ai->TestState());
        return true;
    }

    bool HandleRally(ChatHandler* handler)
    {
        return Fire(handler, boss_bazil_thredd_rework::TestMechanic::Rally, "the Rally (BT1: Riled, then a wave)");
    }

    bool HandleSmoke(ChatHandler* handler)
    {
        return Fire(handler, boss_bazil_thredd_rework::TestMechanic::Smoke,
            "the Smoke Bomb (BT2: a cloud at his feet)");
    }

    bool HandleDash(ChatHandler* handler)
    {
        return Fire(handler, boss_bazil_thredd_rework::TestMechanic::Dash, "a dash into the nearest cloud (BT3)");
    }

    bool HandleMarks(ChatHandler* handler)
    {
        return Fire(handler, boss_bazil_thredd_rework::TestMechanic::Marks, "Out of the Smoke (BT4, the next cast)");
    }

    bool HandleFlurry(ChatHandler* handler)
    {
        return Fire(handler, boss_bazil_thredd_rework::TestMechanic::Flurry, "the Flurry (BT6)");
    }

    bool HandleAmbush(ChatHandler* handler)
    {
        return Fire(handler, boss_bazil_thredd_rework::TestMechanic::Ambush, "a rioter's ambush (BT5, heroic)");
    }

    // `.dbtest stockade bazil cloud`: a cloud under the GM (in his fight).
    bool HandleCloud(ChatHandler* handler)
    {
        boss_bazil_thredd_rework* ai = BazilAI(handler);
        Player* gm = handler->GetPlayer();
        if (!ai || !gm)
            return false;
        std::string const error = ai->TestCloud(gm->GetPosition());
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Bazil Thredd: a smoke cloud under you.");
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "rally",  HandleRally,  SEC_GAMEMASTER, Console::No },
            { "smoke",  HandleSmoke,  SEC_GAMEMASTER, Console::No },
            { "dash",   HandleDash,   SEC_GAMEMASTER, Console::No },
            { "marks",  HandleMarks,  SEC_GAMEMASTER, Console::No },
            { "flurry", HandleFlurry, SEC_GAMEMASTER, Console::No },
            { "ambush", HandleAmbush, SEC_GAMEMASTER, Console::No },
            { "cloud",  HandleCloud,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_bazil_thredd_rework()
{
    RegisterDungeonReworkCreatureAI(boss_bazil_thredd_rework, StockadeRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_stockade_rioter, StockadeRework::kInstanceScriptName);
    StockadeTest::RegisterBoss("bazil", TestCommands());
}
