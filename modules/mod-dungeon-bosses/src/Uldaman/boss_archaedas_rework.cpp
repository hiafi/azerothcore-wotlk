/*
 * mod-dungeon-bosses, Uldaman D9: Archaedas (2748, boss_archaedas_rework), the end of section 3 and of the dungeon.
 * Build spec: docs/dungeons/uldaman-rework.md "Archaedas" (AR0-AR5; rulings 30, 31, 36, 37), handoff sections 3.5 row
 * D9 (rules 1-47, the kick and dispel table), 3.6, 3.7, 3.8 (his chamber), 3.9 row 10, 3.10, s7 #10 A, #18 A, #22 A,
 * #26 (i) (k) (l) A and 10. Replaces the stock SmartAI of 2748 and of the earthen 7076, 7077, 7309 and 10120
 * (rev_archaedas_uldaman.sql drops it; archaedas.py binds the scripts). Pure rules and every number:
 * ArchaedasLogic.h. The Makers' Lights (heroic hard mode, D9H) plugs in through ArchaedasFight.h (this AI implements
 * ArchaedasFight and holds its registry); this file never needs an edit for it.
 *
 *   pull   the Altar of Archaedas (stock 10340 and its spell script: GetData(2) guards it, #8024) writes slot 7
 *          IN_PROGRESS and calls SetData(1, 1): his awaken look 10347, 4 s later he loses his Stoned and attacks the
 *          closest player within 80 yd (stock rows 1-4). Nobody there: stone again and slot 7 back to NOT_STARTED.
 *          His Stoned is the shared copy 214721 (stock 10255's FREEZE mechanic is in his stun-immune set 1972, which
 *          refused it: R-2-S3), bound to the same stock AuraScript; the walkers keep 10255 (their addon aura).
 *          The lower door shuts and the Vault opens by the instance (slot 7).
 *   AR1    Wake the Hall: every 12 s (heroic and the hard mode 9 s) from 8 s, emote 4: statues of the wall ring lose
 *          their stone, a gold-purple beam joins each to him (SV 1843) and their lanes are drawn for 3 s (not while
 *          they walk: from then on the statue itself is the danger); then each walks its chord at 4 yd/s to a free
 *          spot at least 90 degrees around (a statue spot it or another vacated, or a doorway gap slot; s7 #22 A) and
 *          is stone again there. The lane is a registry projectile line tracking
 *          the walker (3 yd, 40% / 60%, a knockback away from the lane, never off the floor: s7 #26 (k) A). Normal 2,
 *          3 after 70%; heroic 3, plus one at every 20%; the hard mode twice heroic's (6 to 14: heroic's count of each
 *          color, user decision 2 A); no cap (rulings 36, 37; a ceiling of 40 lit or walking as the net, rule 44).
 *   AR1b   Shatterpoints (heroic and the hard mode): two lanes that cross shatter where the second walker gets to the
 *          crossing, if that is before either reaches its end (s7 #26 (l) A): a 10 yd circle drawn with the lanes and
 *          timed to the meeting, 70%; both walkers are gone (hidden), and each re-forms as stone on its post (or the
 *          free spot nearest it) 6 s later (user decision 1 A), so the ring never runs out. One per walker.
 *   AR2    the Guardians at 70% (yell 1): the six inner Guardians wake and walk the star (each to the one two places on
 *          and back) at 2.5 yd/s, whirling: a 5 yd (heroic 6) circle on each, 15% (25%) a second.
 *   AR3    the Vault Warders at 40% (yell 2): the four Warders (two in the alcoves, two moved to the door gaps by the
 *          rev: s7 #22 A) march gap to gap at 2 yd/s, never stopping: a 6 yd circle on each (a 12 yd projectile
 *          band, 50% / 75% and a knockback), and the floor cracks behind them (3 yd, 8 s, 8% / 12% a second).
 *   AR4    Tremor: every 15 s from 12 s, emote 5, a 2.5 s bar (Nature, InterruptFlags 0), a 12 yd circle on him, 40% /
 *          60%; no stun.
 *   AR5    Hardening: every 15 s from 6 s on a random player, the tank included: Magic, -15% movement speed a stack,
 *          one more stack every 2 s (5 by 8 s); at 10 s petrified 2 s and 20% / 30%. Dispelled: gone (the expected
 *          dispel; the descriptor's dispel list).
 *   AR0    melee (stock DamageModifier 2.7 on normal; heroic per WP-H's override).
 *
 * A wipe or an evade: the package's OnEnd first, then every walker goes home and is stone again (rule 42, s7 #18 A),
 * every handle is canceled, the players' auras of the fight removed, his health given back and he is stone again
 * (stock row 0). His death: the package's OnEnd, Destroy Earthen Guards 10604 (kept) and every walker despawned (the
 * stock rows 23-28), the death line 11; the instance opens the doors and places the End NPC (normal). Reload mid-fight:
 * every unit reloads from its spawn and slot 7 settles to NOT_STARTED (RB-23). Every firing logs one INFO line
 * "uldaman-build archaedas <mechanic> ..."; `.dbtest uldaman archaedas ...` fires each mechanic on demand.
 *
 * Mirrored code: none (the stock SmartAI's facts only: the 4 s wake, the 80 yd attack, the reset stone, the kill line's
 * 5 s cooldown, the stock texts 0-3, the spells 10347, 10254, 10255, 10604).
 */

#include "ArchaedasFight.h"
#include "ArchaedasLogic.h"
#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Containers.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRingLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "PassiveAI.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"
#include <algorithm>
#include <list>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace UldamanRework;
using namespace UldamanArchaedas;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "archaedas";

    // Registered only once bound (R-1-FW m-4): archaedas.py binds 2748, the four earthen entries and 301255.
    bool constexpr kBound = true;

    uint32 constexpr kPointLane = 1;        // a statue's walk (AR1)
    uint32 constexpr kPointPatrol = 2;      // a Guardian's leg (AR2)
    uint32 constexpr kPointLeg = 3;         // a Warder's leg (AR3)
    std::size_t constexpr kLiveHandleCap = 192;

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(static_cast<int64>(ms));
    }

    bool Counts(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    Vec2 XY(WorldObject const* o)
    {
        return DungeonKit::PlaneOf(o);
    }

    Position At(Vec2 p, float z, float o = 0.f)
    {
        return Position(p.x, p.y, z, o);
    }

    // Create health is the base the engine rebuilds max health from (the Deadmines, Zul'Farrak and Gnomeregan hard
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

    ArchaedasHardModeFactory& Factory()
    {
        static ArchaedasHardModeFactory factory;
        return factory;
    }

    enum class WalkerKind : uint8
    {
        Statue,         // 7309 Custodian, 7077 Hallshaper: AR1
        Guardian,       // 7076: AR2
        Warder,         // 10120: AR3
    };

    std::optional<WalkerKind> KindOf(uint32 entry)
    {
        switch (entry)
        {
            case NPC_EARTHEN_CUSTODIAN:
            case NPC_EARTHEN_HALLSHAPER:
                return WalkerKind::Statue;
            case NPC_EARTHEN_GUARDIAN:
                return WalkerKind::Guardian;
            case NPC_VAULT_WARDER:
                return WalkerKind::Warder;
            default:
                return std::nullopt;    // never the gear's 301200 (rule 32: keyed by entry, never by display)
        }
    }

    enum class WalkerState : uint8
    {
        Stone,          // on its spot (or where it was stopped), Stoned
        Lit,            // AR1: woken, its lane drawn, not walking yet
        Walking,        // AR1: on its lane
        Gone,           // AR1b: shattered (hidden until it re-forms, Tune::kShatterReformMs on)
        Waking,         // AR2 / AR3: woken, its first step due
        Patrol,         // AR2 / AR3: walking its legs for the rest of the fight
    };

    // A walker of the chamber (RB-3: by guid and entry, never by position; homes are the spawn spots).
    struct Walker
    {
        ObjectGuid guid;
        uint32 entry = 0;
        WalkerKind kind = WalkerKind::Statue;
        Position home;
        WalkerState state = WalkerState::Stone;
        int32 spot = -1;                // the ring spot it stands on (statues), -1 off the ring
        int32 post = -1;                // its own spawn spot (statues): where it re-forms after a Shatterpoint
        uint64 reformAtMs = 0;          // AR1b: a Gone statue is stone again from here (decision 1 A)
        // AR1 its lane
        uint32 laneId = 0;
        Position from;
        Position to;
        int32 toSpot = -1;
        uint64 walkAtMs = 0;
        uint64 endAtMs = 0;
        MechanicHandle lane;
        // AR1b its Shatterpoint (one per walker; the handle is shared with the partner)
        ObjectGuid partner;
        uint64 shatterAtMs = 0;
        Vec2 shatterAt;
        MechanicHandle shatter;
        // AR2 / AR3 the patrol
        uint64 stepAtMs = 0;
        Position legTo;
        uint64 legEndMs = 0;
        MechanicHandle whirl;           // AR2
        MechanicHandle leg;             // AR3 the current leg
        MechanicHandle nextLeg;         // AR3 the next one, drawn before the arrival
        Position nextTo;
        std::size_t gap = 0;
        std::size_t nextGap = 0;
        bool towardB = true;            // AR2: walking to the star partner's spot
        Position patrolA;
        Position patrolB;
        uint64 crackDueMs = 0;
        uint32 cracks = 0;
    };

    // A lane's knockback, queued from the registry's hit (rule 11: never acted on inside its callback).
    struct QueuedKnock
    {
        ObjectGuid player;
        Vec2 from;
        Vec2 to;
    };

    struct HardeningCarrier
    {
        ObjectGuid player;
        uint64 appliedMs = 0;
    };
}

// Archaedas 2748
struct boss_archaedas_rework : public BossAI, public ArchaedasFight
{
    explicit boss_archaedas_rework(Creature* creature)
        : BossAI(creature, BOSS_ARCHAEDAS), _arena(ArchaedasChamberArena(), LeashOptions(kKey)),
        _room(ArchaedasChamberArena()), _bounds(ArchaedasFloorBounds())
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        Cleanup(false);
        _Reset();
        _wakeInMs = 0;
        Stone(me, SPELL_BOSS_STONED);   // stock row 0: Stoned at reset (passive and immune until the altar wakes him)
    }

    // The stock altar's spell script (10340) calls SetData(1, 1) once it wrote slot 7 IN_PROGRESS (rule 41).
    void SetData(uint32 type, uint32 data) override
    {
        if (type == 1 && data == 1)
            BeginWake("altar");
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        bool const heroic = DungeonKit::IsHeroicMap(me);
        if (!_baseHealth)
            _baseHealth = me->GetMaxHealth();
        _wakeInMs = 0;
        _engaged = true;
        _clockMs = 0;
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_ARCHAEDAS;
        Mechanic::BeginEncounter(me, options);

        // RB-24: the package is made at the pull, then the instance hears whether it was.
        if (heroic && instance && instance->GetData(DATA_HARD_MODE) != 0)
        {
            _package = CreateArchaedasHardMode(*this);
            if (!_package)
                Log("hardmode-missing", "the flag is set but no package was made: plain heroic");
        }
        bool const hardMode = _package != nullptr;
        if (instance)
            instance->SetData(DATA_HARD_MODE_VERDICT, hardMode ? kVerdictArmed : kVerdictPlain);
        if (hardMode)
            SetCreatureHealth(me, Health::kMakersLights);
        _mode = ModeFor(heroic, hardMode);
        CollectWalkers();
        StartClocks();
        _arena.Engage(me);
        if (_package)
            _package->OnEngage(*this);
        _marks = MarksFor(_mode);
        if (_package)
            _thresholds.Arm(_package->HealthThresholds());
        Describe();
        Talk(hardMode ? YELL_HARD_MODE : SAY_AGGRO, who);
        OnBossPull(me, kKey, hardMode);     // after the health the hard mode set
        Log("walkers", Acore::StringFormat("statues={} guardians={} warders={} spots={} mode={}",
            CountKind(WalkerKind::Statue), CountKind(WalkerKind::Guardian), CountKind(WalkerKind::Warder),
            _spots.size(), kModeNames[ModeIndex(_mode)]));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_engaged)
            Log("evade", Acore::StringFormat("reason={}", uint32(why)));
        Cleanup(false);
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        Log("death", Acore::StringFormat("mode={} wakes={} marchers={} shatters={} reformed={} touched={} tremors={} "
            "hardenings={} hardened={} dispelled={} killer={}", kModeNames[ModeIndex(_mode)], _wakes, _marchersWoken,
            _shatters, _reforms, _touched, _tremors, _hardenings, _hardeneds, _hardeningsDispelled,
            killer ? killer->GetName() : std::string("none")));
        Talk(YELL_DEATH);
        Cleanup(true);
        BossAI::JustDied(killer);   // slot 7 DONE: the doors, slot 9 and the End NPC are the instance's
    }

    void KilledUnit(Unit* victim) override
    {
        if (!victim || !victim->IsPlayer() || !_engaged)
            return;
        if (_lastKillLineMs && _clockMs < _lastKillLineMs + Tune::kKillLineCooldownMs)
            return;
        _lastKillLineMs = std::max<uint64>(_clockMs, 1);
        Talk(SAY_KILL, victim);
    }

    // His summons (the lane stalkers, the package's units) join his summon list but never his fight.
    void JustSummoned(Creature* summon) override
    {
        if (summon)
            summons.Summon(summon);
    }

    // Rule 15: a Tremor bar stopped by anything takes its circle with it.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell || spell->Id != SPELL_TREMOR_BAR || !me->IsAlive())
            return;
        if (_tremor)
        {
            Mechanic::Cancel(me, _tremor);
            _tremor = {};
            Log("tremor-stopped");
        }
    }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (_wakeInMs)
        {
            if (diff >= _wakeInMs)
            {
                _wakeInMs = 0;
                FinishWake();
            }
            else
                _wakeInMs -= diff;
            return;
        }
        // Stock row 0's state out of combat (Reset stones him; this covers a Reset before he was in the world).
        if (!_engaged && !me->IsInCombat() && !me->IsInEvadeMode() && !me->HasAura(SPELL_BOSS_STONED))
            Stone(me, SPELL_BOSS_STONED);
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;
        _clockMs += diff;

        FlushKnocks();
        UpdateShatters();       // before the arrivals: a meeting due in the same tick as an end comes first
        UpdateLanes();
        UpdateReforms();
        UpdateTouches(diff);
        UpdatePatrols();
        UpdateHardening();
        UpdateBeats();
        if (_package)
            _package->OnUpdate(*this, diff);
        UpdateMarks();
        if (!_engaged)
            return;

        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ArchaedasFight (the hard mode's view, ArchaedasFight.h)
    // ----------------------------------------------------------------------------------------------------------------

    Creature* Boss() override { return me; }
    InstanceScript* Instance() override { return instance; }
    bool Heroic() const override { return _mode != Mode::Normal; }
    bool HardMode() const override { return _package != nullptr; }
    Mode FightMode() const override { return _mode; }
    uint64 ClockMs() const override { return _engaged ? _clockMs : 0; }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        if (!me->IsInWorld())
            return out;
        for (MapReference const& ref : me->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource())
                if (Counts(player) && _room.Contains(XY(player), player->GetPositionZ())
                    && UldamanRework::SameFloor(me, player))
                    out.push_back(player);
        return out;
    }

    std::vector<ObjectGuid> Marchers() const override
    {
        std::vector<std::pair<uint32, ObjectGuid>> lanes;
        for (Walker const& w : _walkers)
            if (w.state == WalkerState::Lit || w.state == WalkerState::Walking)
                lanes.emplace_back(w.laneId, w.guid);
        std::sort(lanes.begin(), lanes.end());
        std::vector<ObjectGuid> out;
        for (auto const& [id, guid] : lanes)
            out.push_back(guid);
        return out;
    }

    std::optional<MarcherInfo> MarcherOf(ObjectGuid marcher) const override
    {
        for (Walker const& w : _walkers)
            if (w.guid == marcher && (w.state == WalkerState::Lit || w.state == WalkerState::Walking))
            {
                MarcherInfo info;
                info.guid = w.guid;
                info.entry = w.entry;
                info.from = w.from;
                info.to = w.to;
                info.walkAtMs = w.walkAtMs;
                info.endAtMs = w.endAtMs;
                info.walking = w.state == WalkerState::Walking;
                info.shatterPartner = w.partner;
                info.shatterAtMs = w.shatterAtMs;
                info.lane = w.lane;
                return info;
            }
        return std::nullopt;
    }

    uint32 MarchersPerWakeNow() const override
    {
        return MarchersPerWake(_mode, _steps, _guardiansAwake);
    }

    bool StopMarcher(ObjectGuid marcher, char const* why) override
    {
        std::optional<std::size_t> const i = IndexOf(marcher);
        if (!i || (_walkers[*i].state != WalkerState::Lit && _walkers[*i].state != WalkerState::Walking))
            return false;
        StopWhereItStands(*i, why ? why : "stopped");
        return true;
    }

    void HoldWakes(bool hold) override
    {
        if (_wakesHeld == hold)
            return;
        _wakesHeld = hold;
        Log("wakes-held", hold ? "1" : "0");
    }

    Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs) override
    {
        if (!_engaged)
            return nullptr;
        return despawnMs ? me->SummonCreature(entry, at, TEMPSUMMON_TIMED_DESPAWN, despawnMs)
            : me->SummonCreature(entry, at, TEMPSUMMON_MANUAL_DESPAWN);
    }

    void Track(MechanicHandle handle) override
    {
        if (!handle)
            return;
        _live.push_back(handle);
        if (_live.size() > kLiveHandleCap)     // the oldest ones resolved long ago (cracks live 8 s)
            _live.erase(_live.begin(), _live.begin() + kLiveHandleCap / 2);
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
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    bool Engaged() const { return _engaged; }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest uldaman archaedas` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Wake,
        Tremor,
        Harden,
        Guardians,
        Warders,
    };

    // An empty string when fired; otherwise why not. `who` is the GM's selected player (or the GM).
    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!me->IsEngaged() || !_engaged)
            return "Archaedas must be in combat (use the Altar of Archaedas: the picks read his chamber).";
        switch (mechanic)
        {
            case TestMechanic::Wake:
                if (!Wake("gm"))
                    return "No statue could wake (none stone with a free end, or the ceiling).";
                break;
            case TestMechanic::Tremor:
                if (me->HasUnitState(UNIT_STATE_CASTING))
                    return "He is casting; try again when it ends.";
                if (!StartTremor())
                    return "The bar was refused.";
                break;
            case TestMechanic::Harden:
                if (!Harden(Counts(who) ? who : nullptr))
                    return "No target: nobody alive (and not .gm on) in his chamber without Hardening.";
                break;
            case TestMechanic::Guardians:
                if (_guardiansAwake)
                    return "The Guardians are awake already.";
                WakeGuardians("gm");
                break;
            case TestMechanic::Warders:
                if (_wardersAwake)
                    return "The Warders are awake already.";
                WakeWarders("gm");
                break;
        }
        return {};
    }

    // The heroic form (the numbers, the counts, Shatterpoints) on any map until the end of the pull (the reference
    // row stays the map's). False: not fighting, or the hard mode.
    bool TestHeroic(bool heroic)
    {
        if (!_engaged || _package)
            return false;
        _mode = ModeFor(heroic, false);
        _marks = MarksFor(_mode);
        float const pct = me->GetHealthPct();
        std::vector<HealthMark> passed = TakeCrossed(_marks, pct);
        _steps = 0;
        for (HealthMark const& m : passed)
            if (m.what == Mark::Step)
                ++_steps;
        Describe();
        Log("mode", Acore::StringFormat("{} (gm) steps={}", kModeNames[ModeIndex(_mode)], _steps));
        return true;
    }

    std::string TestState() const
    {
        auto in = [this](uint64 due) -> int64
        {
            return due ? static_cast<int64>(due) - static_cast<int64>(_clockMs) : -1;
        };
        uint32 stone = 0;
        uint32 lit = 0;
        uint32 walking = 0;
        uint32 gone = 0;
        for (Walker const& w : _walkers)
        {
            if (w.kind != WalkerKind::Statue)
                continue;
            stone += w.state == WalkerState::Stone;
            lit += w.state == WalkerState::Lit;
            walking += w.state == WalkerState::Walking;
            gone += w.state == WalkerState::Gone;
        }
        std::string text = Acore::StringFormat("clock={}s mode={} per-wake={} steps={} statues stone={} lit={} "
            "walking={} gone={} guardians={} warders={} next wake={}ms tremor={}ms hardening={}ms held={} wakes={} "
            "shatters={} reformed={} touched={} carriers={} package={} registered={}", _clockMs / 1000,
            kModeNames[ModeIndex(_mode)], MarchersPerWakeNow(), _steps, stone, lit, walking, gone,
            _guardiansAwake ? 1 : 0, _wardersAwake ? 1 : 0, in(_wakeDueMs), in(_tremorDueMs), in(_hardeningDueMs),
            _wakesHeld ? 1 : 0, _wakes, _shatters, _reforms, _touched, _carriers.size(), _package ? 1 : 0,
            ArchaedasHardModeRegistered() ? 1 : 0);
        if (_package)
        {
            std::string const line = _package->Describe();
            if (!line.empty())
                text += " | " + line;
        }
        return text;
    }

private:
    // ----------------------------------------------------------------------------------------------------------------
    // The pull (stock rows 1-4)
    // ----------------------------------------------------------------------------------------------------------------

    void BeginWake(char const* why)
    {
        if (!me->IsAlive() || me->IsInCombat() || _wakeInMs || _engaged)
            return;
        me->CastSpell(me, SPELL_ARCHAEDAS_AWAKEN_VISUAL, true);
        _wakeInMs = Tune::kWakeDelayMs;
        Log("awaken", why);
    }

    void FinishWake()
    {
        if (!me->IsAlive() || me->IsInCombat())
            return;
        Player* closest = nullptr;
        float best = Tune::kWakeTargetYd;
        for (MapReference const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!Counts(player) || !UldamanRework::SameFloor(me, player))
                continue;
            float const d = me->GetDistance(player);
            if (d <= best)
            {
                best = d;
                closest = player;
            }
        }
        if (!closest)
        {
            Stone(me, SPELL_BOSS_STONED);
            if (instance)
                instance->SetData(DATA_ARCHAEDAS, NOT_STARTED);     // the altar and the lower door are given back
            Log("awaken-alone", "nobody within 80 yd on his floor: stone again");
            return;
        }
        me->RemoveAurasDueToSpell(SPELL_BOSS_STONED);   // its AuraScript makes him aggressive and attackable again
        me->SetReactState(REACT_AGGRESSIVE);
        AttackStart(closest);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The walkers
    // ----------------------------------------------------------------------------------------------------------------

    std::optional<std::size_t> IndexOf(ObjectGuid guid) const
    {
        for (std::size_t i = 0; i < _walkers.size(); ++i)
            if (_walkers[i].guid == guid)
                return i;
        return std::nullopt;
    }

    Creature* Body(Walker const& w) const
    {
        return me->IsInWorld() ? me->GetMap()->GetCreature(w.guid) : nullptr;
    }

    uint32 CountKind(WalkerKind kind) const
    {
        return uint32(std::count_if(_walkers.begin(), _walkers.end(), [kind](Walker const& w)
        {
            return w.kind == kind;
        }));
    }

    // Stone: Stoned (its AuraScript spell_uldaman_stoned_aura: passive and immune to all), never walking. The walkers
    // wear stock 10255 (their addon aura); Archaedas the shared copy SPELL_BOSS_STONED, which his stun-immune set lets
    // through (10255's FREEZE mechanic is in it: AddAura refused it, R-2-S3).
    static void Stone(Creature* c, uint32 stoned = SPELL_STONED)
    {
        if (!c || !c->IsAlive())
            return;
        if (!c->HasAura(stoned))
            c->AddAura(stoned, c);
        c->SetReactState(REACT_PASSIVE);
    }

    // A woken walker: Stoned off (its AuraScript makes it aggressive and attackable), its wake look, then a hazard
    // again: passive and immune to all (the template keeps it unselectable and not attackable: archaedas.py). The look
    // is cast before the immunity comes back, so no immune caster refuses it.
    static void Unstone(Creature* c, Unit* beamTo, uint32 lookSpell)
    {
        if (!c)
            return;
        c->RemoveAurasDueToSpell(SPELL_STONED);
        c->SetReactState(REACT_PASSIVE);
        if (lookSpell)
            c->CastSpell(beamTo ? beamTo : c, lookSpell, true);
        c->SetImmuneToAll(true);
    }

    static void Halt(Creature* c)
    {
        if (!c)
            return;
        c->GetMotionMaster()->Clear(false);
        c->StopMoving();
        c->GetMotionMaster()->MoveIdle();
    }

    float FacingCenter(Vec2 p) const
    {
        return DungeonKit::BearingTo(p, Center());
    }

    // The statues, Guardians and Warders of his chamber, by entry, alive, on his floor (RB-3); the ring spots from
    // the statues' spawn spots plus the gap slots.
    void CollectWalkers()
    {
        _walkers.clear();
        _spots.clear();
        _spotZ.clear();
        _spotHolder.clear();
        _spotReserved.clear();
        std::list<Creature*> found;
        me->GetCreatureListWithEntryInGrid(found, std::vector<uint32>{ NPC_EARTHEN_CUSTODIAN, NPC_EARTHEN_HALLSHAPER,
            NPC_EARTHEN_GUARDIAN, NPC_VAULT_WARDER }, 100.f);
        for (Creature* c : found)
        {
            std::optional<WalkerKind> const kind = c ? KindOf(c->GetEntry()) : std::nullopt;
            if (!kind || !c->IsAlive() || !UldamanRework::SameFloor(me, c))
                continue;
            Walker w;
            w.guid = c->GetGUID();
            w.entry = c->GetEntry();
            w.kind = *kind;
            w.home = c->GetHomePosition();
            if (*kind == WalkerKind::Statue)
            {
                w.spot = int32(_spots.size());
                w.post = w.spot;
                _spots.push_back({ { w.home.GetPositionX(), w.home.GetPositionY() }, false });
                _spotZ.push_back(w.home.GetPositionZ());
                _spotHolder.push_back(int32(_walkers.size()));
                _spotReserved.push_back(false);
            }
            _walkers.push_back(w);
        }
        for (Vec2 const& g : GapSlots())
        {
            _spots.push_back({ g, true });
            _spotZ.push_back(kArchaedasFloorZ);
            _spotHolder.push_back(-1);
            _spotReserved.push_back(false);
        }
        // AR2: the star, by bearing (each Guardian walks to the spot of the one two places on, and back)
        std::vector<std::size_t> guardians;
        std::vector<Vec2> points;
        for (std::size_t i = 0; i < _walkers.size(); ++i)
            if (_walkers[i].kind == WalkerKind::Guardian)
            {
                guardians.push_back(i);
                points.push_back({ _walkers[i].home.GetPositionX(), _walkers[i].home.GetPositionY() });
            }
        std::vector<std::size_t> const order = ByBearing(points);
        for (std::size_t rank = 0; rank < order.size(); ++rank)
        {
            Walker& g = _walkers[guardians[order[rank]]];
            Walker const& partner = _walkers[guardians[order[StarPartner(rank, order.size())]]];
            g.patrolA = g.home;
            g.patrolB = partner.home;
        }
        if (guardians.size() != Tune::kGuardianCount)
            Log("guardians-short", Acore::StringFormat("found={}", guardians.size()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The beats: AR1 wakes, AR4 Tremor, AR5 Hardening
    // ----------------------------------------------------------------------------------------------------------------

    void StartClocks()
    {
        _wakeDueMs = Tune::kWakeFirstMs;
        _tremorDueMs = Tune::kTremorFirstMs;
        _hardeningDueMs = Tune::kHardeningFirstMs;
        Mechanic::NoteNextCastIn(me, SPELL_TREMOR_BAR, Ms(_tremorDueMs));
    }

    void UpdateBeats()
    {
        if (_clockMs >= _wakeDueMs)
        {
            if (!_wakesHeld)
                Wake("timer");
            _wakeDueMs = NextDue(_wakeDueMs, Tune::kWakeEveryMs(HeroicNumbers(_mode)), _clockMs);
        }
        if (_clockMs >= _tremorDueMs && !me->HasUnitState(UNIT_STATE_CASTING))
        {
            if (StartTremor())
                _tremorDueMs = NextDue(_tremorDueMs, Tune::kTremorEveryMs, _clockMs);
            else
                _tremorDueMs = _clockMs + Tune::kTremorRetryMs;
            Mechanic::NoteNextCastIn(me, SPELL_TREMOR_BAR, Ms(_tremorDueMs - _clockMs));
        }
        if (_clockMs >= _hardeningDueMs)
        {
            if (Harden(nullptr))
                _hardeningDueMs = NextDue(_hardeningDueMs, Tune::kHardeningEveryMs, _clockMs);
            else
                _hardeningDueMs = _clockMs + Tune::kHardeningRetryMs;
        }
    }

    // ---- AR1 Wake the Hall -----------------------------------------------------------------------------------------

    bool Wake(char const* why)
    {
        uint32 want = MarchersPerWakeNow();
        uint32 active = 0;
        for (Walker const& w : _walkers)
            active += w.state == WalkerState::Lit || w.state == WalkerState::Walking;
        if (active + want > Tune::kMarcherCeiling)
        {
            want = Tune::kMarcherCeiling > active ? Tune::kMarcherCeiling - active : 0;
            if (!_ceilingLogged)
            {
                _ceilingLogged = true;
                Log("ceiling", Acore::StringFormat("active={} ceiling={} (rule 44: a net, logged once)", active,
                    Tune::kMarcherCeiling));
            }
        }
        std::vector<std::size_t> candidates;
        for (std::size_t i = 0; i < _walkers.size(); ++i)
            if (_walkers[i].kind == WalkerKind::Statue && _walkers[i].state == WalkerState::Stone)
                if (Creature* c = Body(_walkers[i]); c && c->IsAlive())
                    candidates.push_back(i);
        Acore::Containers::RandomShuffle(candidates);
        std::vector<std::size_t> woken;
        for (std::size_t const i : candidates)
        {
            if (woken.size() >= want)
                break;
            if (StartLane(i))
                woken.push_back(i);
        }
        ++_wakes;
        if (!woken.empty())
            Talk(EMOTE_WAKE);
        uint32 planned = 0;
        if (HeroicNumbers(_mode) && !woken.empty())
            planned = PlanShatterpoints(woken);
        Log("wake", Acore::StringFormat("n={} want={} woken={} active={} shatters={} stone={} why={}", _wakes,
            MarchersPerWakeNow(), woken.size(), active + woken.size(), planned, candidates.size(), why));
        return !woken.empty();
    }

    bool StartLane(std::size_t i)
    {
        Walker& w = _walkers[i];
        Creature* c = Body(w);
        if (!c || !c->IsAlive())
            return false;
        Vec2 const start = XY(c);
        std::vector<std::size_t> const ends = LaneEnds(start, _spots, FreeSpots());
        if (ends.empty())
            return false;
        std::size_t const end = ends[urand(0, uint32(ends.size() - 1))];
        _spotReserved[end] = true;
        if (w.spot >= 0 && std::size_t(w.spot) < _spotHolder.size() && _spotHolder[w.spot] == int32(i))
            _spotHolder[w.spot] = -1;      // vacated (s7 #22 A: a later lane may end here)
        w.spot = -1;
        Vec2 const to = _spots[end].at;
        w.from = c->GetPosition();
        w.to = At(to, _spotZ[end], FacingCenter(to));
        w.toSpot = int32(end);
        w.laneId = ++_laneSeq;
        w.walkAtMs = _clockMs + Tune::kLaneWarnMs;
        w.endAtMs = w.walkAtMs + WalkMs(DungeonKit::Distance(start, to), Tune::kMarcherSpeed);
        w.state = WalkerState::Lit;
        w.partner = ObjectGuid::Empty;
        w.shatterAtMs = 0;
        w.shatter = {};
        ++_marchersWoken;

        c->SetFacingTo(DungeonKit::BearingTo(start, to));     // it steps down in 3 s (no move this tick: RB-19)
        Unstone(c, me, SPELL_WAKE_BEAM);                       // the statue's 3 s beam to him (SV 1843)
        if (_package)
            _package->OnMarcherWoken(*this, c);

        float const pct = Tune::kMarcherPct(HeroicNumbers(_mode));
        std::shared_ptr<std::vector<QueuedKnock>> const knocks = _knocks;
        QueuedKnock const lane{ ObjectGuid::Empty, start, to };
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(w.from), BossMechanics::Anchor(w.to),
            Tune::kLaneWidthYd, Ms(Tune::kLaneWarnMs));
        ref.Projectile(Tune::kMarcherSpeed).ProjectileUnit(c).Damage(pct).TankDamage(pct)
            .School(SPELL_SCHOOL_NORMAL).Spell(SPELL_MARCHER_HIT).Within(_bounds).Tag(TAG_LANE)
            .WarningOnly()      // the lane goes when the statue steps down: from then on the statue is the danger
            .OnHit([knocks, lane](Unit* hit)
            {
                if (hit && hit->IsPlayer())
                    knocks->push_back({ hit->GetGUID(), lane.from, lane.to });
            });
        if (_package)
            _package->ConfigureLane(*this, c, ref);
        w.lane = ref.Handle();
        return true;
    }

    // The ring spots nobody stands on and no lane ends on.
    std::vector<bool> FreeSpots() const
    {
        std::vector<bool> free(_spots.size());
        for (std::size_t s = 0; s < _spots.size(); ++s)
            free[s] = _spotHolder[s] < 0 && !_spotReserved[s];
        return free;
    }

    // AR1b: the wake's Shatterpoints (s7 #26 (l) A), each drawn with the lanes, timed to the meeting.
    uint32 PlanShatterpoints(std::vector<std::size_t> const& woken)
    {
        std::vector<LaneRun> runs;
        std::vector<std::size_t> byRun;
        for (std::size_t i = 0; i < _walkers.size(); ++i)
        {
            Walker const& w = _walkers[i];
            if (w.state != WalkerState::Lit && w.state != WalkerState::Walking)
                continue;
            LaneRun r;
            r.id = uint32(runs.size());
            r.from = { w.from.GetPositionX(), w.from.GetPositionY() };
            r.to = { w.to.GetPositionX(), w.to.GetPositionY() };
            r.walkAtMs = w.walkAtMs;
            r.planned = !w.partner.IsEmpty();
            r.fresh = std::find(woken.begin(), woken.end(), i) != woken.end();
            // a lane already walking is planned from where it is now (its timing from its real start)
            runs.push_back(r);
            byRun.push_back(i);
        }
        std::function<bool(uint32, uint32)> allowed;
        if (_package)
            allowed = [this, &byRun](uint32 a, uint32 b)
            {
                return _package->ShatterAllowed(*this, _walkers[byRun[a]].guid, _walkers[byRun[b]].guid);
            };
        std::vector<ShatterPlan> const plans = PlanShatters(runs, allowed);
        for (ShatterPlan const& p : plans)
        {
            Walker& a = _walkers[byRun[p.a]];
            Walker& b = _walkers[byRun[p.b]];
            uint64 const warn = p.meetMs > _clockMs ? p.meetMs - _clockMs : 0;
            if (warn < kWarningFloorMs)
                continue;       // cannot happen for a fresh lane (it steps down kLaneWarnMs on); never drawn short
            Position const at = At(p.at, kArchaedasFloorZ);
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kShatterRadiusYd, Ms(warn));
            ref.Damage(Tune::kShatterPct).TankDamage(Tune::kShatterPct).School(SPELL_SCHOOL_NATURE)
                .Spell(SPELL_SHATTERPOINT_HIT).Within(_bounds).Tag(TAG_SHATTERPOINT);
            MechanicHandle const h = ref.Handle();
            for (Walker* w : { &a, &b })
            {
                w->shatter = h;
                w->shatterAtMs = p.meetMs;
                w->shatterAt = p.at;
            }
            a.partner = b.guid;
            b.partner = a.guid;
            Log("shatter-planned", Acore::StringFormat("at=({:.1f}, {:.1f}) in={}ms lanes={}/{}", p.at.x, p.at.y, warn,
                a.laneId, b.laneId));
        }
        return uint32(plans.size());
    }

    // The lit walkers step down; the walking ones arrive (stone again on their end spot).
    void UpdateLanes()
    {
        for (std::size_t i = 0; i < _walkers.size(); ++i)
        {
            Walker& w = _walkers[i];
            if (w.state != WalkerState::Lit && w.state != WalkerState::Walking)
                continue;
            Creature* c = Body(w);
            if (!c || !c->IsAlive())
            {
                LeaveLane(i, "lost");
                continue;
            }
            if (w.state == WalkerState::Lit)
            {
                if (_clockMs < w.walkAtMs)
                    continue;
                w.state = WalkerState::Walking;
                c->GetMotionMaster()->MovePoint(kPointLane, w.to, FORCED_MOVEMENT_WALK, Tune::kMarcherSpeed);
                continue;
            }
            bool const there = DungeonKit::Distance(XY(c), { w.to.GetPositionX(), w.to.GetPositionY() })
                <= Tune::kArriveYd;
            if (!there && _clockMs < w.endAtMs + Tune::kArriveGraceMs)
                continue;
            if (!there)
            {
                Log("lane-late", Acore::StringFormat("lane={} set down at its end", w.laneId));
                Halt(c);
                c->NearTeleportTo(w.to.GetPositionX(), w.to.GetPositionY(), w.to.GetPositionZ(), w.to.GetOrientation());
            }
            Arrive(i, c);
        }
    }

    void Arrive(std::size_t i, Creature* c)
    {
        Walker& w = _walkers[i];
        if (!w.partner.IsEmpty())
            DropShatter(i, "arrived");      // its end came first (never with the plan's own timing)
        if (w.lane)
            Mechanic::Cancel(me, w.lane);
        w.lane = {};
        Halt(c);
        c->SetFacingTo(w.to.GetOrientation());
        Stone(c);
        if (w.toSpot >= 0 && std::size_t(w.toSpot) < _spotHolder.size())
        {
            _spotReserved[w.toSpot] = false;
            _spotHolder[w.toSpot] = int32(i);
            w.spot = w.toSpot;
        }
        w.toSpot = -1;
        w.state = WalkerState::Stone;
        if (_package)
            _package->OnMarcherGone(*this, w.guid, "arrived");
    }

    // A walker leaves its lane (lost or shattered): its handles, its reservation, its Shatterpoint (dropped for the
    // partner too unless the burst took both).
    void LeaveLane(std::size_t i, char const* why)
    {
        Walker& w = _walkers[i];
        if (w.lane)
            Mechanic::Cancel(me, w.lane);
        w.lane = {};
        if (!w.partner.IsEmpty() && std::string(why) != "shatter")
            DropShatter(i, why);
        if (w.toSpot >= 0 && std::size_t(w.toSpot) < _spotReserved.size())
            _spotReserved[w.toSpot] = false;
        w.toSpot = -1;
        w.spot = -1;
        bool const shattered = std::string(why) == "shatter";
        w.state = shattered ? WalkerState::Gone : WalkerState::Stone;
        w.reformAtMs = shattered ? _clockMs + Tune::kShatterReformMs : 0;
        if (_package)
            _package->OnMarcherGone(*this, w.guid, why);
    }

    // Decision 1 A: a shattered statue is stone again kShatterReformMs after its burst, on its post when that is free,
    // else on the free ring spot nearest it (ArchaedasLogic.h ReformSpot), and wakes again like any other. No hook: it
    // is a stone statue, not a marcher.
    void UpdateReforms()
    {
        for (std::size_t i = 0; i < _walkers.size(); ++i)
        {
            Walker& w = _walkers[i];
            if (w.state != WalkerState::Gone || _clockMs < w.reformAtMs)
                continue;
            Creature* c = Body(w);
            if (!c || !c->IsAlive())
                continue;
            std::optional<std::size_t> const s = w.post >= 0
                ? ReformSpot(std::size_t(w.post), _spots, FreeSpots()) : std::nullopt;
            if (!s)
            {
                w.reformAtMs = _clockMs + Tune::kShatterReformRetryMs;     // cannot happen on the ring (8 gap slots)
                continue;
            }
            bool const atPost = int32(*s) == w.post;
            Vec2 const at = _spots[*s].at;
            float const facing = atPost ? w.home.GetOrientation() : FacingCenter(at);
            Halt(c);
            c->NearTeleportTo(at.x, at.y, _spotZ[*s], facing);
            c->SetVisible(true);
            Stone(c);
            _spotHolder[*s] = int32(i);
            w.spot = int32(*s);
            w.state = WalkerState::Stone;
            w.reformAtMs = 0;
            ++_reforms;
            Log("statue-reformed", Acore::StringFormat("spot={} post={} n={}", *s, atPost ? 1 : 0, _reforms));
        }
    }

    // The Shatterpoint of walker `i` will not happen: its circle is canceled, the partner walks on with none.
    void DropShatter(std::size_t i, char const* why)
    {
        Walker& w = _walkers[i];
        if (w.shatter)
            Mechanic::Cancel(me, w.shatter);
        if (std::optional<std::size_t> const p = IndexOf(w.partner))
        {
            _walkers[*p].partner = ObjectGuid::Empty;
            _walkers[*p].shatter = {};
            _walkers[*p].shatterAtMs = 0;
        }
        Log("shatter-dropped", Acore::StringFormat("lane={} why={}", w.laneId, why));
        w.partner = ObjectGuid::Empty;
        w.shatter = {};
        w.shatterAtMs = 0;
    }

    // HM2 (the package's own-color stop), or any StopMarcher: stone again where it stands, off the ring.
    void StopWhereItStands(std::size_t i, char const* why)
    {
        Walker& w = _walkers[i];
        Creature* c = Body(w);
        if (c)
        {
            Halt(c);
            Stone(c);
        }
        if (std::string(why) == "touched")
            ++_touched;
        Log("marcher-stopped", Acore::StringFormat("lane={} why={}", w.laneId, why));
        LeaveLane(i, why);
    }

    void UpdateTouches(uint32 diff)
    {
        if (!_package)
            return;
        _touchPollMs += diff;
        if (_touchPollMs < Tune::kTouchPollMs)
            return;
        _touchPollMs = 0;
        std::vector<Player*> const players = FightPlayers();
        for (std::size_t i = 0; i < _walkers.size(); ++i)
        {
            if (_walkers[i].state != WalkerState::Walking)
                continue;
            Creature* c = Body(_walkers[i]);
            if (!c)
                continue;
            for (Player* p : players)
            {
                if (DungeonKit::Distance(XY(c), XY(p)) > Tune::kTouchYd || !UldamanRework::SameFloor(c, p))
                    continue;
                if (_package->OnMarcherTouched(*this, c, p))
                {
                    StopWhereItStands(i, "touched");
                    break;
                }
            }
        }
    }

    // AR1b the bursts, at the meeting.
    void UpdateShatters()
    {
        for (std::size_t i = 0; i < _walkers.size(); ++i)
        {
            Walker& a = _walkers[i];
            if (a.partner.IsEmpty() || !a.shatterAtMs || _clockMs < a.shatterAtMs)
                continue;
            std::optional<std::size_t> const j = IndexOf(a.partner);
            Vec2 const at = a.shatterAt;
            if (Creature* stalker = me->SummonCreature(NPC_LANE_STALKER, At(at, kArchaedasFloorZ),
                    TEMPSUMMON_TIMED_DESPAWN, Tune::kShatterLookMs))
                stalker->CastSpell(stalker, SPELL_SHATTERPOINT_LOOK, true);
            ++_shatters;
            Log("shatterpoint", Acore::StringFormat("at=({:.1f}, {:.1f}) n={}", at.x, at.y, _shatters));
            for (std::optional<std::size_t> const k : { std::optional<std::size_t>(i), j })
            {
                if (!k)
                    continue;
                Walker& w = _walkers[*k];
                if (Creature* c = Body(w))
                {
                    Halt(c);
                    c->InterruptNonMeleeSpells(false);
                    c->SetVisible(false);
                }
                w.partner = ObjectGuid::Empty;
                w.shatter = {};     // the circle resolves on its own (it is the burst)
                w.shatterAtMs = 0;
                LeaveLane(*k, "shatter");
            }
        }
    }

    // ---- AR2 the Guardians, AR3 the Warders -------------------------------------------------------------------------

    void WakeGuardians(char const* why)
    {
        if (_guardiansAwake)
            return;
        _guardiansAwake = true;
        Talk(YELL_GUARDIANS);
        bool const heroic = HeroicNumbers(_mode);
        uint32 n = 0;
        for (Walker& w : _walkers)
        {
            if (w.kind != WalkerKind::Guardian)
                continue;
            Creature* c = Body(w);
            if (!c || !c->IsAlive())
                continue;
            Unstone(c, nullptr, SPELL_STONE_DWARF_AWAKEN_VISUAL);
            c->AddAura(SPELL_WHIRL_LOOK, c);
            w.state = WalkerState::Waking;
            w.stepAtMs = _clockMs + Tune::kGuardianWakeMs;
            w.towardB = true;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(c), Tune::kWhirlRadiusYd(heroic),
                Ms(Tune::kGuardianWakeMs));
            ref.Persistent(Ms(Tune::kWhirlLifeMs), Ms(Tune::kWhirlTickMs)).Damage(Tune::kWhirlPctPerSec(heroic))
                .TankDamage(Tune::kWhirlPctPerSec(heroic)).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_WHIRL_HIT)
                .Within(_bounds).Tag(TAG_WHIRL);
            w.whirl = ref.Handle();
            ++n;
        }
        Log("guardians", Acore::StringFormat("n={} radius={:.0f} pct={:.0f} why={}", n, Tune::kWhirlRadiusYd(heroic),
            Tune::kWhirlPctPerSec(heroic), why));
    }

    void WakeWarders(char const* why)
    {
        if (_wardersAwake)
            return;
        _wardersAwake = true;
        Talk(YELL_WARDERS);
        uint32 n = 0;
        for (std::size_t i = 0; i < _walkers.size(); ++i)
        {
            Walker& w = _walkers[i];
            if (w.kind != WalkerKind::Warder)
                continue;
            Creature* c = Body(w);
            if (!c || !c->IsAlive())
                continue;
            Unstone(c, nullptr, SPELL_STONE_DWARF_AWAKEN_VISUAL);
            w.state = WalkerState::Waking;
            w.gap = NearestGap(XY(c));
            w.stepAtMs = _clockMs + Tune::kWarderWakeMs;
            std::size_t const next = NextWarderGap(w.gap, [](uint32 n) { return urand(0, n - 1); });
            w.leg = DrawLeg(i, c->GetPosition(), next, Tune::kWarderWakeMs);
            w.gap = next;
            w.legTo = At(WarderGapPoint(next), kArchaedasFloorZ);
            w.legEndMs = w.stepAtMs + WalkMs(DungeonKit::Distance(XY(c), WarderGapPoint(next)), Tune::kWarderSpeed);
            w.nextLeg = {};
            w.crackDueMs = w.stepAtMs + Tune::kCrackEveryMs;
            ++n;
        }
        Log("warders", Acore::StringFormat("n={} why={}", n, why));
    }

    // One Warder leg: a 12 yd projectile band tracking it, its knockback away from the leg.
    MechanicHandle DrawLeg(std::size_t i, Position const& from, std::size_t gap, uint64 warnMs)
    {
        Walker const& w = _walkers[i];
        Creature* c = Body(w);
        Vec2 const to = WarderGapPoint(gap);
        float const pct = Tune::kWarderPct(HeroicNumbers(_mode));
        std::shared_ptr<std::vector<QueuedKnock>> const knocks = _knocks;
        QueuedKnock const leg{ ObjectGuid::Empty, { from.GetPositionX(), from.GetPositionY() }, to };
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(from), BossMechanics::Anchor(At(to,
            kArchaedasFloorZ)), Tune::kWarderRadiusYd * 2.f, Ms(std::max<uint64>(warnMs, kWarningFloorMs)));
        ref.Projectile(Tune::kWarderSpeed).ProjectileUnit(c).Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL)
            .Spell(SPELL_WARDER_HIT).Within(_bounds).Tag(TAG_WARDER)
            .OnHit([knocks, leg](Unit* hit)
            {
                if (hit && hit->IsPlayer())
                    knocks->push_back({ hit->GetGUID(), leg.from, leg.to });
            });
        return ref.Handle();
    }

    void UpdatePatrols()
    {
        bool const heroic = HeroicNumbers(_mode);
        for (std::size_t i = 0; i < _walkers.size(); ++i)
        {
            Walker& w = _walkers[i];
            if (w.state != WalkerState::Waking && w.state != WalkerState::Patrol)
                continue;
            Creature* c = Body(w);
            if (!c || !c->IsAlive())
                continue;
            if (w.kind == WalkerKind::Guardian)
            {
                if (w.state == WalkerState::Waking)
                {
                    if (_clockMs < w.stepAtMs)
                        continue;
                    w.state = WalkerState::Patrol;
                    GuardianStep(w, c);
                    continue;
                }
                Position const& goal = w.towardB ? w.patrolB : w.patrolA;
                if (DungeonKit::Distance(XY(c), { goal.GetPositionX(), goal.GetPositionY() }) <= Tune::kArriveYd
                    || _clockMs >= w.legEndMs + Tune::kArriveGraceMs)
                {
                    w.towardB = !w.towardB;
                    GuardianStep(w, c);
                }
                continue;
            }
            // a Warder
            if (w.state == WalkerState::Waking)
            {
                if (_clockMs < w.stepAtMs)
                    continue;
                w.state = WalkerState::Patrol;
                c->GetMotionMaster()->MovePoint(kPointLeg, w.legTo, FORCED_MOVEMENT_WALK, Tune::kWarderSpeed);
                continue;
            }
            bool const there = DungeonKit::Distance(XY(c), { w.legTo.GetPositionX(), w.legTo.GetPositionY() })
                <= Tune::kArriveYd;
            // the next leg is drawn kWarderNextLegLeadMs before the arrival (or at an early arrival, at the floor)
            if (!w.nextLeg && (there || _clockMs + Tune::kWarderNextLegLeadMs >= w.legEndMs))
            {
                w.nextGap = NextWarderGap(w.gap, [](uint32 n) { return urand(0, n - 1); });
                w.nextTo = At(WarderGapPoint(w.nextGap), kArchaedasFloorZ);
                w.nextLeg = DrawLeg(i, w.legTo, w.nextGap, w.legEndMs > _clockMs ? w.legEndMs - _clockMs : 0);
            }
            if (there || _clockMs >= w.legEndMs + Tune::kArriveGraceMs)
            {
                if (w.leg)
                    Mechanic::Cancel(me, w.leg);
                w.leg = w.nextLeg;
                w.nextLeg = {};
                w.gap = w.nextGap;
                w.legTo = w.nextTo;
                w.legEndMs = _clockMs + WalkMs(DungeonKit::Distance(XY(c), { w.legTo.GetPositionX(),
                    w.legTo.GetPositionY() }), Tune::kWarderSpeed);
                c->GetMotionMaster()->MovePoint(kPointLeg, w.legTo, FORCED_MOVEMENT_WALK, Tune::kWarderSpeed);
            }
            if (_clockMs >= w.crackDueMs)
            {
                Crack(w, c, heroic);
                w.crackDueMs = NextDue(w.crackDueMs, Tune::kCrackEveryMs, _clockMs);
            }
        }
    }

    void GuardianStep(Walker& w, Creature* c)
    {
        Position const& goal = w.towardB ? w.patrolB : w.patrolA;
        w.legEndMs = _clockMs + WalkMs(DungeonKit::Distance(XY(c), { goal.GetPositionX(), goal.GetPositionY() }),
            Tune::kGuardianSpeed);
        c->GetMotionMaster()->MovePoint(kPointPatrol, goal, FORCED_MOVEMENT_WALK, Tune::kGuardianSpeed);
    }

    // AR3 the crack behind a Warder: a lasting 3 yd circle (8 s, a tick a second), every second crack with a look.
    void Crack(Walker& w, Creature* c, bool heroic)
    {
        Position const at = c->GetPosition();
        DungeonKit::LingerSpec spec;
        spec.duration = Ms(Tune::kCrackMs);
        spec.tick = Ms(Tune::kCrackTickMs);
        spec.pct = Tune::kCrackPctPerSec(heroic);
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_CRACK_HIT;
        spec.slow = false;
        spec.tag = TAG_CRACK;
        Track(DungeonKit::Linger(me, BossMechanics::Shapes::Circle(BossMechanics::Anchor(at), Tune::kCrackRadiusYd),
            spec).Within(_bounds).Handle());
        if (++w.cracks % Tune::kCrackLookEvery == 0)
            if (Creature* stalker = me->SummonCreature(NPC_LANE_STALKER, at, TEMPSUMMON_TIMED_DESPAWN, Tune::kCrackMs))
                stalker->AddAura(SPELL_CRACK_LOOK, stalker);
    }

    // ---- AR4 Tremor ------------------------------------------------------------------------------------------------

    bool StartTremor()
    {
        me->StopMoving();   // rule 15
        if (me->CastSpell(me, SPELL_TREMOR_BAR, false) != SPELL_CAST_OK)
        {
            Log("tremor-refused");
            return false;
        }
        bool const heroic = HeroicNumbers(_mode);
        Talk(EMOTE_TREMOR);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kTremorRadiusYd,
            Ms(Tune::kTremorCastMs));
        ref.Damage(Tune::kTremorPct(heroic)).TankDamage(Tune::kTremorPct(heroic)).School(SPELL_SCHOOL_NATURE)
            .Spell(SPELL_TREMOR_HIT).Within(_bounds).Tag(TAG_TREMOR);
        _tremor = ref.Handle();
        Track(_tremor);
        ++_tremors;
        Log("tremor", Acore::StringFormat("n={} pct={:.0f}", _tremors, Tune::kTremorPct(heroic)));
        return true;
    }

    // ---- AR5 Hardening ---------------------------------------------------------------------------------------------

    bool Harden(Player* forced)
    {
        Player* target = forced;
        if (!target)
        {
            std::vector<Player*> pool;
            for (Player* p : FightPlayers())
                if (!p->HasAura(SPELL_HARDENING))
                    pool.push_back(p);
            if (pool.empty())
                return false;
            target = pool[urand(0, uint32(pool.size() - 1))];
        }
        if (!target || target->HasAura(SPELL_HARDENING))
            return false;
        me->CastSpell(target, SPELL_HARDENING, true);
        Aura* aura = target->GetAura(SPELL_HARDENING, me->GetGUID());
        if (!aura)
        {
            Log("hardening-refused", target->GetName());
            return false;
        }
        aura->SetDuration(HardeningAuraLeftMs(0));     // the script's 10 s plus the slack (R-2-S3 M-2)
        _carriers.push_back({ target->GetGUID(), _clockMs });
        ++_hardenings;
        Log("hardening", Acore::StringFormat("n={} on={}", _hardenings, target->GetName()));
        return true;
    }

    void UpdateHardening()
    {
        bool const heroic = HeroicNumbers(_mode);
        for (auto it = _carriers.begin(); it != _carriers.end();)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, it->player);
            uint32 const elapsed = uint32(_clockMs - it->appliedMs);
            Aura* aura = p ? p->GetAura(SPELL_HARDENING, me->GetGUID()) : nullptr;
            if (!p || !p->IsAlive())
            {
                it = _carriers.erase(it);
                continue;
            }
            if (!aura)
            {
                ++_hardeningsDispelled;
                Log("hardening-dispelled", Acore::StringFormat("on={} after={}ms", p->GetName(), elapsed));
                it = _carriers.erase(it);
                continue;
            }
            if (HardeningPetrifies(elapsed))
            {
                p->RemoveAura(aura);
                me->CastSpell(p, SPELL_HARDENED, true);
                int32 const amount = int32(RefFlatOn(p, Tune::kHardenedPct(heroic)));
                if (amount > 0)
                    me->CastCustomSpell(p, SPELL_HARDENED_HIT, &amount, nullptr, nullptr, true);
                ++_hardeneds;
                Log("hardened", Acore::StringFormat("on={} pct={:.0f}", p->GetName(), Tune::kHardenedPct(heroic)));
                it = _carriers.erase(it);
                continue;
            }
            uint32 const want = HardeningStacksAt(elapsed);
            if (aura->GetStackAmount() < want)
            {
                aura->ModStackAmount(int32(want) - int32(aura->GetStackAmount()));
                aura->SetDuration(HardeningAuraLeftMs(elapsed));   // a stack never resets the 10 s clock
            }
            ++it;
        }
    }

    // ---- the knockbacks (s7 #26 (k) A), from the registry's hits ---------------------------------------------------

    void FlushKnocks()
    {
        if (_knocks->empty())
            return;
        std::vector<QueuedKnock> knocks;
        knocks.swap(*_knocks);
        for (QueuedKnock const& k : knocks)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, k.player);
            if (!Counts(p) || !UldamanRework::SameFloor(me, p))
                continue;
            Knock const throwTo = KnockFromLane(k.from, k.to, XY(p));
            Vec2 const src = DungeonKit::Advance(XY(p), throwTo.bearing, -1.f);
            p->KnockbackFrom(src.x, src.y, DungeonKit::PushSpeedXY(throwTo.distance, Tune::kKnockSpeedZ),
                Tune::kKnockSpeedZ);
        }
    }

    // ---- the health marks ------------------------------------------------------------------------------------------

    void UpdateMarks()
    {
        float const pct = me->GetHealthPct();
        for (HealthMark const& m : TakeCrossed(_marks, pct))
        {
            switch (m.what)
            {
                case Mark::Guardians:
                    WakeGuardians("70%");
                    break;
                case Mark::Warders:
                    WakeWarders("40%");
                    break;
                case Mark::Step:
                    ++_steps;
                    Log("step", Acore::StringFormat("at={:.0f}% per-wake={}", m.pct, MarchersPerWakeNow()));
                    break;
            }
        }
        if (!_package)
            return;
        for (float const t : _thresholds.Crossed(pct))
        {
            Log("threshold", Acore::StringFormat("at={:.0f}% health={:.1f}%", t, pct));
            _package->OnHealthPct(*this, t);
        }
    }

    // SP Bots: the walkers and the stalkers are hazards, never targets; Hardening on the dispel list (the expected
    // Magic dispel); no interrupt (the kick table); the shapes are registry kinds.
    void Describe()
    {
        BossMechanics::Descriptor d;
        for (uint32 const entry : { uint32(NPC_EARTHEN_CUSTODIAN), uint32(NPC_EARTHEN_HALLSHAPER),
                uint32(NPC_EARTHEN_GUARDIAN), uint32(NPC_VAULT_WARDER), uint32(NPC_LANE_STALKER) })
            d.ignores.emplace_back(entry);
        d.dispels.emplace_back(SPELL_HARDENING, Tune::kHardeningDispelPriority);
        if (_package)
            _package->DescribeExtra(*this, d);
        Mechanic::Describe(me, std::move(d));
    }

    // The fight's state: the package undoes its own first (OnEnd), then nothing of D9's is left: no handle, aura, lane
    // or summon; a wipe sends every walker home, stone again and visible (rule 42); his death despawns them (Destroy
    // Earthen Guards); his health given back (Reset, evade, death; RB-1).
    void Cleanup(bool won)
    {
        bool const wasEngaged = _engaged;
        if (wasEngaged && _package)
            _package->OnEnd(*this, won);    // first, with the fight still usable (ArchaedasFight.h)
        _engaged = false;
        _package.reset();
        _thresholds.Clear();
        _marks.clear();

        if (me->IsInWorld())
        {
            if (won)
                me->CastSpell(me, SPELL_DESTROY_EARTHEN_GUARDS, true);     // kept (stock row 23)
            for (std::size_t i = 0; i < _walkers.size(); ++i)
            {
                Walker& w = _walkers[i];
                for (MechanicHandle const h : { w.lane, w.shatter, w.whirl, w.leg, w.nextLeg })
                    if (h)
                        Mechanic::Cancel(me, h);
                Creature* c = Body(w);
                if (!c)
                    continue;
                if (won)
                {
                    c->DespawnOrUnsummon(Milliseconds(1500));      // the stock rows 24-28 (the spell's hit too)
                    continue;
                }
                Restore(w, c);
            }
        }
        _walkers.clear();
        _spots.clear();
        _spotZ.clear();
        _spotHolder.clear();
        _spotReserved.clear();
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        _knocks->clear();
        _carriers.clear();
        _tremor = {};
        me->RemoveAurasDueToSpell(SPELL_WAKE_BEAM);     // the statues' beams land on him
        if (instance)
            for (uint32 const spell : { uint32(SPELL_HARDENING), uint32(SPELL_HARDENED) })
                instance->DoRemoveAurasDueToSpellOnPlayers(spell);
        summons.DespawnAll();
        if (me->IsAlive() && !won && _baseHealth && me->GetMaxHealth() != _baseHealth)
            SetCreatureHealth(me, _baseHealth);
        _arena.Reset();
        _mode = Mode::Normal;
        _clockMs = 0;
        _wakeDueMs = _tremorDueMs = _hardeningDueMs = 0;
        _lastKillLineMs = 0;
        _touchPollMs = 0;
        _steps = 0;
        _laneSeq = 0;
        _guardiansAwake = _wardersAwake = _wakesHeld = _ceilingLogged = false;
        _wakes = _marchersWoken = _shatters = _reforms = _touched = _tremors = _hardenings = _hardeneds = 0;
        _hardeningsDispelled = 0;
    }

    // A wipe: the walker back on its post, stone again (rule 42, s7 #18 A); a shattered one shown again.
    void Restore(Walker const& w, Creature* c)
    {
        if (!c->IsAlive())
            return;     // never killed (not attackable); the respawn brings it back stone (its addon aura)
        Halt(c);
        c->InterruptNonMeleeSpells(false);
        c->RemoveAurasDueToSpell(SPELL_WHIRL_LOOK);
        c->RemoveAurasDueToSpell(SPELL_WAKE_BEAM);
        c->SetVisible(true);
        Position const& h = w.home;
        if (c->GetExactDist2d(h.GetPositionX(), h.GetPositionY()) > 0.5f)
            c->NearTeleportTo(h.GetPositionX(), h.GetPositionY(), h.GetPositionZ(), h.GetOrientation());
        else
            c->SetFacingTo(h.GetOrientation());
        Stone(c);
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena const _room;
    BossMechanics::SpotBounds const _bounds;
    std::unique_ptr<ArchaedasHardMode> _package;
    ThresholdLatch _thresholds;
    std::vector<HealthMark> _marks;
    std::vector<Walker> _walkers;
    std::vector<RingSpot> _spots;
    std::vector<float> _spotZ;
    std::vector<int32> _spotHolder;         // the walker index standing on a spot (-1: vacated or a free gap slot)
    std::vector<bool> _spotReserved;        // a lane ends there
    std::shared_ptr<std::vector<QueuedKnock>> _knocks = std::make_shared<std::vector<QueuedKnock>>();
    std::vector<HardeningCarrier> _carriers;
    std::vector<MechanicHandle> _live;
    MechanicHandle _tremor;
    Mode _mode = Mode::Normal;
    uint64 _clockMs = 0;                    // ms since the pull: every timer of the fight
    uint64 _wakeDueMs = 0;
    uint64 _tremorDueMs = 0;
    uint64 _hardeningDueMs = 0;
    uint64 _lastKillLineMs = 0;
    uint32 _wakeInMs = 0;                   // the altar's 4 s (out of combat)
    uint32 _touchPollMs = 0;
    uint32 _steps = 0;                      // the 20% marks crossed (heroic, the hard mode)
    uint32 _laneSeq = 0;
    uint32 _baseHealth = 0;                 // his template health (the hard mode's 1,066,667 is undone to it)
    uint32 _wakes = 0;
    uint32 _marchersWoken = 0;
    uint32 _shatters = 0;
    uint32 _reforms = 0;
    uint32 _touched = 0;
    uint32 _tremors = 0;
    uint32 _hardenings = 0;
    uint32 _hardeneds = 0;
    uint32 _hardeningsDispelled = 0;
    bool _guardiansAwake = false;
    bool _wardersAwake = false;
    bool _wakesHeld = false;
    bool _ceilingLogged = false;
    bool _engaged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// The earthen (7076, 7077, 7309, 10120): bodies Archaedas drives (their stock SmartAI dropped by the rev). Never
// attack, never evade, never walk on their own; Destroy Earthen Guards 10604 despawns them (the stock rows' spell hit).
// ---------------------------------------------------------------------------------------------------------------------

struct npc_uldaman_earthen_walker : public ScriptedAI
{
    explicit npc_uldaman_earthen_walker(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void SpellHit(Unit* /*caster*/, SpellInfo const* spell) override
    {
        if (spell && spell->Id == SPELL_DESTROY_EARTHEN_GUARDS)
            me->DespawnOrUnsummon();
    }

    void UpdateAI(uint32 /*diff*/) override { }
};

// The lane stalker 301255: the Shatterpoint bursts and the Warders' crack looks; only stands there.
struct npc_uldaman_lane_stalker : public NullCreatureAI
{
    explicit npc_uldaman_lane_stalker(Creature* creature) : NullCreatureAI(creature) { }
};

// ArchaedasFight.h's registry.
namespace UldamanArchaedas
{
    void RegisterArchaedasHardMode(ArchaedasHardModeFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<ArchaedasHardMode> CreateArchaedasHardMode(ArchaedasFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    bool ArchaedasHardModeRegistered()
    {
        return static_cast<bool>(Factory());
    }

    ArchaedasFight* FindArchaedasFight(Map* map)
    {
        InstanceMap* instanceMap = map ? map->ToInstanceMap() : nullptr;
        InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
        if (!script || map->GetId() != kMapUldaman)
            return nullptr;
        Creature* boss = map->GetCreature(script->GetGuidData(kGuidBossBase + BOSS_ARCHAEDAS));
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_archaedas_rework*>(boss->AI());
        return ai && ai->Engaged() ? ai : nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest uldaman archaedas <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_archaedas_rework* ArchaedasAI(ChatHandler* handler)
    {
        Creature* boss = UldamanTest::FindBoss(handler, NPC_ARCHAEDAS);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_archaedas_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{} does not run the reworked script.", boss->GetName());
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_archaedas_rework::TestMechanic mechanic, char const* what)
    {
        boss_archaedas_rework* ai = ArchaedasAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic, handler->getSelectedPlayerOrSelf());
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Archaedas: {}.", what);
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return UldamanTest::ShowBossInfo(handler, NPC_ARCHAEDAS, BOSS_ARCHAEDAS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_archaedas_rework* ai = ArchaedasAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Archaedas: {}", ai->TestState());
        return true;
    }

    bool HandleWake(ChatHandler* handler)
    {
        return Fire(handler, boss_archaedas_rework::TestMechanic::Wake, "a wake (AR1; the mode's count)");
    }

    bool HandleTremor(ChatHandler* handler)
    {
        return Fire(handler, boss_archaedas_rework::TestMechanic::Tremor, "Tremor (AR4)");
    }

    bool HandleHarden(ChatHandler* handler)
    {
        return Fire(handler, boss_archaedas_rework::TestMechanic::Harden, "Hardening on the selected player (AR5)");
    }

    bool HandleGuardians(ChatHandler* handler)
    {
        return Fire(handler, boss_archaedas_rework::TestMechanic::Guardians, "the Guardians wake (AR2)");
    }

    bool HandleWarders(ChatHandler* handler)
    {
        return Fire(handler, boss_archaedas_rework::TestMechanic::Warders, "the Warders wake (AR3)");
    }

    // `.dbtest uldaman archaedas heroic [0|1]`: the heroic form on a normal map until the end of the pull.
    bool HandleHeroic(ChatHandler* handler, Optional<uint32> on)
    {
        boss_archaedas_rework* ai = ArchaedasAI(handler);
        if (!ai)
            return false;
        if (!ai->TestHeroic(on.value_or(1) != 0))
        {
            handler->SendErrorMessage("Only in combat and not in the hard mode.");
            return false;
        }
        handler->SendSysMessage("Set until the end of the pull (the reference row stays the map's).");
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "wake",      HandleWake,      SEC_GAMEMASTER, Console::No },
            { "tremor",    HandleTremor,    SEC_GAMEMASTER, Console::No },
            { "harden",    HandleHarden,    SEC_GAMEMASTER, Console::No },
            { "guardians", HandleGuardians, SEC_GAMEMASTER, Console::No },
            { "warders",   HandleWarders,   SEC_GAMEMASTER, Console::No },
            { "heroic",    HandleHeroic,    SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_archaedas_rework()
{
    if (kBound)
        RegisterDungeonReworkCreatureAI(boss_archaedas_rework, UldamanRework::kInstanceScriptName);
    if (kBound)
        RegisterDungeonReworkCreatureAI(npc_uldaman_earthen_walker, UldamanRework::kInstanceScriptName);
    if (kBound)
        RegisterDungeonReworkCreatureAI(npc_uldaman_lane_stalker, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("archaedas", TestCommands());
}
