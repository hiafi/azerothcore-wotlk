/*
 * mod-dungeon-bosses, Sunken Temple D7: Atal'alarion (8580), from the stub WP-S0 pre-wired (handoff section 3.2). Build
 * spec docs/dungeons/sunken-temple-rework.md S:1547-1818 (heroic S:1623, Build spec S:1788), handoff section 3.5 D7
 * digest; the pure half (ids, Tune, the chain order, the seal judge, Fury and Unbound, the throw's length, the
 * summary) is AtalalarionLogic.h; the hard mode's hooks are AtalalarionFight.h (D7H's package).
 *
 *   slot      SLOT_ATALALARION (0); ScriptName boss_atalalarion_rework (bound by
 *             source/npcs/sunken_temple/atalalarion.py)
 *   numbers   SunkenTempleRework::Health::kAtalalarion (section 3.6; HealthModifier::kAtalalarion); the hard mode's
 *             Health::kAtalHardMode is D7H's (OnEngage)
 *   spells    kSpellsAtalalarion 224240-224252; creature 302190 (the Chain Stalker); GO 301623 (the seal circle)
 *   notes     the optional wing (the main level's section); spawn 34521 moved by the S0 rev to kAtalalarionSpawn (phase
 *             1, no path). The instance summons the Idol of Hakkar where he falls (rule 161: OnUnitDeath keeps the
 *             spot, BossAI::JustDied sets the slot DONE, OnAtalalarionState(DONE) calls RefreshIdol), decides the
 *             hard mode at his pull (DATA_ATAL_HM_PULL; armed by the sixth statue on heroic), lights the loot bit and
 *             writes SLOT_HM_ATALALARION at a hard mode kill. Immunity: S0 binds row 1982 (-93 plus STUN): Bound's
 *             hold and stun are scripted (SetControlled), never an aura his immunity refuses (rule 17).
 *
 * The fight (normal / heroic; AtalalarionLogic.h has the numbers), a 20 s cycle from the pull:
 *   Chains        at 20 s of each cycle the chain falls into a lit seal (6 yd): normal the next round the ring (circle
 *                 and glow 8 s ahead), heroic the number order, each statue once (glow 20 s, circle 5 s ahead; six
 *                 chains, then none). The bots' tank Park is registered with the glow (tag 1540), held while a bar
 *                 casts and armed again, a new mechanic, at the bar's end (ParkSegments: each piece under BM's hold
 *                 cap). In the circle he is Bound 6 s (rooted, stunned 2 s, +30% taken) and roars (10% / 15%);
 *                 outside it the chain lashes everyone (25% / 50%, tag 1541) and he gains Unbound.
 *   Fury (H)      +2% a whole second since the last bind; cleared by a bind; the aura's stacks show the percent.
 *   Ground Tremor at 6 s: the 3 s bar, the emote, a 20 yd RunOut from him (tag 1542) with a 2 s stun rider.
 *   Sweeping Slam at 12 s: the 2 s bar, a 10 yd Frontal (tag 1543, Weakened, a 20 yd throw next tick, RB-64); the
 *                 tank's own 40% / 50% and throw as the bar lands; the bot tank's Spot toward the next seal (1544).
 *   Let the Blood Flow  at 16 s: the yell, a 12 s bleed on 2 / 3 random players (tag 1545 in the log).
 *   Rule 148      heroic: every avoidable pct through Fury, then Unbound, at registration; normal: Unbound grows the
 *                 melee (DamageDealt), the roar and the bleed only.
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The stock SmartAI of 8580 (rows 1-7: the phase flip, the aggro
 * and summon yells, Sweeping Slam 12887, Ground Tremor 6524, the death's GO flags and instance data) and its one
 * condition are dropped by the D7 rev and replaced here; 12887 and 6524 are never cast.
 */

#include "ArenaGuard.h"
#include "AtalalarionFight.h"
#include "AtalalarionLogic.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicTelegraph.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using namespace Atalalarion;
using AtalalarionRework::ChainResult;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using Atalalarion::kKey;

namespace
{
    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // The bars (rule 86: the kit's latch). Neither is kickable (InterruptFlags 0): the registry's shapes are the
    // warning, and his one kick is the hard mode's taken Volley (the kick table).
    constexpr DungeonKit::BarSpec kTremorBar{ .spell = SPELL_TREMOR_BAR, .tag = TAG_BAR_TREMOR, .name = "tremor",
        .kickable = false };
    constexpr DungeonKit::BarSpec kSlamBar{ .spell = SPELL_SLAM_BAR, .tag = TAG_BAR_SLAM, .name = "slam",
        .kickable = false };

    // A seal's Park with no end of its own (the hard mode's LightSeal with parkMs 0): the chain or UnlightSeal ends it.
    constexpr uint32 kOpenParkMs = 600000;
}

struct boss_atalalarion_rework : public BossAI, public AtalalarionRework::AtalalarionFight
{
    explicit boss_atalalarion_rework(Creature* creature)
        : BossAI(creature, SLOT_ATALALARION), _arena(ArenaFor(SLOT_ATALALARION), LeashOptions(kKey)),
        _bounds(FloorBounds(SLOT_ATALALARION)), _floor(FloorPolygon(SLOT_ATALALARION))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        _bars.Cancel(me);
        Cleanup();
        _bars.Reset();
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
        _heroic = DungeonKit::IsHeroicMap(me);
        _c = Counters{};
        _fighting = true;
        _autoChains = true;
        _ringStart = NearestSeal(DungeonKit::PlaneOf(me));
        _nextTremorAt = Tune::kTremorAtMs;
        _nextSlamAt = Tune::kSlamAtMs;
        _nextBleedAt = Tune::kBleedAtMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_ATALALARION;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        // The hard mode (section 3.7): the instance decided at the slot's IN_PROGRESS (inside BossAI's engage).
        _hardMode = instance && instance->GetData(DATA_ATAL_HM_PULL) != 0;
        if (_hardMode)
        {
            _package = AtalalarionRework::CreateWardensReturn(*this);
            if (!_package)
                DungeonKit::LogMechanic(kLogDungeon, kKey, "atalhm", "no-package");
        }
        // The bots' boss data: nothing to kick, dispel or kill first on normal and heroic (the bleed is Physical);
        // the package's entries go in first, then anything it Arms or Takes edits it (Mechanic::EditDescriptor).
        BossMechanics::Descriptor d;
        if (_package)
            _package->DescribeExtra(*this, d);
        Mechanic::Describe(me, std::move(d));
        if (_package)
            _package->OnEngage(*this);
        OnBossPull(me, kKey, _hardMode);
        Talk(YELL_AT_AGGRO);
        Log("pull", Acore::StringFormat("heroic={} hardmode={} ring_start={} auto_chains={}", _heroic ? 1 : 0,
            _hardMode ? 1 : 0, _ringStart, _autoChains ? 1 : 0));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        _bars.Cancel(me);
        EndFight("evade");
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(SAY_AT_DEATH);
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("killer={} hardmode={}",
            killer ? killer->GetName() : "none", _hardMode ? 1 : 0));
        EndFight("death");
        _bars.Reset();
        Cleanup(true);
        BossAI::JustDied(killer);   // the slot DONE: the instance's Idol (rule 161) and the hard mode kill slot
    }

    // The chain's ends live in their own set (Cleanup despawns them); never zoned into combat. A package unit made
    // with Summon(..., zoneInCombat=false) (a pit Defender in his jump) stays out too (R-1 GC n1): BossAI's own
    // JustSummoned would zone it.
    void JustSummoned(Creature* summon) override
    {
        if (summon->GetEntry() == NPC_CHAIN_STALKER)
        {
            summon->SetReactState(REACT_PASSIVE);
            _looks.Add(summon);
            return;
        }
        summons.Summon(summon);
        if (ZoneOnSummon(me->IsEngaged(), _summonZone))
            DoZoneInCombat(summon);
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (summon->GetEntry() == NPC_CHAIN_STALKER)
        {
            _looks.Remove(summon->GetGUID());
            return;
        }
        BossAI::SummonedCreatureDespawn(summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        BossAI::SummonedCreatureDies(summon, killer);
        if (_package && summon && summon->GetEntry() != NPC_CHAIN_STALKER)
            _package->OnSummonDied(*this, summon, killer);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
        if (_package)
            _package->OnSpellCast(*this, spell);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
        if (_package)
            _package->OnSpellFailed(*this, spell);
    }

    // Rule 148 on his melee: normal Unbound, heroic Fury and Unbound (the registry's and the script's hits take the
    // same factor at their own registration; IGNORE_CASTER_MODIFIERS keeps them out of here).
    // A landed swing also goes to the package first (the taken Rending's bleed per swing, R-1 GC M1): his own swing
    // on his victim only (RF-1A MN-1). A split aura (Hand of Sacrifice, Divine Sacrifice) deals its share of any hit,
    // spells and bleed ticks too, as DIRECT_DAMAGE to its caster, so the latch (set around DoMeleeAttackIfReady) and
    // the victim check keep those out.
    void DamageDealt(Unit* victim, uint32& damage, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        if (!_fighting || type != DIRECT_DAMAGE)
            return;
        if (_package && victim && _swinging && victim == me->GetVictim())
            _package->OnMeleeHit(*this, victim);
        if (!damage)
            return;
        float const factor = MeleeFactor(_heroic, FuryPct(), _unbound);
        if (factor > 1.f)
            damage = uint32(std::lround(float(damage) * factor));
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (_package && _fighting)
            _package->OnDamageTaken(*this, attacker, damage);
    }

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))       // rule 86: every tick, before any gate
            OnBarEnded(*r);
        WatchArming();
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        HandleThrows();
        UpdateBound();
        UpdateFury(diff);
        UpdateChains();
        UpdateCycle();
        UpdateTremorLook();
        if (_package)
            _package->OnUpdate(*this, diff);

        if (_bars.Busy(me) || Stunned() || PackageBusy())
            return;     // a bar, the bind's stun, or the package's bar: no melee
        _swinging = true;   // DamageDealt: this swing's own hit (RF-1A MN-1)
        DoMeleeAttackIfReady();
        _swinging = false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AtalalarionFight (AtalalarionFight.h): what D7 offers the hard mode package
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
        _summonZone = zoneInCombat;         // read by JustSummoned, which runs inside SummonCreature
        Creature* summon = me->SummonCreature(entry, at, despawnMs ? TEMPSUMMON_TIMED_DESPAWN
            : TEMPSUMMON_MANUAL_DESPAWN, despawnMs);
        _summonZone = true;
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

    void Log(char const* mechanic, std::string const& detail = {}) override
    {
        LogFiring(me, kKey, mechanic, uint32(_fightMs), detail);
    }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> players;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
            if (Player* player = ref->GetVictim() ? ref->GetVictim()->ToPlayer() : nullptr)
                if (CountsAsPlayer(player) && player->IsInMap(me) && me->IsWithinDist2d(player, Tune::kFightRangeYd))
                    players.push_back(player);
        return players;
    }

    void SetAutoChains(bool on) override
    {
        if (_autoChains == on)
            return;
        _autoChains = on;
        if (!on)
        {
            if (ValidStatue(_autoStatue))
                UnlightSeal(_autoStatue);
            _autoStatue = 0;
            _autoGlowDone = false;
            _autoCircleDone = false;
        }
        Log("auto-chains", Acore::StringFormat("on={} chains={}", on ? 1 : 0, _c.chains));
    }

    bool AutoChains() const override { return _autoChains; }

    bool LightSeal(uint32 statue, char const* why, uint32 parkMs) override
    {
        if (!_fighting || !ValidStatue(statue) || StatueSpent(statue))
            return false;
        Glow(statue, parkMs ? parkMs : kOpenParkMs, why);
        Circle(statue, why);
        return true;
    }

    void UnlightSeal(uint32 statue) override
    {
        if (!ValidStatue(statue))
            return;
        SealState& s = _seals[statue - 1];
        for (ObjectGuid* g : { &s.glow, &s.circle })
        {
            if (GameObject* go = g->IsEmpty() ? nullptr : me->GetMap()->GetGameObject(*g))
                go->DespawnOrUnsummon();
            g->Clear();
        }
        if (s.park)
            Mechanic::Cancel(me, s.park);
        s = SealState{};
    }

    bool SealLit(uint32 statue) const override
    {
        if (!ValidStatue(statue))
            return false;
        SealState const& s = _seals[statue - 1];
        return s.lit || s.park || s.parkUntil;
    }

    bool InSeal(uint32 statue) const override
    {
        return Atalalarion::InSeal(DungeonKit::PlaneOf(me), statue);
    }

    ChainResult DropChain(uint32 statue, char const* why) override
    {
        if (!_fighting || !ValidStatue(statue) || StatueSpent(statue))
        {
            Log("chain-refused", Acore::StringFormat("why={} statue={} spent={}", why, statue,
                ValidStatue(statue) && StatueSpent(statue) ? 1 : 0));
            return ChainResult::Refused;
        }
        bool const in = InSeal(statue);
        float const yd = DungeonKit::Distance(DungeonKit::PlaneOf(me), SealOf(statue));
        UnlightSeal(statue);
        if (_heroic)
            _spent |= StatueBit(statue);
        if (_nextSeal == statue)
            _nextSeal = 0;
        ++_c.chains;
        ChainLook(statue, in);
        if (in)
            Bind(statue, why, yd);
        else
            Miss(statue, why, yd);
        if (_package)
            _package->OnChain(*this, statue, in);
        return in ? ChainResult::Bound : ChainResult::Missed;
    }

    bool StatueSpent(uint32 statue) const override { return (_spent & StatueBit(statue)) != 0; }
    uint32 ChainsFallen() const override { return _c.chains; }
    void SetNextSeal(uint32 statue) override { _nextSeal = ValidStatue(statue) ? statue : 0; }
    uint32 NextSeal() const override { return _nextSeal; }

    bool Bound() const override { return _boundUntil != 0; }
    bool Stunned() const override { return _stunUntil != 0; }
    uint64 MsSinceBind() const override { return _fightMs - std::min(_fightMs, _lastBindMs); }
    float FuryPct() const override { return Atalalarion::FuryPct(MsSinceBind(), _heroic); }
    uint32 UnboundStacks() const override { return _unbound; }

    float ScaleHit(float pct) const override
    {
        return ScaledAvoidablePct(pct, _heroic, FuryPct(), _unbound);
    }

    uint32 CycleMs() const override { return Atalalarion::CycleMs(_fightMs); }

    void Say(uint8 group, Unit* target) override
    {
        Talk(group, target);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest sunk atal`
    // ----------------------------------------------------------------------------------------------------------------
    bool HeroicNumbers() const { return _heroic; }

    std::string TestChain(uint32 statue)
    {
        if (!Live())
            return "Atal'alarion is not in combat: pull him first.";
        if (statue)
        {
            ChainResult const r = DropChain(statue, "test");
            return r == ChainResult::Refused ? "refused: a bad number or a spent statue (heroic)." : "";
        }
        if (!_autoChains || !AutoStatue())
            return "no chain is due: give a statue (1-6).";
        _forceChain = true;
        return "";
    }

    std::string TestSeal(uint32 statue)
    {
        if (!Live())
            return "Atal'alarion is not in combat: pull him first.";
        if (!LightSeal(statue, "test", 0))
            return "refused: a bad number (1-6) or a spent statue (heroic).";
        SetNextSeal(statue);
        return "";
    }

    std::string TestBar(bool tremor)
    {
        if (!Live())
            return "Atal'alarion is not in combat: pull him first.";
        if (_bars.Busy(me) || Stunned())
            return "a bar is already running, or he is stunned.";
        bool const started = tremor ? StartTremor("test") : StartSlam("test");
        return started ? "" : "the bar did not start (see the log).";
    }

    std::string TestBleed()
    {
        if (!Live())
            return "Atal'alarion is not in combat: pull him first.";
        Bleed("test");
        return "";
    }

    std::string TestState() const
    {
        std::string lit;
        for (uint32 s = 1; s <= kStatueCount; ++s)
            if (SealLit(s))
                lit += Acore::StringFormat("{}{}", lit.empty() ? "" : ",", s);
        return Acore::StringFormat("t={}s cycle={}s heroic={} hardmode={} auto={} next chain={} at={}s lit={} "
            "next seal={} spent={:#x} bound={} stunned={} fury={:.0f}% unbound={} | {}", _fightMs / 1000,
            Atalalarion::CycleMs(_fightMs) / 1000, _heroic ? 1 : 0, _hardMode ? 1 : 0, _autoChains ? 1 : 0,
            AutoStatue(), ChainAtMs(_autoIndex) / 1000, lit.empty() ? "none" : lit, _nextSeal, _spent,
            Bound() ? 1 : 0, Stunned() ? 1 : 0, FuryPct(), _unbound, SummaryLine(_c));
    }

private:
    struct SealState
    {
        bool lit = false;               // the circle shows
        ObjectGuid glow;                // the statue's glow (GO 148883 on the rim)
        ObjectGuid circle;              // the seal circle (GO 301623 on the floor)
        MechanicHandle park;            // the bots' Park (tag 1540)
        uint64 parkUntil = 0;           // the Park's end (fight ms; 0: none): kept while a bar holds the Park
    };

    bool PackageBusy()
    {
        return _package && _package->Busy(*this);
    }

    // D7H's arming (the sixth statue lit in order on heroic, or the GM's `.dbtest sunk atal hardmode`) ends his
    // banishment: the stock group 0 yell once as the instance's saved flag turns on while he waits (F-1 QUEUE
    // [D7H -> S0/orch]). A flag already set when he spawns or reloads stays quiet.
    void WatchArming()
    {
        bool const armed = instance && instance->GetData(DATA_ATAL_HM_ARMED) != 0;
        bool const waiting = me->IsAlive() && !me->IsInCombat();
        if (BanishmentYellDue(_armedSeen, armed, waiting))
        {
            Talk(YELL_AT_BANISHMENT);
            DungeonKit::LogMechanic(kLogDungeon, kKey, "banishment-yell", "the hard mode armed (group 0)");
        }
        _armedSeen = armed;
    }

    // The statue of the next automatic chain (0: none left, heroic past the sixth, or auto chains off).
    uint32 AutoStatue() const
    {
        if (!_autoChains)
            return 0;
        uint32 const limit = AutoChainLimit(_heroic);
        if (limit && _autoIndex >= limit)
            return 0;
        return ChainStatue(_autoIndex, _heroic, _ringStart);
    }

    // The floor (or the water's surface) at a seal: the circle floats on the 0.83 yd of water (the map's own read;
    // the seal's z when the read fails or strays).
    float SurfaceZ(Vec2 at, float fallback) const
    {
        float ground = fallback;
        float const z = me->GetMap()->GetWaterOrGroundLevel(me->GetPhaseMask(), at.x, at.y, fallback + 2.f, &ground);
        return (z <= INVALID_HEIGHT || std::fabs(z - fallback) > 3.f) ? fallback : z;
    }

    GameObject* SummonLook(uint32 entry, Position const& at)
    {
        float const o = at.GetOrientation();
        return me->SummonGameObject(entry, at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), o, 0.f, 0.f,
            std::sin(o / 2.f), std::cos(o / 2.f), 0);
    }

    // ---- the seals --------------------------------------------------------------------------------------------------

    // The statue glows on the rim and the bots' tank starts the walk (section 7 #18 A: the Park from the glow).
    void Glow(uint32 statue, uint32 parkMs, char const* why)
    {
        SealState& s = _seals[statue - 1];
        if (s.glow.IsEmpty())
        {
            Point3 const& st = kStatues[statue - 1];
            if (GameObject* go = SummonLook(GO_STATUE_GLOW, Position(st.x, st.y, st.z, st.o)))
                s.glow = go->GetGUID();
        }
        s.parkUntil = _fightMs + std::max<uint32>(parkMs, 500);
        if (_parksHeld)
            CancelPark(s);      // a bar holds it: its end arms it (ReleaseParks)
        else
            ArmPark(statue);
        Log("glow", Acore::StringFormat("why={} statue={} park={}ms held={} tag={}", why, statue, parkMs,
            _parksHeld ? 1 : 0, uint32(TAG_SEAL_PARK)));
    }

    void CancelPark(SealState& s)
    {
        if (s.park)
            Mechanic::Cancel(me, s.park);
        s.park = {};
    }

    // The seal's Park for the time left to parkUntil: a new BM mechanic each time (its own Park.HoldCapMs clock).
    void ArmPark(uint32 statue)
    {
        SealState& s = _seals[statue - 1];
        CancelPark(s);
        if (s.parkUntil <= _fightMs)
            return;
        Point3 const& seal = kSeals[statue - 1];
        Position const at(seal.x, seal.y, seal.z, 0.f);
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kSealRadiusYd,
            Ms(std::max<uint64>(s.parkUntil - _fightMs, 500)));
        if (ref.IsValid())
        {
            ref.Park(me).NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(TAG_SEAL_PARK);
            s.park = ref.Handle();
        }
    }

    // CLEAR1 F-SEAL: a bar holds every seal's Park (the Slam's Spot wants the tank between him and the seal, the
    // Park wants him past it: both live, the solve kept neither), and its end arms them again for the time left. The
    // Tremor's bar holds them too, so no piece outlasts BM's Park.HoldCapMs (ParkSegments, kBmParkHoldCapMs).
    void HoldParks(char const* bar)
    {
        _parksHeld = true;
        uint32 held = 0;
        for (SealState& s : _seals)
        {
            if (s.park)
                ++held;
            CancelPark(s);
        }
        if (held)
            Log("park-held", Acore::StringFormat("bar={} parks={}", bar, held));
    }

    void ReleaseParks(char const* bar)
    {
        if (!_parksHeld)
            return;
        _parksHeld = false;
        for (uint32 statue = 1; statue <= kStatueCount; ++statue)
        {
            SealState const& s = _seals[statue - 1];
            if (s.parkUntil <= _fightMs)
                continue;
            ArmPark(statue);
            Log("park-armed", Acore::StringFormat("bar={} statue={} park={}ms live={}", bar, statue,
                s.parkUntil - _fightMs, s.park ? 1 : 0));
        }
    }

    // The seal's circle lights on the floor and the boss emote calls it.
    void Circle(uint32 statue, char const* why)
    {
        SealState& s = _seals[statue - 1];
        if (s.lit)
            return;
        s.lit = true;
        Point3 const& seal = kSeals[statue - 1];
        Position const at(seal.x, seal.y, SurfaceZ(seal.XY(), seal.z), 0.f);
        if (GameObject* go = SummonLook(GO_SEAL, at))
            s.circle = go->GetGUID();
        ++_c.seals;
        Talk(EMOTE_AT_SEAL);
        Log("seal", Acore::StringFormat("why={} statue={} n={} at={:.1f},{:.1f},{:.2f}", why, statue, _c.seals,
            at.GetPositionX(), at.GetPositionY(), at.GetPositionZ()));
    }

    // His own chains: the glow (and the Park), the circle, the fall, then the next statue.
    void UpdateChains()
    {
        uint32 const statue = AutoStatue();
        if (!statue)
            return;
        uint64 const at = ChainAtMs(_autoIndex);
        _autoStatue = statue;
        if (!_autoGlowDone && _fightMs + Tune::kGlowLeadMs(_heroic) >= at)
        {
            _autoGlowDone = true;
            SetNextSeal(statue);
            Glow(statue, uint32(at > _fightMs ? at - _fightMs : 0), "clock");
        }
        if (!_autoCircleDone && _fightMs + Tune::kCircleLeadMs(_heroic) >= at)
        {
            _autoCircleDone = true;
            Circle(statue, "clock");
        }
        if (_fightMs < at && !_forceChain)
            return;
        bool const forced = _forceChain;
        _forceChain = false;
        ++_autoIndex;
        _autoStatue = 0;
        _autoGlowDone = false;
        _autoCircleDone = false;
        DropChain(statue, forced ? "test" : "clock");
        uint32 const limit = AutoChainLimit(_heroic);
        if (limit && _autoIndex == limit)
        {
            Talk(YELL_AT_LAST_CHAIN);
            Log("last-chain", Acore::StringFormat("chains={} bound={} missed={} (no chain from here on)", _c.chains,
                _c.bound, _c.missed));
        }
    }

    // The chain's look: a Chain Stalker above the statue channels at him (Bound, 6 s) or into the empty seal (2 s).
    void ChainLook(uint32 statue, bool bound)
    {
        Point3 const& st = kStatues[statue - 1];
        Position const top(st.x, st.y, st.z + Tune::kChainStalkerLiftYd, st.o);
        uint32 const life = (bound ? Tune::kBoundMs : Tune::kChainMissBeamMs) + 500;
        Creature* chain = me->SummonCreature(NPC_CHAIN_STALKER, top, TEMPSUMMON_TIMED_DESPAWN, life);
        if (!chain)
            return;
        Unit* target = me;
        if (!bound)
        {
            Point3 const& seal = kSeals[statue - 1];
            target = me->SummonCreature(NPC_CHAIN_STALKER, Position(seal.x, seal.y, seal.z, 0.f),
                TEMPSUMMON_TIMED_DESPAWN, life);
        }
        if (target)
            chain->CastSpell(target, SPELL_CHAIN_BEAM, true);
    }

    // In the circle: held 6 s, stunned the first 2 (scripted: his immunity refuses a stun aura, rule 17), 30% more
    // damage taken (the aura), Fury cleared, the roar on everyone.
    void Bind(uint32 statue, char const* why, float yd)
    {
        _lastBindMs = _fightMs;
        _boundUntil = _fightMs + Tune::kBoundMs;
        _stunUntil = _fightMs + Tune::kBoundStunMs;
        me->StopMoving();
        me->SetControlled(true, UNIT_STATE_ROOT);
        me->SetControlled(true, UNIT_STATE_STUNNED);
        me->RemoveAurasDueToSpell(SPELL_BOUND);
        me->AddAura(SPELL_BOUND, me);
        me->RemoveAurasDueToSpell(SPELL_FURY);
        _furyShown = 0;
        _furyTickMs = 0;
        ++_c.bound;
        Talk(YELL_AT_BOUND);
        float const pct = ScaledUnboundPct(Tune::kRoarPct(_heroic), _heroic, FuryPct(), _unbound);
        uint32 const hit = HitEveryone(pct, SPELL_SCHOOL_NATURE, SPELL_ROAR, TAG_BLOOD);
        ++_c.roars;
        Log("bound", Acore::StringFormat("why={} statue={} yd={:.1f} chain={} roar={:.1f}% hit={} unbound={} tag={}",
            why, statue, yd, _c.chains, pct, hit, _unbound, uint32(TAG_BOUND)));
    }

    // Outside it: the lash on everyone (at the Unbound he had), then one more Unbound.
    void Miss(uint32 statue, char const* why, float yd)
    {
        float const pct = ScaledAvoidablePct(Tune::kLashPct(_heroic), _heroic, FuryPct(), _unbound);
        uint32 const hit = HitEveryone(pct, SPELL_SCHOOL_SHADOW, SPELL_LASH, TAG_CHAIN_MISSED);
        ++_c.lashes;
        ++_c.missed;
        _unbound = UnboundAfterMiss(_unbound, _heroic);
        _c.maxUnbound = std::max(_c.maxUnbound, _unbound);
        ShowStacks(SPELL_UNBOUND, _unbound);
        Talk(YELL_AT_MISSED);
        Log("missed", Acore::StringFormat("why={} statue={} yd={:.1f} chain={} lash={:.1f}% hit={} unbound={} "
            "fury={:.0f}% tag={}", why, statue, yd, _c.chains, pct, hit, _unbound, FuryPct(),
            uint32(TAG_CHAIN_MISSED)));
    }

    // A RegistryHit on every fight player (the tank row on the tank), no Weakened: the roar and the lash.
    uint32 HitEveryone(float pct, uint8 school, uint32 spell, uint32 tag)
    {
        GuidSet all;
        for (Player* p : FightPlayers())
            all.insert(p->GetGUID());
        if (all.empty())
            return 0;
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = school;
        spec.spellId = spell;
        spec.weakened = false;
        spec.tag = tag;
        DungeonKit::RegistryHit(me, all, spec);
        return uint32(all.size());
    }

    // The bind's hold ends: the stun at 2 s, the root at 6 s.
    void UpdateBound()
    {
        if (_stunUntil && _fightMs >= _stunUntil)
        {
            _stunUntil = 0;
            me->SetControlled(false, UNIT_STATE_STUNNED);
        }
        if (_boundUntil && _fightMs >= _boundUntil)
        {
            _boundUntil = 0;
            me->SetControlled(false, UNIT_STATE_ROOT);
            me->RemoveAurasDueToSpell(SPELL_BOUND);
            Log("unbound-free", Acore::StringFormat("fury={:.0f}%", FuryPct()));
        }
    }

    // ---- Fury and Unbound (the auras show the numbers; the script keeps them) ---------------------------------------

    void UpdateFury(uint32 diff)
    {
        if (!_heroic)
            return;
        _furyTickMs += diff;
        if (_furyTickMs < Tune::kFuryTickMs)
            return;
        _furyTickMs = 0;
        float const pct = FuryPct();
        _c.maxFuryPct = std::max(_c.maxFuryPct, uint32(pct));
        uint32 const shown = ShownStacks(uint32(pct));
        if (shown != _furyShown)
        {
            _furyShown = shown;
            ShowStacks(SPELL_FURY, shown);
        }
        if (!_furyCeilingLogged && FuryAtCeiling(MsSinceBind(), _heroic))
        {
            _furyCeilingLogged = true;
            Log("fury-ceiling", Acore::StringFormat("ceiling={:.0f}% since_bind={}s (RB-121)", Tune::kFuryCeilingPct,
                MsSinceBind() / 1000));
        }
    }

    void ShowStacks(uint32 spell, uint32 n)
    {
        if (!n)
        {
            me->RemoveAurasDueToSpell(spell);
            return;
        }
        Aura* aura = me->GetAura(spell);
        if (!aura)
            aura = me->AddAura(spell, me);
        if (aura)
            aura->SetStackAmount(uint8(ShownStacks(n)));
    }

    // ---- the cycle: the Tremor, the Slam, the bleed -----------------------------------------------------------------

    void UpdateCycle()
    {
        if (_fightMs >= _nextTremorAt && TryBar(_nextTremorAt, true))
            _nextTremorAt += Tune::kCycleMs;
        if (_fightMs >= _nextSlamAt && TryBar(_nextSlamAt, false))
            _nextSlamAt += Tune::kCycleMs;
        if (_fightMs >= _nextBleedAt)
        {
            _nextBleedAt += Tune::kCycleMs;
            Bleed("clock");
        }
    }

    // A due bar starts when nothing holds him (a bar, the bind's stun, the package); one held past kBarSlipMs is
    // skipped for this cycle (logged). True: the slot is used (started or skipped).
    bool TryBar(uint64 dueAt, bool tremor)
    {
        if (!_bars.Busy(me) && !Stunned() && !PackageBusy())
            if (tremor ? StartTremor("clock") : StartSlam("clock"))
                return true;
        if (_fightMs - dueAt < Tune::kBarSlipMs)
            return false;
        ++_c.barsSkipped;
        Log("bar-skipped", Acore::StringFormat("bar={} late={}ms stunned={} busy={}", tremor ? "tremor" : "slam",
            _fightMs - dueAt, Stunned() ? 1 : 0, _bars.Busy(me) ? 1 : 0));
        return true;
    }

    // Ground Tremor: the 3 s bar, the emote, a 20 yd RunOut from him on everyone (the tank too) with the 2 s stun.
    bool StartTremor(char const* why)
    {
        DungeonKit::BarStart const started = _bars.Start(me, nullptr, kTremorBar);
        if (started == DungeonKit::BarStart::Busy || started == DungeonKit::BarStart::Locked)
            return false;
        if (started == DungeonKit::BarStart::Refused)
            Log("bar-refused", "bar=tremor (the RunOut still lands)");
        else
            HoldParks("tremor");
        GuidSet everyone;
        for (Player* p : FightPlayers())
            everyone.insert(p->GetGUID());
        float const pct = ScaledAvoidablePct(Tune::kTremorPct(_heroic), _heroic, FuryPct(), _unbound);
        if (_tremor)
            Mechanic::Cancel(me, _tremor);
        _tremor = {};
        if (!everyone.empty())
        {
            MechanicRef ref = Mechanic::RunOut(me, nullptr, Tune::kTremorRadiusYd, Ms(Tune::kTremorCastMs));
            if (ref.IsValid())
            {
                ref.Targets(everyone).From(BossMechanics::MeasuredFrom::Owner).Damage(pct).TankDamage(pct)
                    .School(SPELL_SCHOOL_NORMAL).Spell(SPELL_TREMOR).Rider(SPELL_TREMOR_STUN).Within(_bounds)
                    .Tag(TAG_TREMOR);
                _tremor = ref.Handle();
            }
        }
        me->StopMoving();
        DrawTremorLook();
        Talk(EMOTE_AT_TREMOR);
        ++_c.tremors;
        Log("tremor", Acore::StringFormat("why={} n={} pct={:.1f} players={} runout={} tag={}", why, _c.tremors, pct,
            everyone.size(), _tremor ? 1 : 0, uint32(TAG_TREMOR)));
        return true;
    }

    // The Tremor's circle on the water: the outline at full size and a fill that grows into it as the bar runs. He
    // stands still for the bar, so they do too. Each marker also despawns by itself just after the landing.
    void DrawTremorLook()
    {
        ClearTremorLook();
        Position at = me->GetPosition();
        at.m_positionZ = SurfaceZ(DungeonKit::PlaneOf(me), me->GetPositionZ()) + Tune::kTremorLookLiftYd;
        _tremorLookAt = _fightMs;
        _tremorLookStepAt = _fightMs + Tune::kTremorLookStepMs;
        auto draw = [&](uint32 display, float scale) -> ObjectGuid
        {
            Creature* mark = BossMechanics::Telegraph::SummonMarker(me->GetMap(), at, me, display, scale);
            if (!mark)
                return ObjectGuid::Empty;
            mark->DespawnOrUnsummon(Ms(Tune::kTremorCastMs + Tune::kTremorLookStepMs));
            return mark->GetGUID();
        };
        _tremorRing = draw(AT_FLAT_RING, Tune::kTremorRadiusYd);
        _tremorFill = draw(AT_FLAT_DISC, TremorFillYd(Tune::kTremorLookStepMs));
    }

    void UpdateTremorLook()
    {
        if (_tremorFill.IsEmpty() || _fightMs < _tremorLookStepAt)
            return;
        _tremorLookStepAt = _fightMs + Tune::kTremorLookStepMs;
        if (Creature* fill = me->GetMap()->GetCreature(_tremorFill))
            fill->SetObjectScale(TremorFillYd(_fightMs - _tremorLookAt + Tune::kTremorLookStepMs));
        else
            _tremorFill.Clear();
    }

    void ClearTremorLook()
    {
        for (ObjectGuid* g : { &_tremorRing, &_tremorFill })
        {
            if (Creature* mark = g->IsEmpty() ? nullptr : me->GetMap()->GetCreature(*g))
                mark->DespawnOrUnsummon();
            g->Clear();
        }
    }

    // Sweeping Slam: the 2 s bar, the Frontal (the tank exempt; everyone hit thrown 20 yd next tick), the bot tank's
    // Spot toward the next seal. The tank's own hit and throw come as the bar lands.
    bool StartSlam(char const* why)
    {
        Unit* victim = me->GetVictim();
        DungeonKit::BarStart const started = _bars.Start(me, nullptr, kSlamBar);
        if (started == DungeonKit::BarStart::Busy || started == DungeonKit::BarStart::Locked)
            return false;
        if (started == DungeonKit::BarStart::Refused)
            Log("bar-refused", "bar=slam (the Frontal still lands)");
        else
            HoldParks("slam");
        float const pct = ScaledAvoidablePct(Tune::kSlamPct(_heroic), _heroic, FuryPct(), _unbound);
        _slamPct = pct;
        _slamTank = victim && victim->IsPlayer() ? victim->GetGUID() : ObjectGuid::Empty;
        for (MechanicHandle* h : { &_slam, &_spot })
        {
            if (*h)
                Mechanic::Cancel(me, *h);
            *h = {};
        }
        std::shared_ptr<std::vector<ObjectGuid>> throws = _throws;
        MechanicRef cone = Mechanic::Cone(me, me, Tune::kSlamArcDeg, Tune::kSlamLengthYd, Ms(Tune::kSlamCastMs),
            BossMechanics::TankExempt::Yes);
        if (cone.IsValid())
        {
            cone.Damage(pct).Weakened().School(SPELL_SCHOOL_NORMAL).Spell(SPELL_SLAM).Within(_bounds).Tag(TAG_SLAM)
                .OnHit([throws](Unit* hit)
                {
                    if (hit && hit->IsPlayer())
                        throws->push_back(hit->GetGUID());
                });
            _slam = cone.Handle();
        }
        Player* tank = victim ? victim->ToPlayer() : nullptr;
        if (CountsAsPlayer(tank) && ValidStatue(_nextSeal))
        {
            Vec2 const spot = TankSpot(DungeonKit::PlaneOf(me), _nextSeal);
            float z = me->GetMapHeight(spot.x, spot.y, me->GetPositionZ() + 2.f);
            if (z <= INVALID_HEIGHT || std::fabs(z - me->GetPositionZ()) > 4.f)
                z = me->GetPositionZ();
            std::unordered_map<ObjectGuid, Position> spots;
            spots[tank->GetGUID()] = Position(spot.x, spot.y, z, 0.f);
            MechanicRef ref = Mechanic::Spot(me, spots, Ms(Tune::kSlamCastMs), Tune::kTankSpotRadiusYd);
            if (ref.IsValid())
            {
                ref.HoldTankFacing().NoTelegraph().Within(_bounds).Tag(TAG_TANK_SPOT);
                _spot = ref.Handle();
            }
        }
        ++_c.slams;
        Log("slam", Acore::StringFormat("why={} n={} pct={:.1f} tank={} next_seal={} spot={} tag={}", why, _c.slams,
            pct, tank ? tank->GetName() : "none", _nextSeal, _spot ? 1 : 0, uint32(TAG_SLAM)));
        return true;
    }

    // The Slam lands on the tank: 40% / 50% of the tank row (no Weakened: the tank always takes it) and the throw.
    void LandSlamOnTank()
    {
        Unit* victim = me->GetVictim();
        Player* tank = victim ? victim->ToPlayer() : nullptr;
        if (!CountsAsPlayer(tank))
            tank = _slamTank.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _slamTank);
        _slamTank = ObjectGuid::Empty;
        if (!CountsAsPlayer(tank) || !tank->IsInMap(me))
            return;
        int32 const amount = int32(DungeonKit::RefFlatOn(me, tank, _slamPct));
        if (amount > 0)
            me->CastCustomSpell(tank, SPELL_SLAM_TANK, &amount, nullptr, nullptr, true);
        _throws->push_back(tank->GetGUID());
        Log("slam-tank", Acore::StringFormat("tank={} pct={:.1f} amount={} tag={}", tank->GetName(), _slamPct, amount,
            uint32(TAG_SLAM_TANK)));
    }

    // A bar's end: the Slam's landing hits the tank; a bar that ended without landing takes its shapes (rule 13).
    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.end != DungeonKit::BarEnd::Died)
            ReleaseParks(r.tag == TAG_BAR_SLAM ? "slam" : "tremor");
        if (r.Landed())
        {
            if (r.tag == TAG_BAR_SLAM)
                LandSlamOnTank();
            return;
        }
        if (r.end == DungeonKit::BarEnd::Died)
            return;
        ++_c.barsLost;
        MechanicHandle& h = r.tag == TAG_BAR_SLAM ? _slam : _tremor;
        if (h)
            Mechanic::Cancel(me, h);
        h = {};
        if (r.tag == TAG_BAR_SLAM)
        {
            if (_spot)
                Mechanic::Cancel(me, _spot);
            _spot = {};
            _slamTank = ObjectGuid::Empty;
        }
        else
            ClearTremorLook();
        Log("bar-lost", Acore::StringFormat("bar={} end={} (its shapes go)", r.tag == TAG_BAR_SLAM ? "slam" : "tremor",
            uint32(r.end)));
    }

    // Each player the Slam hit (and the tank) flies 20 yd straight away from him, kept on the pit's floor (46 yd from
    // its center) and short of a wall (RB-64: the queue runs in the next UpdateAI).
    void HandleThrows()
    {
        if (_throws->empty())
            return;
        std::vector<ObjectGuid> const throws = std::move(*_throws);
        _throws->clear();
        Vec2 const origin = DungeonKit::PlaneOf(me);
        float const onPoint = me->GetOrientation();
        for (ObjectGuid const& g : throws)
        {
            Player* hit = ObjectAccessor::GetPlayer(*me, g);
            if (!CountsAsPlayer(hit) || !hit->IsInMap(me))
                continue;
            Vec2 const at = DungeonKit::PlaneOf(hit);
            float const bearing = ThrowBearing(origin, at, onPoint);
            float const pitYd = PitThrowYd(at, bearing, Tune::kSlamThrowYd);
            float x = hit->GetPositionX() + pitYd * std::cos(bearing);
            float y = hit->GetPositionY() + pitYd * std::sin(bearing);
            float z = hit->GetPositionZ();
            if (pitYd > 0.f)
                me->GetMap()->CheckCollisionAndGetValidCoords(hit, hit->GetPositionX(), hit->GetPositionY(),
                    hit->GetPositionZ(), x, y, z, false);
            float const yd = pitYd > 0.f ? WallCutYd(pitYd, DungeonKit::Distance(at, Vec2{ x, y })) : 0.f;
            if (yd <= 0.f)
            {
                ++_c.throwBlocked;
                Log("slam-throw-blocked", Acore::StringFormat("player={} pit={:.1f}", hit->GetName(), pitYd));
                continue;
            }
            DungeonKit::EdgePushResult const r = ThrowFrom(hit, origin, yd, _floor, onPoint);
            if (r.pushed)
                ++_c.thrown;
            Log("slam-throw", Acore::StringFormat("player={} yd={:.1f} pushed={} over={}", hit->GetName(), yd,
                r.pushed ? 1 : 0, r.overEdge ? 1 : 0));
        }
    }

    // Let the Blood Flow: the yell, then the bleed on 2 / 3 random players, the tank included (rule 16); each tick
    // RefFlatOn of the target (the tank row on the tank), set as the bleed lands.
    void Bleed(char const* why)
    {
        std::vector<Player*> const picked = DungeonKit::PickPlayers(me, RandomPlayerRule(Tune::kFightRangeYd),
            Tune::kBleedTargets(_heroic));
        float const pct = ScaledUnboundPct(Tune::kBleedTickPct(_heroic), _heroic, FuryPct(), _unbound);
        std::string names;
        for (Player* p : picked)
        {
            if (!CountsAsPlayer(p))
                continue;
            int32 const amount = int32(DungeonKit::RefFlatOn(me, p, pct));
            if (amount <= 0)
                continue;
            me->CastCustomSpell(p, SPELL_BLEED, &amount, nullptr, nullptr, true);
            ++_c.bleeds;
            names += Acore::StringFormat("{}{}:{}", names.empty() ? "" : ",", p->GetName(), amount);
        }
        if (!names.empty())
            Talk(YELL_AT_BLOOD);
        Log("bleed", Acore::StringFormat("why={} pct={:.1f} on={} tag={}", why, pct, names.empty() ? "none" : names,
            uint32(TAG_BLOOD)));
    }

    // ---- the end ----------------------------------------------------------------------------------------------------

    // Rule 156: the summary line, once a fight.
    void EndFight(char const* why)
    {
        if (!_fighting)
            return;
        LogSummary(me, kKey, Acore::StringFormat("end={} t={}s heroic={} hardmode={} {}", why, _fightMs / 1000,
            _heroic ? 1 : 0, _hardMode ? 1 : 0, SummaryLine(_c)));
    }

    // Rule 6: every seal, shape, aura, look, hold and queue ends on reset, wipe, death and evade.
    void Cleanup(bool won = false)
    {
        if (_package)
        {
            _package->OnEnd(*this, won);
            _package.reset();
        }
        _fighting = false;
        _hardMode = false;
        for (uint32 s = 1; s <= kStatueCount; ++s)
            UnlightSeal(s);
        for (MechanicHandle* h : { &_tremor, &_slam, &_spot })
        {
            if (*h)
                Mechanic::Cancel(me, *h);
            *h = {};
        }
        for (BossMechanics::MechanicHandle const& h : _handles)
            if (h)
                Mechanic::Cancel(me, h);
        _handles.clear();
        ClearTremorLook();
        _summons.DespawnAll(me);
        _looks.DespawnAll(me);
        _throws->clear();
        if (me->HasUnitState(UNIT_STATE_STUNNED))
            me->SetControlled(false, UNIT_STATE_STUNNED);
        if (me->HasUnitState(UNIT_STATE_ROOT))
            me->SetControlled(false, UNIT_STATE_ROOT);
        for (uint32 spell : { uint32(SPELL_BOUND), uint32(SPELL_FURY), uint32(SPELL_UNBOUND) })
            me->RemoveAurasDueToSpell(spell);
        if (Map* map = me->GetMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* p = ref.GetSource())
                    p->RemoveAurasDueToSpell(SPELL_BLEED, me->GetGUID());
        _autoChains = true;
        _autoIndex = 0;
        _autoStatue = 0;
        _autoGlowDone = false;
        _autoCircleDone = false;
        _forceChain = false;
        _parksHeld = false;
        _spent = 0;
        _nextSeal = 0;
        _unbound = 0;
        _lastBindMs = 0;
        _boundUntil = 0;
        _stunUntil = 0;
        _furyTickMs = 0;
        _furyShown = 0;
        _furyCeilingLogged = false;
        _slamTank = ObjectGuid::Empty;
        _slamPct = 0.f;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    BossMechanics::SpotBounds const _bounds;        // FloorBounds(SLOT_ATALALARION): every shape's bot bounds (rule 12)
    std::vector<Vec2> const _floor;                 // PitArena's outline: the throw's floor
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    std::unique_ptr<AtalalarionRework::WardensReturnPackage> _package;
    SunkenTempleShared::SummonSet _summons;         // the package's units (Summon)
    SunkenTempleShared::SummonSet _looks;           // the Chain Stalkers
    std::vector<BossMechanics::MechanicHandle> _handles;    // the package's (Track)
    std::array<SealState, kStatueCount> _seals{};
    MechanicHandle _tremor;
    ObjectGuid _tremorRing;                         // the Tremor's circle on the water (DrawTremorLook)
    ObjectGuid _tremorFill;
    uint64 _tremorLookAt = 0;                       // when it was drawn, and the fill's next step
    uint64 _tremorLookStepAt = 0;
    MechanicHandle _slam;
    MechanicHandle _spot;
    std::shared_ptr<std::vector<ObjectGuid>> _throws = std::make_shared<std::vector<ObjectGuid>>();
    ObjectGuid _slamTank;
    Counters _c;
    uint64 _fightMs = 0;                            // ms since the pull: every timer of the fight
    uint64 _nextTremorAt = 0;
    uint64 _nextSlamAt = 0;
    uint64 _nextBleedAt = 0;
    uint64 _lastBindMs = 0;                         // Fury counts from here (the pull before the first bind)
    uint64 _boundUntil = 0;                         // 0: not Bound
    uint64 _stunUntil = 0;                          // 0: not stunned
    float _slamPct = 0.f;
    uint32 _ringStart = 1;                          // normal: the seal nearest him at the pull
    uint32 _autoIndex = 0;                          // his own chains fallen (the next one's k)
    uint32 _autoStatue = 0;                         // the statue his next own chain is lit on (0: not yet)
    uint32 _spent = 0;                              // heroic: statues whose chain fell (bit statue - 1)
    uint32 _nextSeal = 0;
    uint32 _unbound = 0;
    uint32 _furyTickMs = 0;
    uint32 _furyShown = 0;
    bool _autoChains = true;
    bool _autoGlowDone = false;
    bool _autoCircleDone = false;
    bool _forceChain = false;
    bool _parksHeld = false;                        // a bar holds the seals' Parks (HoldParks, ReleaseParks)
    bool _furyCeilingLogged = false;
    bool _heroic = false;
    bool _hardMode = false;
    bool _fighting = false;
    bool _swinging = false;                         // inside DoMeleeAttackIfReady (his own swing, RF-1A MN-1)
    bool _summonZone = true;                        // Summon's zoneInCombat while SummonCreature runs
    std::optional<bool> _armedSeen;                 // DATA_ATAL_HM_ARMED at the last look (empty: not looked yet)
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk atal <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_atalalarion_rework* FindAtalAI(ChatHandler* handler)
    {
        Creature* boss = SunkenTempleTest::FindBoss(handler, Atalalarion::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_atalalarion_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Atal'alarion is not running boss_atalalarion_rework (check the "
                "ScriptName).");
        return ai;
    }

    bool Report(ChatHandler* handler, boss_atalalarion_rework* ai, std::string const& error, char const* what)
    {
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Atal'alarion: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return SunkenTempleTest::ShowBossInfo(handler, Atalalarion::kEntry, SLOT_ATALALARION);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_atalalarion_rework* ai = FindAtalAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Atal'alarion: {}", ai->TestState());
        return true;
    }

    // `chain`: his next own chain falls now; `chain <1-6>`: that statue's chain falls now (Bound or missed).
    bool HandleChain(ChatHandler* handler, Optional<uint32> statue)
    {
        boss_atalalarion_rework* ai = FindAtalAI(handler);
        return ai && Report(handler, ai, ai->TestChain(statue.value_or(0)), "the chain");
    }

    // `seal <1-6>`: lights that seal (the circle, the glow, the bots' Park) and makes it the Slam's next seal.
    bool HandleSeal(ChatHandler* handler, uint32 statue)
    {
        boss_atalalarion_rework* ai = FindAtalAI(handler);
        return ai && Report(handler, ai, ai->TestSeal(statue), "a seal");
    }

    bool HandleTremor(ChatHandler* handler)
    {
        boss_atalalarion_rework* ai = FindAtalAI(handler);
        return ai && Report(handler, ai, ai->TestBar(true), "Ground Tremor");
    }

    bool HandleSlam(ChatHandler* handler)
    {
        boss_atalalarion_rework* ai = FindAtalAI(handler);
        return ai && Report(handler, ai, ai->TestBar(false), "Sweeping Slam");
    }

    bool HandleBleed(ChatHandler* handler)
    {
        boss_atalalarion_rework* ai = FindAtalAI(handler);
        return ai && Report(handler, ai, ai->TestBleed(), "Let the Blood Flow");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,                           SEC_GAMEMASTER, Console::No },
            { "hardmode", SunkenTempleTest::HandleAtalHardMode, SEC_GAMEMASTER, Console::No },
            { "state",    HandleState,                          SEC_GAMEMASTER, Console::No },
            { "chain",    HandleChain,                          SEC_GAMEMASTER, Console::No },
            { "seal",     HandleSeal,                           SEC_GAMEMASTER, Console::No },
            { "tremor",   HandleTremor,                         SEC_GAMEMASTER, Console::No },
            { "slam",     HandleSlam,                           SEC_GAMEMASTER, Console::No },
            { "bleed",    HandleBleed,                          SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

// AtalalarionFight.h's registry (the boss keeps it; the hard mode WP registers its factory).
namespace AtalalarionRework
{
    namespace
    {
        WardensReturnFactory& Factory()
        {
            static WardensReturnFactory factory;
            return factory;
        }
    }

    void RegisterWardensReturn(WardensReturnFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<WardensReturnPackage> CreateWardensReturn(AtalalarionFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    bool WardensReturnRegistered()
    {
        return static_cast<bool>(Factory());
    }

    AtalalarionFight* FindAtalalarionFight(Map* map)
    {
        if (!map || map->GetId() != kMapSunkenTemple)
            return nullptr;
        InstanceMap* instanceMap = map->ToInstanceMap();
        InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
        Creature* boss = script ? script->GetCreature(kGuidBossBase + SLOT_ATALALARION) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_atalalarion_rework*>(boss->AI());
        return ai && ai->Live() ? ai : nullptr;
    }
}

void AddSC_boss_atalalarion_rework()
{
    RegisterDungeonReworkCreatureAI(boss_atalalarion_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
