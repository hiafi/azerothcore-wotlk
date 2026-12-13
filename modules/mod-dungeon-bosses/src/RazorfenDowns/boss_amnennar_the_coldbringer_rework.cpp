/*
 * mod-dungeon-bosses, Razorfen Downs D6: Amnennar the Coldbringer (7358) on the summit (handoff section 3.5 D6 digest,
 * 3.6, 3.8, 3.9 row 7; build spec docs/dungeons/razorfen-downs-rework.md "Amnennar the Coldbringer"). The pure half
 * (numbers, stages, picks) is AmnennarLogic.h; the hard mode's hooks are AmnennarFight.h (D6H's The Long Cold).
 *
 *   slot      SLOT_AMNENNAR (3); ScriptName boss_amnennar_the_coldbringer_rework (bound by
 *             source/npcs/razorfen_downs/amnennar_the_coldbringer.py with npc_rfd_frost_spectre_rework on 8585)
 *   numbers   RazorfenDownsRework::Health::kAmnennar; every other number is AmnennarLogic.h Tune / NumbersFor
 *   spells    kSpellsAmnennar 221900-221926 used (AmnennarLogic.h AmnennarSpells); creatures 301989 (storm) and
 *             301991 (Death and Decay stalker); 301990 is free (user #47 B: the shadow turn is an aura and a look swap)
 *   tags      1150-1159 (AmnennarLogic.h AmnennarTags; G1 gates 1150-1153, groups 1154-1155)
 *
 * Two clocks: `_fightMs` since the pull (always running: the heroic spectre trickle, Death and Decay lives, the
 * lances), `_now` his cast clock (stands still while the hard mode holds him: Frostbolt, the shadow casts, Wrath,
 * Frost Armor, Blizzard, Death and Decay). Spectres glow and nova on the kit's Roamers (`_spectres`); storms chase
 * their mark on a second Roamers (`_storms`, no glow), then end (normal) or drift for the fight (heroic).
 * `.dbtest rfd amnennar info|state|spectre|storm|decay|shadow` fires one on demand.
 * The Long Cold (R-1-C M-1, the spec "he cannot see the ramp"): a player the package has on the climb (OnClimb) is
 * never his pick, his Volley's or Frostbolt's target or the spot of a Death and Decay (it waits), and every summit
 * shape excludes the climb's aura and keeps the summit's height band (Tune::kSummitZToleranceYd). The package's caps
 * (Numbers().maxLiveDecays, maxDriftingStorms) end the oldest Death and Decay or drifting storm.
 * Mirrored stock code (AGENTS.md credit rule): none (the stock spells are copied by id in dbc-tools, rule 84).
 */

#include "AmnennarFight.h"
#include "AmnennarLogic.h"
#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "DungeonKitRoamers.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <array>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using namespace Amnennar;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using Amnennar::kKey;

namespace
{
    constexpr uint64 kNever = std::numeric_limits<uint64>::max();
    constexpr uint32 kShadowCheckMs = 500;          // a spectre inside a live Death and Decay: checked this often
    constexpr float kWrathReachYd = 10.f;           // Amnennar's Wrath 221907's range (the push)
    constexpr uint32 kClimbRetryMs = 1000;          // his target on the climb (M-1): Frostbolt and Death and Decay wait

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    // Rule 86: every bar on the kit's latch. All three are the kick (Frostbolt the lowest priority); none retries.
    constexpr DungeonKit::BarSpec kFrostboltBar{ .spell = SPELL_FROSTBOLT, .tag = BAR_FROSTBOLT, .name = "frostbolt",
        .kickable = true, .retryMs = 1000 };
    constexpr DungeonKit::BarSpec kShadowBoltBar{ .spell = SPELL_SHADOW_BOLT, .tag = BAR_SHADOW_BOLT,
        .name = "shadow-bolt", .kickable = true, .retryMs = 1000 };
    constexpr DungeonKit::BarSpec kVolleyBar{ .spell = SPELL_VOLLEY, .tag = BAR_VOLLEY, .name = "shadow-bolt-volley",
        .kickable = true, .retryMs = 1000 };

    // The auras D6 leaves on players: every exit takes them off.
    constexpr std::array<uint32, 6> kPlayerAuras{ SPELL_FROZEN, SPELL_BLIZZARD_MARK, SPELL_STORM_CHILL,
        SPELL_FROST_ARMOR_CHILL, SPELL_FROSTBOLT_SLOW, SPELL_GRAVE_ROT };

    bool Hittable(Player const* player, Creature const* me)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster()
            && player->GetMap() == me->GetMap();
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// AM1 the Frost Spectre (8585): untargetable, passive; its walk and glow are the boss's Roamers.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_rfd_frost_spectre_rework : public ScriptedAI
{
    explicit npc_rfd_frost_spectre_rework(Creature* creature) : ScriptedAI(creature) { }

    void InitializeAI() override
    {
        Passive();
    }

    void Reset() override
    {
        Passive();
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }      // never walks home: the Roamers move it

    void UpdateAI(uint32 /*diff*/) override
    {
        RazorfenDownsRework::NoAssist(me);      // rule 29: never calls for help, never answers
    }

private:
    // The template carries the same flags (amnennar_the_coldbringer.py); a heroic template might not.
    void Passive()
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        me->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        me->SetImmuneToAll(true);
    }
};

struct boss_amnennar_the_coldbringer_rework : public BossAI, public AmnennarRework::AmnennarFight
{
    explicit boss_amnennar_the_coldbringer_rework(Creature* creature)
        : BossAI(creature, SLOT_AMNENNAR), _arena(ArenaFor(SLOT_AMNENNAR), LeashOptions(kKey)),
          _room(ArenaFor(SLOT_AMNENNAR)), _clean(SLOT_AMNENNAR)
    {
        DungeonKit::RoamSpec spectres;
        spectres.arena = &_room;
        spectres.clean = &_clean;
        spectres.speed = Tune::kSpectreSpeed;
        spectres.floorDeltaYd = Tune::kSpectreFloorDeltaYd;
        spectres.periodMs = Tune::kNovaPeriodMs;
        spectres.glowMs = Tune::kNovaGlowMs;
        spectres.glowSpell = SPELL_SPECTRE_GLOW;
        spectres.onGlow = [this](Unit* /*owner*/, Creature* spectre) { return OnSpectreGlow(spectre); };
        spectres.onFire = [this](Unit* /*owner*/, Creature* spectre) { SpectreNovaLook(spectre, KindOf(spectre)); };
        spectres.logPrefix = "razorfen-downs-build amnennar spectres";
        _spectres.Configure(std::move(spectres));

        DungeonKit::RoamSpec storms;
        storms.arena = &_room;
        storms.clean = &_clean;
        storms.speed = Tune::kSpectreSpeed;
        storms.floorDeltaYd = Tune::kSpectreFloorDeltaYd;
        storms.onChaseEnd = [this](Unit* /*owner*/, Creature* storm) { OnStormChaseEnd(storm); };
        storms.logPrefix = "razorfen-downs-build amnennar storms";
        _storms.Configure(std::move(storms));
    }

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
        _now = 0;
        _heroic = DungeonKit::IsHeroicMap(me);
        _numbers = NumbersFor(_heroic);
        _frostboltAt = Tune::kFrostboltFirstMs;
        _wrathAt = Tune::kWrathFirstMs;
        _blizzardAt = Tune::kBlizzardFirstMs;
        _armorAt = Tune::kFrostArmorEveryMs;
        _live = true;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_AMNENNAR;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        me->CastSpell(me, SPELL_FROST_ARMOR, true);
        Talk(YELL_AGGRO);
        // The hard mode (section 3.7): the instance decided at the slot's IN_PROGRESS (inside BossAI's engage).
        _hardMode = instance && instance->GetData(DATA_LONG_COLD_PULL) != 0;
        if (_hardMode)
        {
            _package = AmnennarRework::CreateAmnennarHardMode(*this);
            if (_package)
                _package->OnEngage(*this);
            else
                DungeonKit::LogMechanic(kLogDungeon, kKey, "longcold", "no-package");
        }
        Describe();
        OnBossPull(me, kKey, _hardMode);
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
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("killer={} spectres={} storms={}",
            killer ? killer->GetName() : "none", _spectresMade, _stormsMade));
        Cleanup(true);
        BossAI::JustDied(killer);
    }

    // Spectres and stalkers are scenery: never zoned into the fight (BossAI::JustSummoned would). The package's units
    // ask for it through Summon's `zoneInCombat`.
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
    }

    void KilledUnit(Unit* victim) override
    {
        if (victim && victim->IsPlayer())
            Talk(SAY_KILL);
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

    // AM5 Frost Armor: a melee attacker is slowed while the armor holds (a purge takes the armor).
    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        BossAI::DamageTaken(attacker, damage, type, mask);
        if (!_live || !attacker || attacker == me || type != DIRECT_DAMAGE || !(mask & SPELL_SCHOOL_MASK_NORMAL)
            || !me->HasAura(SPELL_FROST_ARMOR) || !attacker->IsWithinMeleeRange(me))
            return;
        if (Aura* chill = me->AddAura(SPELL_FROST_ARMOR_CHILL, attacker))
            chill->SetDuration(int32(Tune::kFrostArmorChillMs));
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenDownsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))           // every tick, before any gate (rule 86)
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        _spectres.Update(me, diff);
        _storms.Update(me, diff);
        UpdateMarks();
        UpdateTrickle();
        UpdateDecays();
        UpdateShadowTurns(diff);
        UpdateLances();
        UpdatePendingStorms();

        if (!_held)
        {
            _now += diff;
            UpdateCasts();
        }
        if (_package)
            _package->OnUpdate(*this, diff);
        if (!_held && !_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AmnennarFight (AmnennarFight.h): what D6 offers the hard mode package
    // ----------------------------------------------------------------------------------------------------------------
    Creature* Boss() override { return me; }
    InstanceScript* Instance() override { return instance; }
    bool Heroic() const override { return DungeonKit::IsHeroicMap(me); }
    bool HardMode() const override { return _hardMode; }
    uint64 ClockMs() const override { return _fightMs; }
    DungeonKit::ArenaGuard* Guard() override { return &_arena; }
    bool Live() const { return me->IsAlive() && me->IsInCombat(); }

    Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs, bool zoneInCombat) override
    {
        Creature* summon = me->SummonCreature(entry, at, despawnMs ? TEMPSUMMON_TIMED_DESPAWN
            : TEMPSUMMON_MANUAL_DESPAWN, despawnMs);
        if (!summon)
            return nullptr;
        _summons.Add(summon);
        if (zoneInCombat)
            summon->SetInCombatWithZone();
        return summon;
    }

    void Track(BossMechanics::MechanicHandle handle) override
    {
        if (handle)
            _handles.push_back(handle);
    }

    void Log(char const* mechanic, std::string const& detail) override
    {
        LogFiring(me, kKey, mechanic, uint32(_fightMs), detail);
    }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        if (!me->IsInWorld())
            return out;
        for (MapReference const& ref : me->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource(); Hittable(player, me))
                out.push_back(player);
        return out;
    }

    AmnennarNumbers& Numbers() override { return _numbers; }
    uint32 RefFlatOn(Unit const* target, float pct) override { return DungeonKit::RefFlatOn(me, target, pct); }
    void Say(uint8 group, WorldObject const* target) override { Talk(group, target); }
    Stage CurrentStage() const override { return StageFor(me->GetHealthPct()); }

    void Hold(bool on, char const* why) override
    {
        if (on == _held)
            return;
        _held = on;
        Log("hold", Acore::StringFormat("{} why={}", on ? "on" : "off", why ? why : "-"));
        if (on)
        {
            _bars.Cancel(me);
            me->InterruptNonMeleeSpells(false);
            me->SetCombatMovement(false);
            me->StopMoving();
            me->GetMotionMaster()->MoveIdle();
            ReleaseStorms();
            if (!_lances.empty() || !_flights.empty())
                Log("lances-dropped", Acore::StringFormat("queued={} flying={}", _lances.size(), _flights.size()));
            _lances.clear();
            _flights.clear();
            return;
        }
        me->SetCombatMovement(true);
        if (Unit* victim = me->GetVictim())
            me->GetMotionMaster()->MoveChase(victim);
    }

    bool Held() const override { return _held; }
    uint32 SpectreCount() const override { return uint32(_spectres.Size()); }

    MechanicHandle SpectreNova(Creature* spectre, SpectreKind kind, float radiusYd, float pct, uint32 tag, bool lance,
        BossMechanics::SpotBounds const* bounds) override
    {
        if (!spectre || !spectre->IsInWorld())
            return {};
        bool const shadow = kind == SpectreKind::Shadow;
        ObjectGuid const boss = me->GetGUID();
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(static_cast<Unit const*>(spectre)), radiusYd,
            Ms(Tune::kNovaGlowMs));
        ref.Damage(pct).TankDamage(pct).Weakened().Spell(shadow ? SPELL_SHADOW_NOVA_HIT : SPELL_NOVA_HIT)
            .Within(bounds ? *bounds : FloorBounds(SLOT_AMNENNAR)).ZTolerance(Tune::kSummitZToleranceYd).Tag(tag);
        if (!bounds)
            ExcludeClimbers(ref);   // a summit spectre's nova (the ramp's are the climb's own)
        if (shadow)
            ref.OnHit([boss](Unit* hit)
            {
                if (auto* ai = AiOf(hit, boss))
                    ai->GraveRot(hit);
            });
        else
        {
            ref.Rider(SPELL_FROZEN);
            if (lance)
                ref.OnHit([boss](Unit* hit)
                {
                    if (auto* ai = AiOf(hit, boss))
                        ai->QueueLance(hit);
                });
        }
        return ref.Handle();
    }

    void SpectreNovaLook(Creature* spectre, SpectreKind kind) override
    {
        if (spectre && spectre->IsInWorld())
            spectre->CastSpell(spectre, kind == SpectreKind::Shadow ? SPELL_SHADOW_NOVA_LOOK : SPELL_NOVA_LOOK, true);
    }

    uint32 SpectreGlowSpell() const override { return SPELL_SPECTRE_GLOW; }

    void RefreshDescriptors() override
    {
        Describe();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest rfd amnennar` entry points
    // ----------------------------------------------------------------------------------------------------------------
    enum class TestMechanic : uint8
    {
        Spectre,
        Storm,
        Decay,
        Shadow,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged() || !_live)
            return "Amnennar must be in combat (the fight's clocks and his threat list drive every firing).";
        switch (mechanic)
        {
            case TestMechanic::Spectre:
                if (!SpawnSpectre("test"))
                    return "No spectre (no floor spot, or the summon was refused).";
                break;
            case TestMechanic::Storm:
                if (!StartBlizzard("test"))
                    return "No storm: nobody but his target to mark.";
                break;
            case TestMechanic::Decay:
                if (!StartDecay("test"))
                    return "No Death and Decay: he has no target, or his target is on the climb.";
                break;
            case TestMechanic::Shadow:
            {
                std::vector<ObjectGuid> const guids = _spectres.Guids();
                for (ObjectGuid const& g : guids)
                {
                    Creature* spectre = me->GetMap()->GetCreature(g);
                    if (spectre && KindOf(spectre) == SpectreKind::Frost)
                    {
                        TurnShadow(spectre, "test");
                        return {};
                    }
                }
                return "No frost spectre to turn (`.dbtest rfd amnennar spectre` first).";
            }
        }
        return {};
    }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s cast-t={}s heroic={} hard={} held={} hp={:.1f} stage={} spectres={} "
            "storms={} decays={} lances={}/{} made: spectres={} storms={} decays={} lances={} saved={} bar={} kicks={}",
            _fightMs / 1000, _now / 1000, _heroic ? 1 : 0, _hardMode ? 1 : 0, _held ? 1 : 0, me->GetHealthPct(),
            StageName(StageFor(me->GetHealthPct())), _spectres.Size(), _storms.Size(), _decays.size(), _lances.size(),
            _flights.size(), _spectresMade, _stormsMade, _decaysMade, _lancesLanded, _lancesSaved, _bars.Name(),
            _bars.Kicks());
    }

    std::string PackageState() const
    {
        return _package ? _package->Describe() : std::string();
    }

private:
    struct Storm
    {
        ObjectGuid mark;
        MechanicHandle damage;
        MechanicHandle flee;
        uint64 chaseAt = kNever;        // _fightMs: the 2 s warning ends, the chase starts
        bool chasing = false;           // past its warning (chasing, drifting or ended)
        bool drifting = false;          // no mark any more: heroic after its chase, or released by a hold
        uint32 seq = 0;                 // the order made (the oldest drifting storm ends first at a cap)
    };

    struct Decay
    {
        ObjectGuid stalker;
        Vec2 at;
        MechanicHandle circle;
        uint64 liveAt = 0;              // _fightMs
        uint64 endAt = kNever;          // _fightMs (kNever: the fight)
    };

    struct Lance
    {
        ObjectGuid player;
        uint64 at = 0;                  // _fightMs: thrown (queued) or lands (flying)
    };

    static boss_amnennar_the_coldbringer_rework* AiOf(Unit* hit, ObjectGuid boss)
    {
        if (!hit || !hit->IsInWorld())
            return nullptr;
        Creature* c = ObjectAccessor::GetCreature(*hit, boss);
        return c && c->IsAIEnabled ? dynamic_cast<boss_amnennar_the_coldbringer_rework*>(c->AI()) : nullptr;
    }

    // ---- The Long Cold's climb (R-1-C M-1) --------------------------------------------------------------------------

    // A player the hard mode package has on the climb: never his summit kit's.
    bool OnClimb(Unit const* unit) const
    {
        Player const* player = unit ? unit->ToPlayer() : nullptr;
        return player && _package && _package->OnClimb(player);
    }

    // A summit shape: the summit's height band, and never a climber (the package's climb aura).
    void SummitShape(MechanicRef& ref) const
    {
        ref.ZTolerance(Tune::kSummitZToleranceYd);
        ExcludeClimbers(ref);
    }

    void ExcludeClimbers(MechanicRef& ref) const
    {
        uint32 const aura = _package ? _package->ClimbAura() : 0;
        if (!aura)
            return;
        BossMechanics::Eligibility who;
        who.excludeAuras.push_back(aura);
        ref.Eligible(who);
    }

    // ---- AM1 the spectres -------------------------------------------------------------------------------------------

    SpectreKind KindOf(Creature const* spectre) const
    {
        auto it = spectre ? _shadowUntil.find(spectre->GetGUID()) : _shadowUntil.end();
        return it != _shadowUntil.end() && it->second > _fightMs ? SpectreKind::Shadow : SpectreKind::Frost;
    }

    MechanicHandle OnSpectreGlow(Creature* spectre)
    {
        if (!_live)
            return {};
        SpectreKind const kind = KindOf(spectre);
        bool const shadow = kind == SpectreKind::Shadow;
        float const pct = shadow ? _numbers.shadowNovaPct : _numbers.novaPct;
        uint32 const tag = shadow ? TAG_SHADOW_NOVA : (_heroic ? TAG_NOVA_HEROIC : TAG_NOVA);
        return SpectreNova(spectre, kind, _numbers.novaYd, pct, tag, true, nullptr);
    }

    bool SpawnSpectre(char const* why)
    {
        DungeonKit::FloorSpotRules rules;
        rules.near = DungeonKit::PlaneOf(me);
        rules.minRange = Tune::kSpectreSpawnMinYd;
        rules.maxRange = 25.f;
        rules.minFromAway = Tune::kSpectreSpawnMinYd;
        for (Player* player : FightPlayers())
            rules.awayFrom.push_back(DungeonKit::PlaneOf(player));
        DungeonKit::FloorProbe probe;
        probe.z = me->GetPositionZ();
        probe.zBand = 3.f;
        std::optional<Position> spot = DungeonKit::PickFloorSpot(me, &_room, rules, probe);
        if (!spot)
        {
            Log("spectre-refused", Acore::StringFormat("why={} no floor spot", why));
            return false;
        }
        Creature* spectre = Summon(NPC_SPECTRE, *spot, 0, false);
        if (!spectre)
        {
            Log("spectre-refused", Acore::StringFormat("why={} summon", why));
            return false;
        }
        spectre->SetDisplayId(kDisplayFrostSpectre);
        if (!_spectres.Add(me, spectre))
        {
            spectre->DespawnOrUnsummon();
            Log("spectre-refused", Acore::StringFormat("why={} roamers", why));
            return false;
        }
        ++_spectresMade;
        Log("spectre", Acore::StringFormat("why={} at={:.1f},{:.1f} count={} nova={:.0f}yd/{:.0f}%", why,
            spot->GetPositionX(), spot->GetPositionY(), _spectres.Size(), _numbers.novaYd, _numbers.novaPct));
        return true;
    }

    void SpawnSpectres(uint32 n, char const* why)
    {
        for (uint32 i = 0; i < n; ++i)
            SpawnSpectre(why);
    }

    void UpdateMarks()
    {
        for (HealthMark mark : MarksDue(me->GetHealthPct(), _marks))
        {
            _marks |= mark;
            switch (mark)
            {
                case MARK_70:
                    Talk(YELL_70);
                    _decayAt = _now + Tune::kDecayAfterMarkMs;
                    _shadowAt = _now + Tune::kShadowAfterMarkMs;
                    Log("mark-70", Acore::StringFormat("decay-in={}ms shadow-in={}ms volley={}",
                        Tune::kDecayAfterMarkMs, Tune::kShadowAfterMarkMs, _numbers.volley ? 1 : 0));
                    break;
                case MARK_55:
                    Talk(YELL_SUMMON_55);
                    Talk(EMOTE_WRAITHS);
                    SpawnSpectres(SpectresAt(mark, _numbers), "mark-55");
                    break;
                case MARK_30:
                    Talk(YELL_SUMMON_30);
                    Talk(EMOTE_WRAITHS);
                    SpawnSpectres(SpectresAt(mark, _numbers), "mark-30");
                    if (_numbers.trickleEveryMs)
                        _trickleAt = _fightMs + _numbers.trickleEveryMs;
                    break;
            }
        }
    }

    // Heroic: one more every 20 s after 30%, no cap, on the fight's clock (it runs through a hold).
    void UpdateTrickle()
    {
        if (_trickleAt == kNever || _fightMs < _trickleAt)
            return;
        SpawnSpectre("trickle");
        uint32 const every = _numbers.trickleEveryMs;
        _trickleAt = every ? NextBeat(_trickleAt, _fightMs, every) : kNever;
    }

    // AM6 heroic: a spectre inside a live Death and Decay turns to shadow for 20 s.
    void UpdateShadowTurns(uint32 diff)
    {
        _shadowCheckMs += diff;
        if (_shadowCheckMs < kShadowCheckMs)
            return;
        _shadowCheckMs = 0;
        for (auto it = _shadowUntil.begin(); it != _shadowUntil.end();)
        {
            if (it->second > _fightMs)
            {
                ++it;
                continue;
            }
            if (Creature* spectre = me->GetMap()->GetCreature(it->first); spectre && spectre->IsAlive())
            {
                spectre->SetDisplayId(kDisplayFrostSpectre);
                spectre->RemoveAurasDueToSpell(SPELL_SHADOW_TURN);
                Log("shadow-end", Acore::StringFormat("spectre={}", it->first.GetCounter()));
            }
            it = _shadowUntil.erase(it);
        }
        if (!_numbers.shadowSpectres || _decays.empty())
            return;
        std::vector<DecayView> views;
        for (Decay const& d : _decays)
            views.push_back({ d.at, _fightMs >= d.liveAt && _fightMs < d.endAt });
        for (ObjectGuid const& g : _spectres.Guids())
        {
            Creature* spectre = me->GetMap()->GetCreature(g);
            if (!spectre || KindOf(spectre) == SpectreKind::Shadow)
                continue;
            if (InsideLiveDecay(DungeonKit::PlaneOf(spectre), views, Tune::kDecayRadiusYd))
                TurnShadow(spectre, "decay");
        }
    }

    void TurnShadow(Creature* spectre, char const* why)
    {
        _shadowUntil[spectre->GetGUID()] = _fightMs + Tune::kShadowTurnMs;
        spectre->SetDisplayId(kDisplayShadowSpectre);
        if (Aura* turn = me->AddAura(SPELL_SHADOW_TURN, spectre))
            turn->SetDuration(int32(Tune::kShadowTurnMs));
        Log("shadow-turn", Acore::StringFormat("why={} spectre={} for={}ms nova={:.0f}% rot={:.0f}%", why,
            spectre->GetGUID().GetCounter(), Tune::kShadowTurnMs, _numbers.shadowNovaPct, _numbers.graveRotPct));
    }

    // AM6 the Shadow Nova's rider: Grave Rot, Numbers().graveRotPct over 10 s (a script-exact tick each second).
    void GraveRot(Unit* hit)
    {
        Player* player = hit ? hit->ToPlayer() : nullptr;
        if (!_live || !Hittable(player, me))
            return;
        uint32 const ticks = std::max<uint32>(Tune::kGraveRotMs / 1000, 1);
        int32 const perTick = int32(std::max<uint32>(RefFlatOn(player, _numbers.graveRotPct / float(ticks)), 1));
        me->CastCustomSpell(player, SPELL_GRAVE_ROT, &perTick, nullptr, nullptr, true);
    }

    // ---- AM2 Shatter ------------------------------------------------------------------------------------------------

    void QueueLance(Unit* hit)
    {
        Player* player = hit ? hit->ToPlayer() : nullptr;
        if (!_live || _held || !player)
            return;
        _lances.push_back({ player->GetGUID(), _fightMs + Tune::kLanceDelayMs });
    }

    void UpdateLances()
    {
        if (!_lances.empty())
        {
            std::vector<Lance> due;
            auto split = std::stable_partition(_lances.begin(), _lances.end(),
                [this](Lance const& l) { return l.at > _fightMs; });
            due.assign(split, _lances.end());
            _lances.erase(split, _lances.end());
            for (Lance const& l : due)
            {
                Player* player = ObjectAccessor::GetPlayer(*me, l.player);
                if (!Hittable(player, me) || !player->HasAura(SPELL_FROZEN))
                {
                    ++_lancesSaved;
                    Log("lance-saved", Acore::StringFormat("player={} (no longer Frozen at the throw)",
                        player ? player->GetName() : "gone"));
                    continue;
                }
                me->CastSpell(player, SPELL_ICE_LANCE, true);
                uint32 const flight = LanceFlightMs(me->GetDistance(player));
                _flights.push_back({ l.player, _fightMs + flight });
            }
        }
        if (_flights.empty())
            return;
        std::vector<Lance> landing;
        auto split = std::stable_partition(_flights.begin(), _flights.end(),
            [this](Lance const& l) { return l.at > _fightMs; });
        landing.assign(split, _flights.end());
        _flights.erase(split, _flights.end());
        for (Lance const& l : landing)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, l.player);
            if (!Hittable(player, me) || !player->HasAura(SPELL_FROZEN))
            {
                ++_lancesSaved;
                Log("lance-saved", Acore::StringFormat("player={} (freed in flight)",
                    player ? player->GetName() : "gone"));
                continue;
            }
            DungeonKit::RegistryHitSpec spec;
            spec.pct = _numbers.lancePct;
            spec.tankPct = _numbers.lancePct;
            spec.school = SPELL_SCHOOL_FROST;
            spec.spellId = SPELL_ICE_LANCE_HIT;
            spec.weakened = false;
            spec.tag = TAG_ICE_LANCE;
            DungeonKit::RegistryHit(me, GuidSet{ l.player }, spec);
            ++_lancesLanded;
            Log("lance", Acore::StringFormat("player={} pct={:.0f}", player->GetName(), _numbers.lancePct));
        }
    }

    // ---- AM3 Blizzard -----------------------------------------------------------------------------------------------

    bool StartBlizzard(char const* why)
    {
        std::vector<Player*> players = FightPlayers();
        Unit const* victim = me->GetVictim();
        std::vector<PlayerView> views;
        for (Player* p : players)
        {
            PlayerView v;
            v.guid = p->GetGUID().GetRawValue();
            v.victim = p == victim;
            v.held = p->HasAura(SPELL_FROZEN) || p->HasUnitState(UNIT_STATE_ROOT);
            v.marked = p->HasAura(SPELL_BLIZZARD_MARK);
            v.climbing = OnClimb(p);
            v.distYd = me->GetDistance(p);
            views.push_back(v);
        }
        std::vector<std::size_t> const picks = StormCandidates(views, Tune::kCastRangeYd);
        if (picks.empty())
        {
            Log("blizzard-skipped", Acore::StringFormat("why={} nobody but his target", why));
            return false;
        }
        Player* mark = players[picks[urand(0, uint32(picks.size()) - 1)]];
        Creature* storm = Summon(NPC_STORM, mark->GetPosition(), 0, false);
        if (!storm)
        {
            Log("blizzard-refused", "summon");
            return false;
        }
        storm->CastSpell(storm, SPELL_STORM_LOOK, true);
        if (Aura* aura = me->AddAura(SPELL_BLIZZARD_MARK, mark))
            aura->SetDuration(int32(Tune::kBlizzardWarnMs + Tune::kBlizzardChaseMs));
        Talk(EMOTE_BLIZZARD, mark);
        bool const linger = _numbers.stormsLinger;
        uint32 const lastMs = linger ? Tune::kFightLongMs : Tune::kBlizzardChaseMs;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(static_cast<Unit const*>(storm)),
            Tune::kStormRadiusYd, Ms(Tune::kBlizzardWarnMs));
        ref.Persistent(Ms(lastMs), Ms(Tune::kStormTickMs)).Damage(_numbers.stormPct).TankDamage(_numbers.stormPct)
            .Spell(SPELL_STORM_HIT).Rider(SPELL_STORM_CHILL).Within(FloorBounds(SLOT_AMNENNAR)).Tag(TAG_BLIZZARD);
        SummitShape(ref);
        Storm s;
        s.mark = mark->GetGUID();
        s.seq = ++_stormSeq;
        s.damage = ref.Handle();
        s.chaseAt = _fightMs + Tune::kBlizzardWarnMs;
        _stormInfo[storm->GetGUID()] = s;
        ++_stormsMade;
        Log("blizzard", Acore::StringFormat("why={} mark={} radius={:.0f} pct={:.0f} chase={}ms then={}", why,
            mark->GetName(), Tune::kStormRadiusYd, _numbers.stormPct, Tune::kBlizzardChaseMs,
            linger ? "drift" : "end"));
        return true;
    }

    // The 2 s warning over: the storm takes up its mark (or drifts at once under a hold or with the mark gone).
    void UpdatePendingStorms()
    {
        for (auto& [guid, s] : _stormInfo)
        {
            if (s.chasing || _fightMs < s.chaseAt)
                continue;
            s.chasing = true;
            Creature* storm = me->GetMap()->GetCreature(guid);
            if (!storm || !storm->IsAlive())
                continue;
            Player* mark = ObjectAccessor::GetPlayer(*me, s.mark);
            DungeonKit::RoamJoin join;
            join.glow = false;
            if (_held || !Hittable(mark, me))
            {
                if (mark)
                    mark->RemoveAurasDueToSpell(SPELL_BLIZZARD_MARK);
                if (!_numbers.stormsLinger && !_held)
                {
                    EndStorm(guid, s, storm, "mark-gone");
                    continue;
                }
                s.drifting = true;
                _storms.Add(me, storm, join);
                continue;
            }
            join.chase = s.mark;
            join.chaseMs = Tune::kBlizzardChaseMs;
            join.chaseSpeed = Tune::kStormSpeed;
            join.after = _numbers.stormsLinger ? DungeonKit::AfterChase::Roam : DungeonKit::AfterChase::End;
            if (!_storms.Add(me, storm, join))
            {
                EndStorm(guid, s, storm, "roamers");
                continue;
            }
            s.flee = RegisterFlee(storm, mark);
        }
        for (auto it = _stormInfo.begin(); it != _stormInfo.end();)
        {
            Creature* storm = me->GetMap()->GetCreature(it->first);
            if (it->second.chasing && (!storm || !storm->IsAlive()))
            {
                CancelHandle(it->second.damage);
                CancelHandle(it->second.flee);
                it = _stormInfo.erase(it);
            }
            else
                ++it;
        }
        CapDriftingStorms();
    }

    // The Long Cold's cap (Numbers().maxDriftingStorms; 0: none): past it the oldest drifting storms end. Checked every
    // tick after the chases and releases (a storm starts drifting inside the Roamers' own update or a hold).
    void CapDriftingStorms()
    {
        std::vector<std::pair<uint32, ObjectGuid>> drifting;
        for (auto const& [guid, s] : _stormInfo)
            if (s.drifting)
                drifting.emplace_back(s.seq, guid);
        uint32 const over = CapOverflow(drifting.size(), _numbers.maxDriftingStorms);
        if (!over)
            return;
        std::sort(drifting.begin(), drifting.end());
        for (uint32 i = 0; i < over; ++i)
        {
            ObjectGuid const guid = drifting[i].second;
            auto it = _stormInfo.find(guid);
            if (it == _stormInfo.end())
                continue;
            _storms.Remove(me, guid);
            EndStorm(guid, it->second, me->GetMap()->GetCreature(guid), "cap");
            _stormInfo.erase(it);
        }
        Log("storm-capped", Acore::StringFormat("ended={} cap={} drifting={}", over, _numbers.maxDriftingStorms,
            drifting.size() - over));
    }

    // The mark's flee circle on its storm (BM-D2's flee: away from the storm, toward the healer and the ranged, in a
    // band off the group). Bots only.
    MechanicHandle RegisterFlee(Creature* storm, Player* mark)
    {
        BossMechanics::Eligibility who;
        who.carriers.insert(mark->GetGUID());
        who.playersOnly = true;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(static_cast<Unit const*>(storm)),
            Tune::kStormRadiusYd, Ms(500));
        ref.Persistent(Ms(Tune::kBlizzardChaseMs), Ms(500)).Eligible(who).NoTelegraph()
            .Flee(BossMechanics::Flee::Spec().TowardRoles(BossMechanics::Flee::kTowardHealer
                | BossMechanics::Flee::kTowardRanged).Band(Tune::kFleeNearYd, Tune::kFleeFarYd))
            .Tag(TAG_BLIZZARD_FLEE);
        return ref.Handle();
    }

    void OnStormChaseEnd(Creature* storm)
    {
        auto it = _stormInfo.find(storm->GetGUID());
        if (it == _stormInfo.end())
            return;
        Storm& s = it->second;
        CancelHandle(s.flee);
        if (Player* mark = ObjectAccessor::GetPlayer(*me, s.mark))
            mark->RemoveAurasDueToSpell(SPELL_BLIZZARD_MARK);
        if (_numbers.stormsLinger)
        {
            s.drifting = true;
            Log("storm-drift", Acore::StringFormat("storm={} drifting={}", storm->GetGUID().GetCounter(),
                _storms.Size()));
            return;
        }
        CancelHandle(s.damage);
        _stormInfo.erase(it);
        Log("storm-end", Acore::StringFormat("storm={}", storm->GetGUID().GetCounter()));
    }

    void EndStorm(ObjectGuid guid, Storm& s, Creature* storm, char const* why)
    {
        CancelHandle(s.damage);
        CancelHandle(s.flee);
        s.chasing = true;
        if (storm)
            storm->DespawnOrUnsummon();
        Log("storm-end", Acore::StringFormat("storm={} why={}", guid.GetCounter(), why));
    }

    // The hold: every storm still chasing lets go of its mark and drifts for the fight.
    void ReleaseStorms()
    {
        for (auto& [guid, s] : _stormInfo)
        {
            if (!s.chasing || s.drifting || !_storms.Contains(guid))
                continue;
            Creature* storm = me->GetMap()->GetCreature(guid);
            if (!storm)
                continue;
            CancelHandle(s.flee);
            if (Player* mark = ObjectAccessor::GetPlayer(*me, s.mark))
                mark->RemoveAurasDueToSpell(SPELL_BLIZZARD_MARK);
            _storms.Remove(me, guid);
            s.drifting = true;
            DungeonKit::RoamJoin join;
            join.glow = false;
            _storms.Add(me, storm, join);
            Log("storm-released", Acore::StringFormat("storm={}", guid.GetCounter()));
        }
    }

    // ---- AM4 Death and Decay ----------------------------------------------------------------------------------------

    bool StartDecay(char const* why)
    {
        Unit* victim = me->GetVictim();
        if (!victim || OnClimb(victim))
            return false;   // M-1: never placed on the ramp (the timer waits for his target to come back)
        // The Long Cold's cap (Numbers().maxLiveDecays; 0: none): the oldest ends as this one comes.
        for (uint32 over = CapOverflow(_decays.size() + 1, _numbers.maxLiveDecays); over && !_decays.empty(); --over)
        {
            Decay& old = _decays.front();
            CancelHandle(old.circle);
            if (Creature* stalker = me->GetMap()->GetCreature(old.stalker))
                stalker->DespawnOrUnsummon();
            Log("decay-capped", Acore::StringFormat("cap={} at={:.1f},{:.1f}", _numbers.maxLiveDecays, old.at.x,
                old.at.y));
            _decays.erase(_decays.begin());
        }
        Position const at = victim->GetPosition();
        uint32 const life = _numbers.decayLifeMs;
        Creature* stalker = Summon(NPC_DECAY, at, DecayStalkerLifeMs(life), false);
        if (stalker)
            stalker->CastSpell(stalker, SPELL_DECAY_LOOK, true);
        MechanicRef ref = Mechanic::Circle(me, at, Tune::kDecayRadiusYd, Ms(Tune::kDecayWarnMs));
        ref.Persistent(Ms(life ? life : Tune::kFightLongMs), Ms(Tune::kDecayTickMs)).Damage(_numbers.decayPct)
            .TankDamage(_numbers.decayPct).Spell(SPELL_DECAY_HIT).Within(FloorBounds(SLOT_AMNENNAR)).Crossable()
            .Tag(TAG_DECAY);
        SummitShape(ref);
        Decay d;
        d.stalker = stalker ? stalker->GetGUID() : ObjectGuid::Empty;
        d.at = DungeonKit::PlaneOf(victim);
        d.circle = ref.Handle();
        d.liveAt = _fightMs + Tune::kDecayWarnMs;
        d.endAt = life ? d.liveAt + life : kNever;
        _decays.push_back(d);
        if (!_decaysMade++)
            Talk(YELL_FIRST_DECAY);
        Log("decay", Acore::StringFormat("why={} under={} radius={:.0f} pct={:.0f} life={}", why, victim->GetName(),
            Tune::kDecayRadiusYd, _numbers.decayPct, life ? Acore::StringFormat("{}ms", life) : "fight"));
        return true;
    }

    void UpdateDecays()
    {
        _decays.erase(std::remove_if(_decays.begin(), _decays.end(),
            [this](Decay const& d) { return d.endAt <= _fightMs; }), _decays.end());
    }

    // ---- AM5 the casts ----------------------------------------------------------------------------------------------

    void UpdateCasts()
    {
        if (!_live)
            return;
        if (_now >= _armorAt)
        {
            _armorAt = _now + Tune::kFrostArmorEveryMs;
            if (!me->HasAura(SPELL_FROST_ARMOR))
            {
                me->CastSpell(me, SPELL_FROST_ARMOR, true);
                Log("frost-armor", "recast");
            }
        }
        if (_now >= _blizzardAt)
        {
            _blizzardAt = NextBeat(_blizzardAt, _now, Tune::kBlizzardEveryMs);
            StartBlizzard("timer");
        }
        Unit* victim = me->GetVictim();
        if (_decayAt != kNever && _now >= _decayAt)
        {
            if (victim && OnClimb(victim))
            {
                // M-1: his target is on the climb; the circle waits for one under a player at the summit.
                if (!_decayWaits)
                    Log("decay-waits", Acore::StringFormat("target={} on the climb", victim->GetName()));
                _decayWaits = true;
                _decayAt = _now + kClimbRetryMs;
            }
            else
            {
                _decayWaits = false;
                _decayAt = NextBeat(_decayAt, _now, Tune::kDecayEveryMs);
                StartDecay("timer");
            }
        }
        if (_bars.Busy(me))
            return;
        if (_shadowAt != kNever && _now >= _shadowAt && StartShadowCast())
            return;
        if (victim && _now >= _wrathAt)
        {
            // The push needs him at his target (the spell's 10 yd); else a second later.
            bool const near = me->IsWithinDist(victim, kWrathReachYd) && !OnClimb(victim);
            _wrathAt = _now + (near ? Tune::kWrathEveryMs : 1000);
            if (near)
                Wrath(victim);
        }
        if (victim && _now >= _frostboltAt && OnClimb(victim))
            _frostboltAt = _now + kClimbRetryMs;   // M-1: never at a climber
        if (victim && _now >= _frostboltAt)
        {
            _frostboltAt = _now + Tune::kFrostboltEveryMs;
            if (_bars.Start(me, victim, kFrostboltBar) != DungeonKit::BarStart::Started)
                _frostboltAt = _now + DungeonKit::BarLatch::RetryMs(kFrostboltBar);
        }
    }

    bool StartShadowCast()
    {
        if (_numbers.volley)
        {
            _shadowAt = _now + _numbers.volleyEveryMs;
            if (_bars.Start(me, nullptr, kVolleyBar) == DungeonKit::BarStart::Started)
                return true;
            _shadowAt = _now + DungeonKit::BarLatch::RetryMs(kVolleyBar);
            return false;
        }
        std::vector<Player*> players = FightPlayers();
        std::vector<PlayerView> views;
        for (Player* p : players)
        {
            PlayerView v;
            v.climbing = OnClimb(p);
            v.distYd = me->GetDistance(p);
            views.push_back(v);
        }
        std::vector<std::size_t> const picks = BoltCandidates(views, Tune::kCastRangeYd);
        _shadowAt = _now + Tune::kShadowBoltEveryMs;
        if (picks.empty())
            return false;
        Player* target = players[picks[urand(0, uint32(picks.size()) - 1)]];
        if (_bars.Start(me, target, kShadowBoltBar) == DungeonKit::BarStart::Started)
            return true;
        _shadowAt = _now + DungeonKit::BarLatch::RetryMs(kShadowBoltBar);
        return false;
    }

    void Wrath(Unit* victim)
    {
        me->CastSpell(victim, SPELL_WRATH, true);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = Tune::kWrathPct;
        spec.tankPct = Tune::kWrathPct;
        spec.school = SPELL_SCHOOL_FROST;
        spec.spellId = SPELL_WRATH_HIT;
        spec.weakened = false;
        spec.tag = TAG_WRATH;
        DungeonKit::RegistryHit(me, GuidSet{ victim->GetGUID() }, spec);
        Log("wrath", Acore::StringFormat("on={} pct={:.0f}", victim->GetName(), Tune::kWrathPct));
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (!_live)
            return;
        if (!r.Landed())
        {
            if (r.CountsAsKick())
                Log("kicked", Acore::StringFormat("bar={} kicks={}", r.tag == BAR_FROSTBOLT ? "frostbolt"
                    : r.tag == BAR_VOLLEY ? "volley" : "shadow-bolt", _bars.Kicks()));
            return;
        }
        DungeonKit::RegistryHitSpec spec;
        spec.weakened = false;
        GuidSet targets;
        switch (r.tag)
        {
            case BAR_FROSTBOLT:
                spec.pct = Tune::kFrostboltPct;
                spec.school = SPELL_SCHOOL_FROST;
                spec.spellId = SPELL_FROSTBOLT_HIT;
                spec.rider = SPELL_FROSTBOLT_SLOW;
                spec.tag = TAG_FROSTBOLT;
                if (r.target)
                    targets.insert(ObjectGuid(r.target));
                break;
            case BAR_SHADOW_BOLT:
                spec.pct = _numbers.shadowBoltPct;
                spec.school = SPELL_SCHOOL_SHADOW;
                spec.spellId = SPELL_SHADOW_BOLT_HIT;
                spec.tag = TAG_SHADOW_BOLT;
                if (r.target)
                    targets.insert(ObjectGuid(r.target));
                break;
            case BAR_VOLLEY:
            {
                spec.pct = _numbers.volleyPct;
                spec.school = SPELL_SCHOOL_SHADOW;
                spec.spellId = SPELL_VOLLEY_HIT;
                spec.tag = TAG_SHADOW_BOLT;
                std::vector<Player*> const players = FightPlayers();
                std::vector<PlayerView> views;
                for (Player* p : players)
                {
                    PlayerView v;
                    v.climbing = OnClimb(p);    // M-1: the Volley never reaches the climb
                    v.distYd = me->GetDistance(p);
                    views.push_back(v);
                }
                for (std::size_t i : BoltCandidates(views, Tune::kCastRangeYd))
                    targets.insert(players[i]->GetGUID());
                break;
            }
            default:
                return;
        }
        spec.tankPct = spec.pct;
        if (targets.empty())
            return;
        DungeonKit::RegistryHit(me, targets, spec);
        Log("bar-landed", Acore::StringFormat("bar={} targets={} pct={:.0f}", r.tag == BAR_FROSTBOLT ? "frostbolt"
            : r.tag == BAR_VOLLEY ? "volley" : "shadow-bolt", targets.size(), spec.pct));
    }

    // ---- boss data, cleanup -----------------------------------------------------------------------------------------

    // Boss data: kick the shadow cast first, then Frostbolt; cure Frozen at once (the lance comes 1.5 s in) and
    // heroic Grave Rot; purge his Frost Armor. The spectres and storms are untargetable: no target list.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.interrupts.emplace_back(uint32(NPC_AMNENNAR), uint32(_numbers.volley ? SPELL_VOLLEY : SPELL_SHADOW_BOLT),
            Tune::kKickShadow, Ms(_numbers.volley ? _numbers.volleyEveryMs : Tune::kShadowBoltEveryMs));
        d.interrupts.emplace_back(uint32(NPC_AMNENNAR), uint32(SPELL_FROSTBOLT), Tune::kKickFrostbolt,
            Ms(Tune::kFrostboltEveryMs));
        d.dispels.emplace_back(uint32(SPELL_FROZEN), Tune::kDispelFrozen, true);
        if (_numbers.shadowSpectres)
            d.dispels.emplace_back(uint32(SPELL_GRAVE_ROT), Tune::kDispelGraveRot);
        d.purges.emplace_back(uint32(NPC_AMNENNAR), uint32(SPELL_FROST_ARMOR), uint8(1));
        if (_package)
            _package->DescribeExtra(*this, d);
        Mechanic::Describe(me, std::move(d));
    }

    void CancelHandle(MechanicHandle& h)
    {
        if (h)
            Mechanic::Cancel(me, h);
        h = MechanicHandle();
    }

    void Cleanup(bool won = false)
    {
        if (_package)
        {
            _package->OnEnd(*this, won);
            _package.reset();
        }
        _live = false;
        if (_held)
        {
            _held = false;
            me->SetCombatMovement(true);
            Log("hold", "off why=cleanup");
        }
        if (won)
            _bars.Reset();
        else
        {
            _bars.Cancel(me);
            _bars.Reset();
        }
        _hardMode = false;
        if (me->IsInWorld())
        {
            _spectres.DespawnAll(me);
            _storms.DespawnAll(me);
            for (auto& [guid, s] : _stormInfo)
            {
                CancelHandle(s.damage);
                CancelHandle(s.flee);
            }
            for (Decay& d : _decays)
                CancelHandle(d.circle);
            for (MapReference const& ref : me->GetMap()->GetPlayers())
                if (Player* player = ref.GetSource())
                    for (uint32 aura : kPlayerAuras)
                        player->RemoveAurasDueToSpell(aura);
            me->RemoveAurasDueToSpell(SPELL_FROST_ARMOR);
        }
        _summons.DespawnAll(me);
        for (BossMechanics::MechanicHandle const& h : _handles)
            if (h)
                Mechanic::Cancel(me, h);
        _handles.clear();
        _stormInfo.clear();
        _decays.clear();
        _shadowUntil.clear();
        _lances.clear();
        _flights.clear();
        _arena.Reset();
        _numbers = NumbersFor(DungeonKit::IsHeroicMap(me));
        _marks = 0;
        _now = 0;
        _frostboltAt = _wrathAt = _blizzardAt = _armorAt = kNever;
        _shadowAt = _decayAt = _trickleAt = kNever;
        _shadowCheckMs = 0;
        _spectresMade = _stormsMade = _decaysMade = _lancesLanded = _lancesSaved = 0;
        _stormSeq = 0;
        _decayWaits = false;
    }

    DungeonKit::ArenaGuard _arena;
    Arena const _room;                          // the Roamers' legs end here (kept: they hold a pointer)
    RazorfenDownsShared::CleanSpot const _clean;
    DungeonKit::Roamers _spectres;
    DungeonKit::Roamers _storms;
    DungeonKit::BarLatch _bars{ "razorfen-downs-build", "amnennar" };
    std::unique_ptr<AmnennarRework::AmnennarHardMode> _package;
    RazorfenDownsShared::SummonSet _summons;
    std::vector<BossMechanics::MechanicHandle> _handles;
    std::map<ObjectGuid, Storm> _stormInfo;
    std::vector<Decay> _decays;
    std::map<ObjectGuid, uint64> _shadowUntil;  // a spectre turned to shadow until (_fightMs)
    std::vector<Lance> _lances;                 // queued: thrown at `at`
    std::vector<Lance> _flights;                // flying: lands at `at`
    AmnennarNumbers _numbers = NumbersFor(false);
    bool _held = false;
    bool _hardMode = false;
    bool _heroic = false;
    bool _live = false;
    uint8 _marks = 0;                           // HealthMark bits fired
    uint64 _fightMs = 0;                        // ms since the pull (runs through a hold)
    uint64 _now = 0;                            // his cast clock (stands still while held)
    uint64 _frostboltAt = kNever;
    uint64 _shadowAt = kNever;
    uint64 _wrathAt = kNever;
    uint64 _blizzardAt = kNever;
    uint64 _decayAt = kNever;
    uint64 _armorAt = kNever;
    uint64 _trickleAt = kNever;                 // _fightMs
    uint32 _shadowCheckMs = 0;
    uint32 _spectresMade = 0;
    uint32 _stormsMade = 0;
    uint32 _decaysMade = 0;
    uint32 _lancesLanded = 0;
    uint32 _lancesSaved = 0;
    uint32 _stormSeq = 0;
    bool _decayWaits = false;                   // M-1: his target was on the climb at the last beat
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest rfd amnennar <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_amnennar_the_coldbringer_rework* FindAmnennarAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenDownsTest::FindBoss(handler, NPC_AMNENNAR);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_amnennar_the_coldbringer_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Amnennar is not running boss_amnennar_the_coldbringer_rework (check the "
                "ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_amnennar_the_coldbringer_rework::TestMechanic mechanic, char const* what)
    {
        boss_amnennar_the_coldbringer_rework* ai = FindAmnennarAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Amnennar: {} fired ({} numbers).", what, ai->Heroic() ? "heroic" : "normal");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenDownsTest::ShowBossInfo(handler, NPC_AMNENNAR, SLOT_AMNENNAR);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_amnennar_the_coldbringer_rework* ai = FindAmnennarAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Amnennar: {}", ai->TestState());
        std::string const package = ai->PackageState();
        if (!package.empty())
            handler->PSendSysMessage("The Long Cold: {}", package);
        return true;
    }

    bool HandleSpectre(ChatHandler* handler)
    {
        return Fire(handler, boss_amnennar_the_coldbringer_rework::TestMechanic::Spectre,
            "one Frost Spectre (8 yd from everyone)");
    }

    bool HandleStorm(ChatHandler* handler)
    {
        return Fire(handler, boss_amnennar_the_coldbringer_rework::TestMechanic::Storm,
            "a Blizzard (2 s, then 12 s on its mark)");
    }

    bool HandleDecay(ChatHandler* handler)
    {
        return Fire(handler, boss_amnennar_the_coldbringer_rework::TestMechanic::Decay,
            "Death and Decay under his target (2 s)");
    }

    bool HandleShadow(ChatHandler* handler)
    {
        return Fire(handler, boss_amnennar_the_coldbringer_rework::TestMechanic::Shadow,
            "a spectre turned to shadow (20 s)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "spectre", HandleSpectre, SEC_GAMEMASTER, Console::No },
            { "storm",   HandleStorm,   SEC_GAMEMASTER, Console::No },
            { "decay",   HandleDecay,   SEC_GAMEMASTER, Console::No },
            { "shadow",  HandleShadow,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

// AmnennarFight.h's registry (D6 keeps it; D6H registers its factory).
namespace AmnennarRework
{
    namespace
    {
        AmnennarHardModeFactory& Factory()
        {
            static AmnennarHardModeFactory factory;
            return factory;
        }
    }

    void RegisterAmnennarHardMode(AmnennarHardModeFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<AmnennarHardMode> CreateAmnennarHardMode(AmnennarFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    bool AmnennarHardModeRegistered()
    {
        return static_cast<bool>(Factory());
    }

    AmnennarFight* FindAmnennarFight(Map* map)
    {
        if (!map || map->GetId() != kMapRazorfenDowns)
            return nullptr;
        InstanceMap* instanceMap = map->ToInstanceMap();
        InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
        Creature* boss = script ? script->GetCreature(kGuidBossBase + SLOT_AMNENNAR) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_amnennar_the_coldbringer_rework*>(boss->AI());
        return ai && ai->Live() ? ai : nullptr;
    }
}

void AddSC_boss_amnennar_the_coldbringer_rework()
{
    RegisterDungeonReworkCreatureAI(boss_amnennar_the_coldbringer_rework, RazorfenDownsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfd_frost_spectre_rework, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(kKey, TestCommands());
}
