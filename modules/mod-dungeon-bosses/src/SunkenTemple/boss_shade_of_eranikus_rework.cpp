/*
 * mod-dungeon-bosses, Sunken Temple D6: the Shade of Eranikus (5709), the main level's end boss. Build spec
 * docs/dungeons/sunken-temple-rework.md (S:1304-1546, Build spec 1516), handoff section 3.5 D6 digest; the pure half
 * (ids, tags, Tune, the timetable) is ShadeOfEranikusLogic.h, the hard mode's hooks ShadeFight.h (D6H's package).
 *
 *   slot      SLOT_SHADE (8); ScriptName boss_shade_of_eranikus_rework (bound by
 *             source/npcs/sunken_temple/shade_of_eranikus.py)
 *   numbers   SunkenTempleRework::Health::kShade (section 3.6; HealthModifier::kShade); the hard mode's
 *             Health::kShadeHardMode is D6H's (OnEngage)
 *   spells    kSpellsShade 224060-224159; creatures 302160-302174
 *   notes     spawn 39842 kept. The instance keeps him NOT_SELECTABLE until slot 3 is DONE (rule 144), decides the hard
 *             mode at his pull (DATA_SHADE_HM_PULL), lights the loot bit and writes SLOT_HM_SHADE at a hard mode kill.
 *             The stock dragonkin pull (data 12) is dropped with his SmartAI rows (rev_shade_of_eranikus_sunken_temple
 *             .sql). Immunity: S0 binds row 1981 (-325 less INTERRUPT and SILENCE): the Roar is kickable.
 *
 * The fight (the boss's clock _fightMs; one 30 s cycle and his own sleeps on a 45 s clock; ShadeOfEranikusLogic.h):
 *   SH1 Deep Slumber cloud  5 yd persistent circles (a PuddleField, tag 1510). Normal: under a random player every
 *             8 s from 2 s. Heroic: a set 15 s before each Nightmare near the group (5, 4, 3, 2, 1, then none), one
 *             sleeper a cloud, gone when its sleeper wakes. Stepping into an armed cloud: asleep 2 s (a sleep stun, 90%
 *             less damage taken), then Restless 10 s (heroic 5 s more for every earlier sleep): no sleep, and 5% a
 *             second while in a cloud. A cloud entered while the Nightmare's bar is up keeps its sleeper asleep until
 *             0.5 s past the landing (CloudSleepMs): after the telegraph, a cloud always shelters.
 *   SH2 Waking Nightmare  a 4 s bar at 22 s of the cycle (must land), landing at 26 on the clock: 75% Shadow (heroic
 *             120%) on everyone awake, 7% on a sleeper. One Soak per cloud alive past the landing (tag 1511, a claim
 *             window 1.5 s before the landing, the cloud lifted for its claimer; Restless barred); normal: counts
 *             summing to the eligible players, heroic: one body a cloud, the least slept first.
 *   SH3 Bellowing Roar  12 s of the cycle, a 3 s kickable bar; landed: 20% (heroic 40%) and a 2 s fear on everyone;
 *             skipped at 72 and 162 s (it would land as one of his sleeps starts).
 *   SH4 Corrosive Breath  5, 15, 25 s: a 60 degree 20 yd Frontal (40% / 50%, Weakened), and a third of the tank's armor
 *             for 12 s. Tail Sweep  10, 20 s: a 90 degree 15 yd cone behind him (40% / 50%, Weakened), 10 yd throw.
 *   SH5 Lethargic Poison  27 s: two random players (the tank too), 4% every 3 s for 15 s, abilities cost double;
 *             a Poison (dispel, priority 1: a reward).
 *   SH6 The Dreamer Sleeps  30 s, every 45: 10 s asleep (he still casts; no melee), a Lumbering Dreamwalker walks out
 *             of him and pulses 10% (heroic 15%) on everyone every 3 s; alive at his wake: taken back, he heals 5%
 *             (twice at most on normal).
 *   SH7 heroic  Come, my children (two whelps every 20 s from the north openings; a whelp that touches a sleeper wakes
 *             them) and the personal Nightmares (each sleeper of a Nightmare wakes with its own: 8,000 + 2,000 per
 *             earlier sleep, fixed on its player).
 * Bots: the clouds and cones are registry shapes; the Roar is an interrupt entry; the poison a dispel; the whelps,
 * Nightmares and the Dreamwalker are target ranks. Stock Thrash 8876 and the passive look 12535 are cast as they are.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitChase.h"
#include "DungeonKitFields.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "ShadeFight.h"
#include "ShadeOfEranikusLogic.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using namespace ShadeOfEranikus;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using ShadeOfEranikus::kKey;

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

    // Waking Nightmare must land (rule 86: not kickable, InterruptFlags 0); the landing is the clock's, the bar the
    // tell.
    constexpr DungeonKit::BarSpec kNightmareBar{ .spell = SPELL_SH_NIGHTMARE_BAR, .tag = TAG_SH_NIGHTMARE_BAR,
        .name = "nightmare" };
    // Bellowing Roar: the interrupt is the reward (a counted kick, no retry).
    constexpr DungeonKit::BarSpec kRoarBar{ .spell = SPELL_SH_ROAR_BAR, .tag = TAG_SH_ROAR_BAR, .name = "roar",
        .kickable = true, .retryMs = 500 };

    uint8 constexpr kSchoolPhysical = SPELL_SCHOOL_NORMAL;
    uint8 constexpr kSchoolNature = SPELL_SCHOOL_NATURE;
    uint8 constexpr kSchoolShadow = SPELL_SCHOOL_SHADOW;
}

struct boss_shade_of_eranikus_rework : public BossAI, public ShadeRework::ShadeFight
{
    explicit boss_shade_of_eranikus_rework(Creature* creature)
        : BossAI(creature, SLOT_SHADE), _arena(ArenaFor(SLOT_SHADE), LeashOptions(kKey)), _room(ArenaFor(SLOT_SHADE))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        // The stock flags (the gate is the instance's NOT_SELECTABLE until slot 3 is DONE, rule 144).
        me->RemoveUnitFlag(UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC);
        if (me->IsAlive())
        {
            me->SetFullHealth();    // rule 47 (RB-71)
            // The stock SmartAI's reset rows 0 and 1 (the rev drops the rows): his translucent look and Thrash.
            for (uint32 stock : { SPELL_STOCK_PASSIVE_VISUAL, SPELL_STOCK_THRASH })
                if (!me->HasAura(stock))
                    DoCastSelf(stock, true);
        }
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        _engaged = true;
        _heroic = DungeonKit::IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_SHADE;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        // The hard mode (section 3.7): the instance decided at the slot's IN_PROGRESS (inside BossAI's engage).
        _hardMode = instance && instance->GetData(DATA_SHADE_HM_PULL) != 0;
        if (_hardMode)
        {
            _package = ShadeRework::CreateWakeTheDreamer(*this);
            if (_package)
                _package->OnEngage(*this);
            else
                DungeonKit::LogMechanic(kLogDungeon, kKey, "shadehm", "no-package");
        }
        OnBossPull(me, kKey, _hardMode);
        Describe();
        Talk(YELL_SH_AGGRO);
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
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("killer={} hardmode={}",
            killer ? killer->GetName() : "none", _hardMode ? 1 : 0));
        Talk(SAY_SH_DEATH);
        _bars.Reset();
        Cleanup(true);
        BossAI::JustDied(killer);
    }

    // The cloud's look carrier never joins his fight (a scriptless helper; the Vyletongue R-1-A M1 lesson).
    void JustSummoned(Creature* summon) override
    {
        if (summon && JoinsHisFight(summon->GetEntry()))
            BossAI::JustSummoned(summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        if (!summon)
            return;
        ObjectGuid const guid = summon->GetGUID();
        switch (summon->GetEntry())
        {
            case NPC_SH_DREAMWALKER:
                if (guid == _dreamwalker)
                {
                    _dreamwalker.Clear();
                    ++_c.dreamwalkersKilled;
                    Log("dreamwalker-killed", Acore::StringFormat("killer={} left={}s", killer ? killer->GetName()
                        : "none", _dreamerWakeAt > _fightMs ? (_dreamerWakeAt - _fightMs) / 1000 : 0));
                }
                break;
            case NPC_SH_WHELP:
                ++_c.whelpsKilled;
                break;
            case NPC_SH_NIGHTMARE:
                ++_c.nightmaresKilled;
                break;
            default:
                break;
        }
        StopChase(guid, summon);
        if (_package)
            _package->OnAddDied(*this, summon, killer);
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

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        if (auto r = _bars.Check(me))     // every tick, before any gate (rule 86, W14)
            OnBarEnded(*r);
        UpdateWorld(diff);
        UpdateTimetable();
        if (_package)
            _package->OnUpdate(*this, diff);

        if (_bars.Busy(me) || _dreamerAsleep)
            return;     // a bar, or his own sleep: no melee (he still casts in his sleep, S:1351)
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ShadeFight (ShadeFight.h): what D6 offers the hard mode package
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
        std::vector<Player*> players;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
            if (Player* player = ref->GetVictim() ? ref->GetVictim()->ToPlayer() : nullptr)
                if (player->IsAlive() && player->IsInWorld() && !player->IsGameMaster() && player->IsInMap(me))
                    players.push_back(player);
        return players;
    }

    uint32 AddCloud(Position const& at, uint32 lifeMs, uint32 armMs, char const* why, uint32 soakTag) override
    {
        return RaiseCloud(at, lifeMs, armMs, why, soakTag);
    }

    void RemoveCloud(uint32 id, char const* why) override
    {
        auto it = _cloudInfo.find(id);
        if (it == _cloudInfo.end())
            return;
        CloudInfo const info = it->second;
        _cloudInfo.erase(it);
        EndCloud(info);
        _clouds.Remove(me, id);
        if (!info.sleeper.IsEmpty())
        {
            auto sleep = _asleep.find(info.sleeper);
            if (sleep != _asleep.end() && sleep->second.cloud == id)
                sleep->second.cloud = 0;    // the sleeper sleeps on to the end of the 2 s
        }
        Log("cloud-gone", Acore::StringFormat("why={} id={} clouds={} tag={}", why, id, _cloudInfo.size(),
            uint32(TAG_SH_CLOUD)));
    }

    std::vector<CloudView> Clouds() const override
    {
        std::vector<CloudView> out;
        uint64 const clock = _clouds.ClockMs();
        for (DungeonKit::Puddle const& p : _clouds.All())
        {
            if (p.Expired(clock))
                continue;
            CloudView view;
            view.id = p.id;
            view.at = DungeonKit::ToPosition(p.center, p.z);
            view.radius = p.radius;
            view.armed = p.Armed(clock);
            auto it = _cloudInfo.find(p.id);
            if (it != _cloudInfo.end())
                view.sleeper = it->second.sleeper;
            view.expiresAtMs = p.expireAt ? _fightMs + (p.expireAt > clock ? p.expireAt - clock : 0) : 0;
            out.push_back(view);
        }
        return out;
    }

    void SetCloudRise(bool on) override
    {
        if (_cloudRise == on)
            return;
        _cloudRise = on;
        Log("cloud-rise", on ? "on" : "off");
    }

    void SetCloudLifeMs(uint32 lifeMs) override
    {
        _cloudLifeMs = lifeMs ? lifeMs : Tune::kCloudLifeMs;
        Log("cloud-life", Acore::StringFormat("ms={}", _cloudLifeMs));
    }

    void SetDreamerSleeps(bool on) override
    {
        if (_dreamerSleepsOn == on)
            return;
        _dreamerSleepsOn = on;
        if (!on && _dreamerAsleep)
            EndDreamerSleep(false);
        Log("dreamer-sleeps", on ? "on" : "off");
    }

    bool PutToSleep(Player* player, char const* why) override
    {
        return Sleep(player, 0, why);
    }

    bool IsAsleep(Player const* player) const override
    {
        return player && player->HasAura(SPELL_SH_SLEEP);
    }

    uint32 TimesSlept(Player const* player) const override
    {
        if (!player)
            return 0;
        auto it = _slept.find(player->GetGUID());
        return it == _slept.end() ? 0 : it->second;
    }

    uint64 NextNightmareAtMs() const override
    {
        return NightmareLandAt(_nightmareLandK);
    }

    uint32 NightmaresLanded() const override
    {
        return _c.nightmares;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest sunk shade` entry points
    // ----------------------------------------------------------------------------------------------------------------
    enum class TestMechanic : uint8
    {
        Cloud,
        Sleep,
        Nightmare,
        Roar,
        Breath,
        Sweep,
        Poison,
        Dreamer,
        Whelps,
    };

    // Empty: fired. Otherwise the reason it was not.
    std::string TestFire(TestMechanic mechanic, Player* gm)
    {
        if (!me->IsAlive())
            return "The Shade of Eranikus is dead.";
        if (!me->IsEngaged())
            return "Pull the Shade first (the fight's clock and its players).";
        switch (mechanic)
        {
            case TestMechanic::Cloud:
                if (!gm)
                    return "No player to raise the cloud under.";
                RaiseCloud(gm->GetPosition(), _cloudLifeMs, Tune::kCloudArmMs, "test");
                return {};
            case TestMechanic::Sleep:
                if (!gm)
                    return "No player to put to sleep.";
                if (!Sleep(gm, 0, "test"))
                    return "You cannot sleep now (asleep, Restless, dead or immune).";
                return {};
            case TestMechanic::Nightmare:
                if (_testNightmareAt)
                    return "A test Nightmare is already casting.";
                _testNightmareAt = _fightMs + Tune::kNightmareCastMs;
                CastNightmare(_c.nightmareCasts, _testNightmareAt);
                return {};
            case TestMechanic::Roar:
                if (_bars.Busy(me))
                    return "A bar is casting.";
                if (!StartRoar())
                    return "The Roar bar did not start (a school lockout?).";
                return {};
            case TestMechanic::Breath:
                StartBreath();
                return {};
            case TestMechanic::Sweep:
                StartSweep();
                return {};
            case TestMechanic::Poison:
                Poison();
                return {};
            case TestMechanic::Dreamer:
                if (_dreamerAsleep)
                    return "He is already asleep.";
                StartDreamerSleep(_c.dreamerSleeps, _fightMs + Tune::kDreamerSleepMs, false);
                return {};
            case TestMechanic::Whelps:
                SpawnWhelps();
                return {};
            default:
                return "Unknown mechanic.";
        }
    }

    std::string TestState() const
    {
        return Acore::StringFormat("{}{} fight={}s clouds={} asleep={} rise={} life={}ms dreamer={} dreamwalker={} "
            "next nightmare={}s; nightmares={} sleepers={} awake-hits={} roars={} kicked={} breaths={} sweeps={} "
            "poisons={} sleeps={} restless-ticks={} heals={} whelps={} whelp-wakes={} personal={}",
            _heroic ? "heroic" : "normal", _hardMode ? " hard mode" : "", _fightMs / 1000, _cloudInfo.size(),
            _asleep.size(), _cloudRise ? "on" : "off", _cloudLifeMs, _dreamerAsleep ? "asleep" : "awake",
            _dreamwalker.IsEmpty() ? "none" : "alive", SecondsTo(NightmareLandAt(_nightmareLandK)), _c.nightmares,
            _c.sleepersAtLanding, _c.awakeHits, _c.roars, _c.roarsKicked, _c.breaths, _c.sweeps, _c.poisons, _c.sleeps,
            _c.restlessTicks, _c.dreamHeals, _c.whelps, _c.whelpWakes, _c.personal);
    }

    bool HeroicNumbers() const { return DungeonKit::IsHeroicMap(me); }

private:
    struct CloudInfo
    {
        ObjectGuid look;                // 302163: the cloud's lasting look
        ObjectGuid sleeper;             // heroic: the one sleeper it takes
        MechanicHandle soak;            // the coming Nightmare's Soak on it
        uint32 soakTag = 0;             // its Soak's tag (0: TAG_SH_NIGHTMARE_SOAK; D6H's beds 1530)
    };

    struct SleepInfo
    {
        uint32 cloud = 0;               // the cloud slept in (0: none, a Lull)
        uint64 since = 0;
    };

    struct Personal
    {
        ObjectGuid player;
        DungeonKit::Chaser chase;
        bool caught = false;
    };

    struct Counters
    {
        uint32 clouds = 0;
        uint32 sleeps = 0;
        uint32 restlessTicks = 0;
        uint32 nightmareCasts = 0;
        uint32 nightmares = 0;
        uint32 sleepersAtLanding = 0;
        uint32 awakeHits = 0;
        uint32 roars = 0;
        uint32 roarsKicked = 0;
        uint32 roarsSkipped = 0;
        uint32 breaths = 0;
        uint32 sweeps = 0;
        uint32 poisons = 0;
        uint32 dreamerSleeps = 0;
        uint32 dreamwalkersKilled = 0;
        uint32 dreamwalkersStood = 0;
        uint32 dreamHeals = 0;
        uint32 pulses = 0;
        uint32 whelps = 0;
        uint32 whelpsKilled = 0;
        uint32 whelpWakes = 0;
        uint32 personal = 0;
        uint32 nightmaresKilled = 0;
        uint32 caught = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The timetable (pure At(k) rules; one step a tick each)
    // ----------------------------------------------------------------------------------------------------------------
    void UpdateTimetable()
    {
        uint64 const t = _fightMs;
        if (t >= BreathAt(_breathK))
        {
            ++_breathK;
            StartBreath();
        }
        if (_breathLandAt && t >= _breathLandAt)
            LandBreath();
        if (t >= SweepAt(_sweepK))
        {
            ++_sweepK;
            StartSweep();
        }
        if (_sweepLandAt && t >= _sweepLandAt)
        {
            _sweepLandAt = 0;
            DoCastSelf(SPELL_SH_SWEEP_LOOK, true);
        }
        if (t >= _roarDue)
            TryRoar();
        if (t >= NightmareCastAt(_nightmareCastK))
        {
            CastNightmare(_nightmareCastK, NightmareLandAt(_nightmareCastK));
            ++_nightmareCastK;
        }
        if (t >= NightmareLandAt(_nightmareLandK))
        {
            LandNightmare(_nightmareLandK);
            ++_nightmareLandK;
        }
        if (_testNightmareAt && t >= _testNightmareAt)
        {
            _testNightmareAt = 0;
            LandNightmare(_c.nightmares);
        }
        if (t >= PoisonAt(_poisonK))
        {
            ++_poisonK;
            Poison();
        }
        // SH6: his own sleeps (none once D6H turns them off; the missed ones are skipped, never caught up).
        if (t >= DreamerSleepAt(_sleepK))
        {
            uint32 const k = _sleepK++;
            if (_dreamerSleepsOn && !_dreamerAsleep)
                StartDreamerSleep(k, DreamerWakeAt(k), true);
        }
        if (_dreamerAsleep && t >= _dreamerWakeAt)
            EndDreamerSleep(true);
        if (!_dreamwalker.IsEmpty() && t >= _pulseDue)
            Pulse();
        // SH1: the clouds (none while D6H holds them; the missed ones are skipped).
        if (!_heroic && t >= CloudAt(_cloudK))
        {
            ++_cloudK;
            if (_cloudRise)
                CloudUnderPlayer();
        }
        if (_heroic && t >= SetAt(_setK))
        {
            uint32 const k = _setK++;
            if (_cloudRise)
                RaiseSet(k, SetSize(k));
        }
        if (_heroic && t >= WhelpAt(_whelpK))
        {
            ++_whelpK;
            SpawnWhelps();
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The world tick: clouds, sleepers, chasers
    // ----------------------------------------------------------------------------------------------------------------
    void UpdateWorld(uint32 diff)
    {
        _clouds.Update(me, diff, [this](Player* p, uint32 inside)
        {
            OnCloudTick(p, inside);
        });
        PruneRestless();
        ExpireClouds();
        UpdateSleepers();
        UpdateChasers(diff);
    }

    // SH1: a living player inside an armed cloud, every 250 ms. A sleeper rests; a Restless player pays 5% for each
    // whole second inside; anyone else falls asleep (heroic: only in a cloud nobody sleeps in).
    void OnCloudTick(Player* p, uint32 inside)
    {
        if (!CountsAsPlayer(p) || IsAsleep(p))
            return;
        if (p->HasAura(SPELL_SH_RESTLESS))
        {
            RestlessClock& clock = _restless[p->GetGUID()];
            uint32 const seconds = NewRestlessSeconds(clock, inside);
            for (uint32 n = 0; n < seconds; ++n)
            {
                ++_c.restlessTicks;
                DungeonKit::RegistryHitSpec spec;
                spec.pct = Tune::kRestlessTickPct;
                spec.tankPct = Tune::kRestlessTickPct;
                spec.school = kSchoolNature;
                spec.spellId = SPELL_SH_RESTLESS_HIT;
                spec.weakened = false;
                spec.tag = TAG_SH_CLOUD;
                DungeonKit::RegistryHit(me, GuidSet{ p->GetGUID() }, spec);
            }
            return;
        }
        std::optional<uint32> const id = _clouds.PuddleAt(p->GetPosition());
        if (_heroic)
        {
            if (!id)
                return;
            auto it = _cloudInfo.find(*id);
            if (it == _cloudInfo.end() || !it->second.sleeper.IsEmpty())
                return;     // one sleeper to a cloud
        }
        Sleep(p, id.value_or(0), "cloud", CloudSleepMs(_fightMs, BarLandsAt()));
    }

    // The landing of the Nightmare whose bar is up (the timetable's or a test one); 0: none.
    uint64 BarLandsAt() const
    {
        uint64 const timetable = _nightmareCastK > _nightmareLandK ? NightmareLandAt(_nightmareLandK) : 0;
        return std::max(timetable, _testNightmareAt);
    }

    // A player no longer inside any cloud: the Restless stay ends (a new one starts its own clock).
    void PruneRestless()
    {
        GuidSet inside;
        for (auto const& [raw, ms] : _clouds.Inside())
            inside.insert(ObjectGuid(raw));
        for (auto it = _restless.begin(); it != _restless.end();)
            it = inside.count(it->first) ? std::next(it) : _restless.erase(it);
    }

    void ExpireClouds()
    {
        uint64 const clock = _clouds.ClockMs();
        std::vector<uint32> gone;
        for (DungeonKit::Puddle const& p : _clouds.All())
            if (p.Expired(clock))
                gone.push_back(p.id);
        for (uint32 id : gone)
        {
            if (_cloudInfo.count(id))
                RemoveCloud(id, "expired");
            else
                _clouds.Remove(me, id);
        }
    }

    // A sleeper whose time ran out (or whom something woke) wakes Restless; one who died or left is forgotten.
    void UpdateSleepers()
    {
        std::vector<ObjectGuid> woke;
        std::vector<ObjectGuid> lost;
        for (auto const& [guid, info] : _asleep)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (!CountsAsPlayer(p) || !p->IsInMap(me))
                lost.push_back(guid);
            else if (!p->HasAura(SPELL_SH_SLEEP))
                woke.push_back(guid);
        }
        for (ObjectGuid const& guid : lost)
            Forget(guid);
        for (ObjectGuid const& guid : woke)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                Wake(p, "time");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SH1 the clouds and the sleep
    // ----------------------------------------------------------------------------------------------------------------
    uint32 RaiseCloud(Position const& at, uint32 lifeMs, uint32 armMs, char const* why, uint32 soakTag = 0)
    {
        DungeonKit::PuddleSpec spec;
        spec.radius = Tune::kCloudRadiusYd;
        spec.armAfter = Ms(armMs);
        spec.life = Ms(uint64(armMs) + lifeMs);
        spec.merge = false;
        spec.tag = TAG_SH_CLOUD;
        DungeonKit::PuddleSet::AddResult const added = _clouds.Add(me, at, spec);
        if (!added.id)
        {
            Log("cloud-refused", Acore::StringFormat("why={} at={:.1f},{:.1f}", why, at.GetPositionX(),
                at.GetPositionY()));
            return 0;
        }
        CloudInfo info;
        uint32 const lookMs = armMs + lifeMs + Tune::kCloudLookLingerMs;
        if (TempSummon* look = me->SummonCreature(NPC_SH_CLOUD, at, TEMPSUMMON_TIMED_DESPAWN, lookMs))
        {
            // The look stays on its spot: never zoned in (JustSummoned), passive and rooted besides.
            look->SetReactState(REACT_PASSIVE);
            look->SetControlled(true, UNIT_STATE_ROOT);
            look->CastSpell(look, SPELL_SH_CLOUD_LOOK, true);
            _helpers.Add(look);
            info.look = look->GetGUID();
        }
        info.soakTag = soakTag;
        _cloudInfo[added.id] = info;
        ++_c.clouds;
        Log("cloud", Acore::StringFormat("why={} id={} at={:.1f},{:.1f} arm={}ms life={}ms clouds={} tag={} "
            "soak-tag={}", why, added.id, at.GetPositionX(), at.GetPositionY(), armMs, lifeMs, _cloudInfo.size(),
            uint32(TAG_SH_CLOUD), ShelterTag(info)));
        if (_nightmareCastK > _nightmareLandK)
            LateShelter(added.id);  // raised during the Nightmare's bar (a D6H bed): the bots are told too
        return added.id;
    }

    void EndCloud(CloudInfo const& info)
    {
        if (info.soak)
            Mechanic::Cancel(me, info.soak);
        if (Creature* look = ObjectAccessor::GetCreature(*me, info.look))
            look->DespawnOrUnsummon();
    }

    // Normal: under a random player, the tank included (rule 16).
    void CloudUnderPlayer()
    {
        Player* target = RandomPlayer(me);
        if (!target)
            return;
        RaiseCloud(target->GetPosition(), _cloudLifeMs, Tune::kCloudArmMs, "random");
    }

    // Heroic: a set of `size` clouds near the group, 6-14 yd from its center, 11 yd apart, clear of every player and
    // of him (S:1374; designer question 2).
    void RaiseSet(uint32 k, uint32 size)
    {
        std::vector<Player*> const players = FightPlayers();
        if (size == 0 || players.empty())
        {
            Log("cloud-set", Acore::StringFormat("k={} size={} players={}", k, size, players.size()));
            return;
        }
        Vec2 center{ 0.f, 0.f };
        for (Player* p : players)
        {
            center.x += p->GetPositionX();
            center.y += p->GetPositionY();
        }
        center.x /= float(players.size());
        center.y /= float(players.size());

        DungeonKit::FloorSpotRules rules;
        rules.near = center;
        rules.minRange = Tune::kSetMinYd;
        rules.maxRange = Tune::kSetMaxYd;
        for (Player* p : players)
            rules.avoid.push_back(DungeonKit::AvoidCircle{ DungeonKit::PlaneOf(p), Tune::kSetOffPlayersYd });
        rules.avoid.push_back(DungeonKit::AvoidCircle{ DungeonKit::PlaneOf(me), Tune::kSetOffBossYd });
        for (DungeonKit::Puddle const& p : _clouds.All())
            rules.awayFrom.push_back(p.center);
        rules.minFromAway = Tune::kSetApartYd;
        rules.bestEffort = true;
        DungeonKit::FloorProbe probe;
        probe.z = kShadeSpawn.z;
        uint32 raised = 0;
        for (uint32 i = 0; i < size; ++i)
        {
            std::optional<Position> spot = DungeonKit::PickFloorSpot(me, &_room, rules, probe);
            if (!spot)
                continue;
            rules.awayFrom.push_back(Vec2{ spot->GetPositionX(), spot->GetPositionY() });
            if (RaiseCloud(*spot, _cloudLifeMs, Tune::kCloudArmMs, "set"))
                ++raised;
        }
        Log("cloud-set", Acore::StringFormat("k={} size={} raised={} center={:.1f},{:.1f}", k, size, raised,
            center.x, center.y));
    }

    // Asleep `ms` in cloud `cloud` (0: none, a Lull): a sleep stun with 90% less damage taken. False: not a living
    // player, asleep already, Restless, or immune to the sleep.
    bool Sleep(Player* p, uint32 cloud, char const* why, uint32 ms = Tune::kSleepMs)
    {
        if (!CountsAsPlayer(p) || IsAsleep(p) || p->HasAura(SPELL_SH_RESTLESS))
            return false;
        Aura* sleep = me->AddAura(SPELL_SH_SLEEP, p);
        if (!sleep)
            return false;
        if (ms != Tune::kSleepMs)
        {
            sleep->SetMaxDuration(int32(ms));
            sleep->SetDuration(int32(ms));
        }
        uint32 const times = ++_slept[p->GetGUID()];
        if (_heroic)
            DungeonKit::AddStacks(p, SPELL_SH_SLEPT, 1, me);
        SleepInfo info;
        info.cloud = cloud;
        info.since = _fightMs;
        _asleep[p->GetGUID()] = info;
        _restless.erase(p->GetGUID());
        if (_heroic && cloud)
        {
            auto it = _cloudInfo.find(cloud);
            if (it != _cloudInfo.end())
                it->second.sleeper = p->GetGUID();
        }
        ++_c.sleeps;
        Log("sleep", Acore::StringFormat("why={} player={} cloud={} ms={} times={} tag={}", why, p->GetName(), cloud,
            ms, times, uint32(TAG_SH_LIVE)));
        return true;
    }

    // The sleep ends: Restless (10 s, heroic 5 s more for every earlier sleep); heroic, the cloud goes with it.
    void Wake(Player* p, char const* why)
    {
        auto it = _asleep.find(p->GetGUID());
        if (it == _asleep.end())
            return;
        uint32 const cloud = it->second.cloud;
        _asleep.erase(it);
        p->RemoveAurasDueToSpell(SPELL_SH_SLEEP);
        uint32 const times = TimesSlept(p);
        uint32 const before = times ? times - 1 : 0;
        uint32 const restlessMs = RestlessMs(_heroic, before);
        if (Aura* restless = me->AddAura(SPELL_SH_RESTLESS, p))
        {
            restless->SetMaxDuration(int32(restlessMs));
            restless->SetDuration(int32(restlessMs));
        }
        _restless.erase(p->GetGUID());
        if (RestlessCeilingBinds(_heroic, before) && !_restlessCeilingLogged)
        {
            _restlessCeilingLogged = true;
            Log("restless-ceiling", Acore::StringFormat("player={} sleeps={} ms={}", p->GetName(), times, restlessMs));
        }
        Log("wake", Acore::StringFormat("why={} player={} restless={}ms times={} tag={}", why, p->GetName(),
            restlessMs, times, uint32(TAG_SH_LIVE)));
        if (_heroic && cloud)
            RemoveCloud(cloud, "woke");
    }

    // A sleeper who died or left: no Restless; heroic, the cloud goes.
    void Forget(ObjectGuid guid)
    {
        auto it = _asleep.find(guid);
        if (it == _asleep.end())
            return;
        uint32 const cloud = it->second.cloud;
        _asleep.erase(it);
        _restless.erase(guid);
        if (_heroic && cloud)
            RemoveCloud(cloud, "sleeper-lost");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SH2 Waking Nightmare
    // ----------------------------------------------------------------------------------------------------------------
    void CastNightmare(uint32 k, uint64 landsAt)
    {
        ++_c.nightmareCasts;
        DungeonKit::BarStart const start = _bars.Start(me, nullptr, kNightmareBar);
        Talk(EMOTE_SH_NIGHTMARE);
        Talk(YELL_SH_NIGHTMARE);
        uint32 const soaks = RegisterShelters(landsAt);
        Log("nightmare-cast", Acore::StringFormat("k={} lands={}s bar={} shelters={}", k, landsAt / 1000,
            start == DungeonKit::BarStart::Started ? "started" : "not-started", soaks));
        if (_package)
            _package->OnNightmareCast(*this, k, landsAt);
    }

    // One Soak per cloud alive past the landing and armed before the claim window opens. Normal: counts summing to the
    // players who may sleep (one claim a bot); heroic: one body a cloud, the least slept first. The cloud and the
    // clouds it overlaps are lifted for the claimer (BM-MA1); Restless players are not eligible.
    uint32 RegisterShelters(uint64 landsAt)
    {
        uint64 const clock = _clouds.ClockMs();
        uint64 const toLand = landsAt > _fightMs ? landsAt - _fightMs : 0;
        uint64 const land = clock + toLand;
        uint64 const open = land > Tune::kNightmareLeadMs ? land - Tune::kNightmareLeadMs : 0;
        std::vector<DungeonKit::Puddle> alive;
        for (DungeonKit::Puddle const& p : _clouds.All())
        {
            if (!p.Armed(open) || p.Expired(land + Tune::kCloudAliveMarginMs))
                continue;
            auto it = _cloudInfo.find(p.id);
            if (it == _cloudInfo.end() || (_heroic && !it->second.sleeper.IsEmpty()))
                continue;   // heroic: a cloud someone sleeps in now goes when they wake
            alive.push_back(p);
        }
        uint32 eligible = 0;
        for (Player* p : FightPlayers())
            if (!p->HasAura(SPELL_SH_RESTLESS))
                ++eligible;
        std::vector<uint32> const counts = _heroic ? std::vector<uint32>(alive.size(), 1)
            : SoakCounts(eligible, uint32(alive.size()));
        uint32 registered = 0;
        for (std::size_t i = 0; i < alive.size(); ++i)
            if (counts[i] && RegisterShelter(alive[i], counts[i], toLand, alive))
                ++registered;
        Log("nightmare-shelters", Acore::StringFormat("clouds={} eligible={} soaks={} lead={}ms tag={}", alive.size(),
            eligible, registered, Tune::kNightmareLeadMs, uint32(TAG_SH_NIGHTMARE_SOAK)));
        return registered;
    }

    // The Soak tag a cloud posts (D6H -> D6: a stage 2 bed posts G1's 1530, every other cloud 1511).
    static uint32 ShelterTag(CloudInfo const& info)
    {
        return info.soakTag ? info.soakTag : uint32(TAG_SH_NIGHTMARE_SOAK);
    }

    // One cloud's Soak for the coming Nightmare (`toLand` ms away): `count` claims, Restless barred, the least slept
    // first on heroic (one claim a bot on normal); the cloud and every cloud of `around` it overlaps lifted for the
    // claimer (BM-MA1). False: refused.
    bool RegisterShelter(DungeonKit::Puddle const& c, uint32 count, uint64 toLand,
        std::vector<DungeonKit::Puddle> const& around)
    {
        auto info = _cloudInfo.find(c.id);
        if (info == _cloudInfo.end() || !count)
            return false;
        BossMechanics::Eligibility notRestless;
        notRestless.excludeAuras = { SPELL_SH_RESTLESS };
        MechanicRef soak = Mechanic::Soak(me, DungeonKit::ToPosition(c.center, c.z), Tune::kNightmareSoakRadiusYd,
            uint8(std::min<uint32>(count, 255)), Ms(toLand));
        if (!soak.IsValid())
            return false;
        soak.ClaimWindow(Ms(Tune::kNightmareLeadMs), Ms(Tune::kNightmareStayMs)).Eligible(notRestless)
            .Within(FloorBounds(SLOT_SHADE)).Tag(ShelterTag(info->second));
        if (_heroic)
        {
            BossMechanics::Ordering order;
            order.auraSpell = SPELL_SH_SLEPT;
            order.ascending = true;
            soak.Order(order);
        }
        else
            soak.OneClaimPerBot();
        for (DungeonKit::Puddle const& d : around)
            if (DungeonKit::Distance(c.center, d.center) < c.radius + d.radius)
                if (MechanicHandle zone = _clouds.ZoneOf(d.id))
                    soak.LiftForClaimer(zone);
        info->second.soak = soak.Handle();
        return true;
    }

    // A cloud raised while the Nightmare's bar runs (RegisterShelters ran at the cast start): its own count-1 Soak if
    // it arms before the claim window opens and lives past the landing, the same rule as the cast start's clouds.
    void LateShelter(uint32 id)
    {
        uint64 const landsAt = NightmareLandAt(_nightmareLandK);
        if (landsAt <= _fightMs)
            return;
        uint64 const clock = _clouds.ClockMs();
        uint64 const toLand = landsAt - _fightMs;
        uint64 const land = clock + toLand;
        uint64 const open = land > Tune::kNightmareLeadMs ? land - Tune::kNightmareLeadMs : 0;
        std::vector<DungeonKit::Puddle> const all = _clouds.All();     // a copy: RegisterShelter reads _clouds
        for (DungeonKit::Puddle const& p : all)
        {
            if (p.id != id)
                continue;
            if (!p.Armed(open) || p.Expired(land + Tune::kCloudAliveMarginMs))
            {
                Log("late-shelter-skip", Acore::StringFormat("id={} (arms after the claim window or ends first)", id));
                return;
            }
            bool const ok = RegisterShelter(p, 1, toLand, all);
            Log("late-shelter", Acore::StringFormat("id={} lands={}s soak={} tag={}", id, landsAt / 1000, ok ? 1 : 0,
                ShelterTag(_cloudInfo[id])));
            return;
        }
    }

    // The landing: 75% (heroic 120%) on everyone awake, 7% on a sleeper (the registry's 70% through the sleep's 90%
    // cut). Heroic: each sleeper wakes with a Nightmare of its own.
    void LandNightmare(uint32 k)
    {
        for (auto& [id, info] : _cloudInfo)
            info.soak = {};     // the Soaks resolve at their own timer
        GuidSet awake;
        GuidSet asleep;
        std::vector<ObjectGuid> sleepers;
        for (Player* p : FightPlayers())
        {
            // In a cloud since the last 250 ms poll: asleep in time (a Restless player stays awake).
            if (!IsAsleep(p) && !p->HasAura(SPELL_SH_RESTLESS) && _clouds.PuddleAt(p->GetPosition()))
                OnCloudTick(p, 0);
            if (IsAsleep(p))
            {
                asleep.insert(p->GetGUID());
                sleepers.push_back(p->GetGUID());
            }
            else
                awake.insert(p->GetGUID());
        }
        float const pct = Tune::kNightmarePct(_heroic);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = kSchoolShadow;
        spec.spellId = SPELL_SH_NIGHTMARE;
        spec.weakened = false;
        spec.tag = TAG_SH_NIGHTMARE;
        if (!awake.empty())
            DungeonKit::RegistryHit(me, awake, spec);
        if (!asleep.empty())
        {
            spec.pct = SleeperHitPct();
            spec.tankPct = SleeperHitPct();
            DungeonKit::RegistryHit(me, asleep, spec);
        }
        ++_c.nightmares;
        _c.sleepersAtLanding += uint32(sleepers.size());
        _c.awakeHits += uint32(awake.size());
        Log("nightmare", Acore::StringFormat("k={} awake={} asleep={} pct={:.0f} sleeper-pct={:.0f} tag={}", k,
            awake.size(), asleep.size(), pct, Tune::kNightmareAsleepPct, uint32(TAG_SH_NIGHTMARE)));
        if (_heroic)
            for (ObjectGuid const& guid : sleepers)
                if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                    SpawnPersonalNightmare(p);
        if (_package)
            _package->OnNightmareLanded(*this, k, sleepers);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SH3 Bellowing Roar
    // ----------------------------------------------------------------------------------------------------------------
    void TryRoar()
    {
        uint32 const n = _roarN;
        if (RoarSkipped(n))
        {
            ++_roarN;
            _roarDue = RoarAt(_roarN);
            ++_c.roarsSkipped;
            Log("roar-skipped", Acore::StringFormat("n={} would-land={}s", n, RoarLandAt(n) / 1000));
            return;
        }
        if (StartRoar())
        {
            ++_roarN;
            _roarDue = RoarAt(_roarN);
            return;
        }
        uint64 const retry = _fightMs + DungeonKit::BarLatch::RetryMs(kRoarBar);
        if (retry < RoarAt(n) + Tune::kRoarCastMs)
        {
            _roarDue = retry;
            return;
        }
        ++_roarN;
        _roarDue = RoarAt(_roarN);
        Log("roar-lost", Acore::StringFormat("n={}", n));
    }

    bool StartRoar()
    {
        if (_bars.Start(me, nullptr, kRoarBar) != DungeonKit::BarStart::Started)
            return false;
        ++_c.roars;
        return true;
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag == TAG_SH_ROAR_BAR)
        {
            if (r.Landed())
            {
                LandRoar();
                return;
            }
            if (r.CountsAsKick())
                ++_c.roarsKicked;
            Log("roar-stopped", Acore::StringFormat("end={} kick={}", uint32(r.end), r.CountsAsKick() ? 1 : 0));
            return;
        }
        if (r.tag == TAG_SH_NIGHTMARE_BAR && !r.Landed())
            Log("nightmare-bar-lost", Acore::StringFormat("end={} (the landing is the clock's)", uint32(r.end)));
    }

    // Not kicked: 20% (heroic 40%) and a 2 s fear on everyone (no Weakened: the fear is the cost).
    void LandRoar()
    {
        GuidSet all;
        for (Player* p : FightPlayers())
            all.insert(p->GetGUID());
        if (all.empty())
            return;
        float const pct = Tune::kRoarPct(_heroic);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = kSchoolPhysical;
        spec.spellId = SPELL_SH_ROAR;
        spec.weakened = false;
        spec.rider = SPELL_SH_ROAR_FEAR;
        spec.tag = TAG_SH_ROAR;
        DungeonKit::RegistryHit(me, all, spec);
        Log("roar", Acore::StringFormat("hit={} pct={:.0f} tag={}", all.size(), pct, uint32(TAG_SH_ROAR)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SH4 Corrosive Breath and Tail Sweep
    // ----------------------------------------------------------------------------------------------------------------
    // A Frontal: the tank is never hit by the cone, the armor cut is the tank's (at the resolve, on the boss's clock).
    void StartBreath()
    {
        float const pct = Tune::kBreathPct(_heroic);
        MechanicRef cone = Mechanic::Cone(me, me, Tune::kBreathArcDeg, Tune::kBreathLengthYd, Ms(Tune::kBreathWarnMs),
            BossMechanics::TankExempt::Yes);
        if (cone.IsValid())
        {
            cone.Damage(pct).Weakened().School(kSchoolNature).Spell(SPELL_SH_BREATH).Within(FloorBounds(SLOT_SHADE))
                .Tag(TAG_SH_BREATH);
            Track(cone.Handle());
        }
        if (!_bars.Busy(me))
            DoCastSelf(SPELL_SH_BREATH_LOOK, true);
        _breathLandAt = _fightMs + Tune::kBreathWarnMs;
        ++_c.breaths;
        Log("breath", Acore::StringFormat("n={} pct={:.0f} tag={}", _c.breaths, pct, uint32(TAG_SH_BREATH)));
    }

    void LandBreath()
    {
        _breathLandAt = 0;
        Unit* tank = me->GetVictim();
        if (!tank || !tank->IsAlive())
            return;
        me->AddAura(SPELL_SH_CORROSION, tank);
        Log("corrosion", Acore::StringFormat("on={} armor=-{}% {}ms", tank->GetName(), Tune::kCorrosionArmorPct,
            Tune::kCorrosionMs));
    }

    // A rear cone: 40% (heroic 50%) with Weakened, the tank row on the tank, and a 10 yd throw away from him.
    void StartSweep()
    {
        float const pct = Tune::kSweepPct(_heroic);
        MechanicRef cone = Mechanic::Cone(me, me, Tune::kSweepArcDeg, Tune::kSweepLengthYd, Ms(Tune::kSweepWarnMs));
        if (cone.IsValid())
        {
            ObjectGuid const boss = me->GetGUID();
            std::vector<Vec2> floor = FloorPolygon(SLOT_SHADE);
            cone.Rear().Damage(pct).TankDamage(pct).Weakened().School(kSchoolPhysical).Spell(SPELL_SH_SWEEP)
                .Within(FloorBounds(SLOT_SHADE)).Tag(TAG_SH_SWEEP)
                .OnHit([boss, floor](Unit* hit)
                {
                    Creature* shade = hit ? ObjectAccessor::GetCreature(*hit, boss) : nullptr;
                    if (!shade)
                        return;
                    ThrowFrom(hit, DungeonKit::PlaneOf(shade), Tune::kSweepThrowYd, floor,
                        shade->GetOrientation() + float(M_PI));
                });
            Track(cone.Handle());
        }
        _sweepLandAt = _fightMs + Tune::kSweepWarnMs;
        ++_c.sweeps;
        Log("sweep", Acore::StringFormat("n={} pct={:.0f} throw={:.0f}yd tag={}", _c.sweeps, pct, Tune::kSweepThrowYd,
            uint32(TAG_SH_SWEEP)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SH5 Lethargic Poison
    // ----------------------------------------------------------------------------------------------------------------
    void Poison()
    {
        std::vector<Player*> const picked = DungeonKit::PickPlayers(me, RandomPlayerRule(), Tune::kPoisonTargets);
        std::string names;
        for (Player* p : picked)
        {
            me->CastSpell(p, SPELL_SH_POISON, true);
            me->CastSpell(p, SPELL_SH_POISON_IMPACT, true);
            names += names.empty() ? p->GetName() : "," + p->GetName();
        }
        ++_c.poisons;
        Log("poison", Acore::StringFormat("on={} tag={}", names.empty() ? "none" : names, uint32(TAG_SH_LIVE)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SH6 The Dreamer Sleeps
    // ----------------------------------------------------------------------------------------------------------------
    void StartDreamerSleep(uint32 k, uint64 wakeAt, bool hook)
    {
        _dreamerAsleep = true;
        _dreamerWakeAt = wakeAt;
        ++_c.dreamerSleeps;
        Talk(EMOTE_SH_SLEEPS);
        DoCastSelf(SPELL_SH_DREAMER_SLEEPS, true);
        Position const side = me->GetFirstCollisionPosition(Tune::kDreamwalkerOutYd, float(M_PI) / 2.f);
        uint32 const health = Tune::kDreamwalkerHealth(_heroic);
        if (Creature* walker = SummonAdd(NPC_SH_DREAMWALKER, me->GetPosition(), health))
        {
            walker->GetMotionMaster()->MovePoint(0, side);
            _dreamwalker = walker->GetGUID();
            _pulseDue = _fightMs + Tune::kPulseEveryMs;
        }
        Log("dreamer-sleeps", Acore::StringFormat("k={} wake={}s dreamwalker={} health={}", k, wakeAt / 1000,
            _dreamwalker.IsEmpty() ? "none" : "summoned", health));
        if (hook && _package)
            _package->OnDreamerSleeps(*this, k);
    }

    // `natural`: his 10 s ran out (a living Dreamwalker is taken back and heals him); otherwise D6H stopped his sleeps.
    void EndDreamerSleep(bool natural)
    {
        _dreamerAsleep = false;
        _dreamerWakeAt = 0;
        me->RemoveAurasDueToSpell(SPELL_SH_DREAMER_SLEEPS);
        Creature* walker = ObjectAccessor::GetCreature(*me, _dreamwalker);
        _dreamwalker.Clear();
        if (!walker || !walker->IsAlive())
        {
            Log("dreamer-wakes", "dreamwalker=dead");
            return;
        }
        walker->DespawnOrUnsummon();
        if (!natural)
        {
            Log("dreamer-wakes", "dreamwalker=dismissed");
            return;
        }
        ++_c.dreamwalkersStood;
        Talk(YELL_SH_DREAM_RETURNS);
        bool const heal = DreamHealAllowed(_heroic, _c.dreamHeals);
        if (heal)
        {
            ++_c.dreamHeals;
            int32 const amount = int32(me->CountPctFromMaxHealth(Tune::kDreamHealPct));
            me->CastCustomSpell(me, SPELL_SH_DREAM_RETURNS, &amount, nullptr, nullptr, true);
        }
        Log("dreamwalker-stood", Acore::StringFormat("heal={} heals={} tag={}", heal ? "yes" : "no (cap)",
            _c.dreamHeals, uint32(TAG_SH_DREAMWALKER)));
    }

    // While it lives: 10% (heroic 15%) on everyone every 3 s.
    void Pulse()
    {
        _pulseDue = _fightMs + Tune::kPulseEveryMs;
        Creature* walker = ObjectAccessor::GetCreature(*me, _dreamwalker);
        if (!walker || !walker->IsAlive())
            return;
        GuidSet all;
        for (Player* p : FightPlayers())
            all.insert(p->GetGUID());
        if (all.empty())
            return;
        float const pct = Tune::kPulsePct(_heroic);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = kSchoolNature;
        spec.spellId = SPELL_SH_PULSE;
        spec.weakened = false;
        spec.tag = TAG_SH_PULSE;
        DungeonKit::RegistryHit(me, all, spec);
        ++_c.pulses;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SH7 heroic: the whelps and the personal Nightmares
    // ----------------------------------------------------------------------------------------------------------------
    Creature* SummonAdd(uint32 entry, Position const& at, uint32 health)
    {
        Creature* add = me->SummonCreature(entry, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 5000);
        if (!add)
            return nullptr;
        _summons.Add(add);
        if (health)
        {
            add->SetMaxHealth(health);
            add->SetFullHealth();
        }
        add->SetInCombatWithZone();
        return add;
    }

    void SpawnWhelps()
    {
        uint32 spawned = 0;
        for (uint32 i = 0; i < Tune::kWhelpsPerWave; ++i)
        {
            Point3 const& from = kShadeNorthOpenings[i % kShadeNorthOpenings.size()];
            Position const at(from.x, from.y, from.z, DungeonKit::BearingTo(from.XY(), DungeonKit::PlaneOf(me)));
            if (Creature* whelp = SummonAdd(NPC_SH_WHELP, at, Tune::kWhelpHealth))
            {
                _chasers[whelp->GetGUID()];
                ++spawned;
            }
        }
        _c.whelps += spawned;
        Log("whelps", Acore::StringFormat("spawned={} total={} tag={}", spawned, _c.whelps, uint32(TAG_SH_WHELP)));
    }

    // Each sleeper of a heroic Nightmare: 8,000 + 2,000 for each earlier sleep (no cap by design; the ceiling logged),
    // fixed on its player at 5 yd a second.
    void SpawnPersonalNightmare(Player* p)
    {
        uint32 const times = TimesSlept(p);
        uint32 const before = times ? times - 1 : 0;
        uint32 const health = PersonalNightmareHealth(before);
        if (PersonalNightmareCeilingBinds(before) && !_personalCeilingLogged)
        {
            _personalCeilingLogged = true;
            Log("personal-ceiling", Acore::StringFormat("player={} sleeps={}", p->GetName(), times));
        }
        Position const at = p->GetFirstCollisionPosition(Tune::kNightmareAddReachYd + 1.f,
            float(rand_norm()) * 2.f * float(M_PI));
        Creature* add = SummonAdd(NPC_SH_NIGHTMARE, at, health);
        if (!add)
            return;
        Personal& personal = _personal[add->GetGUID()];
        personal.player = p->GetGUID();
        DungeonKit::ChaserSpec spec;
        spec.speed = Tune::kNightmareAddSpeed;
        spec.reach = Tune::kNightmareAddReachYd;
        spec.endOnArrive = false;
        spec.fixate = true;
        spec.tauntImmune = true;
        ObjectGuid const addGuid = add->GetGUID();
        spec.onArrive = [this, addGuid](Creature* /*chaser*/, Unit* target)
        {
            OnCaught(addGuid, target);
        };
        personal.chase.Start(add, p, spec);
        Talk(EMOTE_SH_SLEEPER_WAKES, p);
        ++_c.personal;
        Log("personal-nightmare", Acore::StringFormat("player={} sleeps={} health={}", p->GetName(), times, health));
    }

    void OnCaught(ObjectGuid add, Unit* target)
    {
        auto it = _personal.find(add);
        if (it == _personal.end() || it->second.caught || !target)
            return;
        it->second.caught = true;
        ++_c.caught;
        Log("personal-caught", Acore::StringFormat("player={} tag={}", target->GetName(),
            uint32(TAG_SH_NIGHTMARE_ADD)));
    }

    // Whelps run at the nearest sleeper while anyone sleeps (a touch wakes them), else fight their victim; a personal
    // Nightmare whose player died or left goes.
    void UpdateChasers(uint32 diff)
    {
        std::vector<Player*> sleepers;
        for (auto const& [guid, info] : _asleep)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                if (IsAsleep(p))
                    sleepers.push_back(p);

        std::vector<ObjectGuid> touched;
        for (auto it = _chasers.begin(); it != _chasers.end();)
        {
            Creature* whelp = ObjectAccessor::GetCreature(*me, it->first);
            if (!whelp || !whelp->IsAlive())
            {
                it = _chasers.erase(it);
                continue;
            }
            DungeonKit::Chaser& chase = it->second;
            Player* nearest = nullptr;
            float best = 0.f;
            for (Player* p : sleepers)
            {
                float const d = whelp->GetExactDist2d(p);
                if (!nearest || d < best)
                {
                    nearest = p;
                    best = d;
                }
            }
            if (nearest)
            {
                if (!chase.Active() || chase.Target() != nearest->GetGUID())
                {
                    if (chase.Active())
                        chase.Stop(whelp);
                    DungeonKit::ChaserSpec spec;
                    spec.speed = 0.f;       // its own run speed
                    spec.reach = Tune::kWhelpTouchYd - 0.5f;
                    spec.fixate = false;
                    spec.tauntImmune = false;
                    chase.Start(whelp, nearest, spec);
                }
                if (TouchWakes(best))
                    touched.push_back(nearest->GetGUID());
            }
            else if (chase.Active())
                chase.Stop(whelp);
            if (chase.Active())
                chase.Update(whelp, diff);
            ++it;
        }
        for (ObjectGuid const& guid : touched)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (!p || !_asleep.count(guid))
                continue;
            ++_c.whelpWakes;
            Log("whelp-woke", Acore::StringFormat("player={} tag={}", p->GetName(), uint32(TAG_SH_WHELP)));
            Wake(p, "whelp");
        }

        for (auto it = _personal.begin(); it != _personal.end();)
        {
            Creature* add = ObjectAccessor::GetCreature(*me, it->first);
            Player* p = ObjectAccessor::GetPlayer(*me, it->second.player);
            if (!add || !add->IsAlive())
            {
                it = _personal.erase(it);
                continue;
            }
            if (!CountsAsPlayer(p) || !p->IsInMap(me))
            {
                it->second.chase.Stop(add);
                add->DespawnOrUnsummon();
                it = _personal.erase(it);
                continue;
            }
            it->second.chase.Update(add, diff);
            ++it;
        }
    }

    void StopChase(ObjectGuid guid, Creature* add)
    {
        auto whelp = _chasers.find(guid);
        if (whelp != _chasers.end())
        {
            if (whelp->second.Active())
                whelp->second.Stop(add);
            _chasers.erase(whelp);
        }
        auto personal = _personal.find(guid);
        if (personal != _personal.end())
        {
            if (personal->second.chase.Active())
                personal->second.chase.Stop(add);
            _personal.erase(personal);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------------------------------------------------
    // The bots: kick the Roar, cure the poison (a reward), whelps first, then the Nightmares, then the Dreamwalker,
    // then him; the cloud looks are never targets. R-ST2 B (CLEAR1): bots never break Deep Slumber (no racial, Tremor
    // Totem or Lichborne), every mode, D6H's Lull included; a human's own breaker still may.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.keepControls.push_back(SPELL_SH_SLEEP);
        d.interrupts.emplace_back(kEntry, SPELL_SH_ROAR_BAR, uint8(2), std::chrono::milliseconds(Tune::kCycleMs));
        d.dispels.emplace_back(SPELL_SH_POISON, uint8(1));
        d.targets.emplace_back(NPC_SH_WHELP, int8(4), BossMechanics::Who::Dps);
        d.targets.emplace_back(NPC_SH_NIGHTMARE, int8(3), BossMechanics::Who::Dps);
        d.targets.emplace_back(NPC_SH_DREAMWALKER, int8(2), BossMechanics::Who::Dps);
        d.ignores.emplace_back(NPC_SH_CLOUD);
        if (_package)
            _package->DescribeExtra(*this, d);
        Mechanic::Describe(me, std::move(d));
    }

    uint64 SecondsTo(uint64 due) const
    {
        return due > _fightMs ? (due - _fightMs) / 1000 : 0;
    }

    std::string Summary() const
    {
        return Acore::StringFormat("clouds={} sleeps={} restless-ticks={} nightmares={} sleepers={} awake-hits={} "
            "roars={} kicked={} skipped={} breaths={} sweeps={} poisons={} dreamer-sleeps={} dreamwalkers-killed={} "
            "dreamwalkers-stood={} heals={} pulses={} whelps={} whelps-killed={} whelp-wakes={} personal={} "
            "personal-killed={} caught={}", _c.clouds, _c.sleeps, _c.restlessTicks, _c.nightmares,
            _c.sleepersAtLanding, _c.awakeHits, _c.roars, _c.roarsKicked, _c.roarsSkipped, _c.breaths, _c.sweeps,
            _c.poisons, _c.dreamerSleeps, _c.dreamwalkersKilled, _c.dreamwalkersStood, _c.dreamHeals, _c.pulses,
            _c.whelps, _c.whelpsKilled, _c.whelpWakes, _c.personal, _c.nightmaresKilled, _c.caught);
    }

    // RB-1: every aura, shape, helper, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup(bool won = false)
    {
        if (_engaged)
            LogSummary(me, kKey, Summary());    // rule 156: once a fight
        _engaged = false;
        if (_package)
        {
            _package->OnEnd(*this, won);
            _package.reset();
        }
        _hardMode = false;
        for (auto& [guid, personal] : _personal)
            if (Creature* add = ObjectAccessor::GetCreature(*me, guid))
                if (personal.chase.Active())
                    personal.chase.Stop(add);
        _personal.clear();
        for (auto& [guid, chase] : _chasers)
            if (Creature* whelp = ObjectAccessor::GetCreature(*me, guid))
                if (chase.Active())
                    chase.Stop(whelp);
        _chasers.clear();
        for (auto& [id, info] : _cloudInfo)
            EndCloud(info);
        _cloudInfo.clear();
        _clouds.Clear(me);
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        _summons.DespawnAll(me);
        _summons.Clear();
        _helpers.DespawnAll(me);
        _helpers.Clear();
        for (BossMechanics::MechanicHandle const& h : _handles)
            if (h)
                Mechanic::Cancel(me, h);
        _handles.clear();
        if (me->IsInWorld())
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    for (uint32 aura : { SPELL_SH_SLEEP, SPELL_SH_RESTLESS, SPELL_SH_SLEPT, SPELL_SH_POISON,
                        SPELL_SH_CORROSION })
                        p->RemoveAurasDueToSpell(aura);
        me->RemoveAurasDueToSpell(SPELL_SH_DREAMER_SLEEPS);
        _asleep.clear();
        _slept.clear();
        _restless.clear();
        _dreamwalker.Clear();
        _dreamerAsleep = false;
        _dreamerWakeAt = 0;
        _pulseDue = 0;
        _cloudRise = true;
        _cloudLifeMs = Tune::kCloudLifeMs;
        _dreamerSleepsOn = true;
        _breathK = 0;
        _sweepK = 0;
        _roarN = 0;
        _roarDue = RoarAt(0);
        _nightmareCastK = 0;
        _nightmareLandK = 0;
        _poisonK = 0;
        _sleepK = 0;
        _cloudK = 0;
        _setK = 0;
        _whelpK = 0;
        _breathLandAt = 0;
        _sweepLandAt = 0;
        _testNightmareAt = 0;
        _restlessCeilingLogged = false;
        _personalCeilingLogged = false;
        _c = Counters();
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    std::unique_ptr<ShadeRework::WakeTheDreamerPackage> _package;
    SunkenTempleShared::SummonSet _summons;         // every combat add (and the package's)
    SunkenTempleShared::SummonSet _helpers;         // the cloud looks
    std::vector<BossMechanics::MechanicHandle> _handles;
    DungeonKit::PuddleField _clouds{ Milliseconds(Tune::kTickMs) };
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    std::map<uint32, CloudInfo> _cloudInfo;         // by PuddleField id
    std::map<ObjectGuid, SleepInfo> _asleep;
    std::map<ObjectGuid, uint32> _slept;            // times slept this pull
    std::map<ObjectGuid, RestlessClock> _restless;
    std::map<ObjectGuid, DungeonKit::Chaser> _chasers;  // the whelps
    std::map<ObjectGuid, Personal> _personal;       // the personal Nightmares
    ObjectGuid _dreamwalker;
    Counters _c;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
    uint64 _dreamerWakeAt = 0;
    uint64 _pulseDue = 0;
    uint64 _roarDue = RoarAt(0);
    uint64 _breathLandAt = 0;
    uint64 _sweepLandAt = 0;
    uint64 _testNightmareAt = 0;
    uint32 _cloudLifeMs = Tune::kCloudLifeMs;
    uint32 _breathK = 0;
    uint32 _sweepK = 0;
    uint32 _roarN = 0;
    uint32 _nightmareCastK = 0;
    uint32 _nightmareLandK = 0;
    uint32 _poisonK = 0;
    uint32 _sleepK = 0;
    uint32 _cloudK = 0;
    uint32 _setK = 0;
    uint32 _whelpK = 0;
    bool _hardMode = false;
    bool _heroic = false;
    bool _engaged = false;
    bool _cloudRise = true;
    bool _dreamerSleepsOn = true;
    bool _dreamerAsleep = false;
    bool _restlessCeilingLogged = false;
    bool _personalCeilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// 302160 Lumbering Dreamwalker: walks out of him as he sleeps (the boss moves it), never fights; its pulse is the
// boss's (a registry hit). A kill target. Rule 29 every tick.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_lumbering_dreamwalker_rework : public ScriptedAI
{
    explicit npc_lumbering_dreamwalker_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29: every boss add, every tick
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// 302161 Nightmare Whelp (heroic) and 302162 Nightmare (heroic, a sleeper's own): melee adds; the boss drives their
// runs (DungeonKit::Chaser: a whelp at the nearest sleeper, a Nightmare fixed on its player). Rule 29 every tick.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_shade_nightmare_whelp_rework : public ScriptedAI
{
    explicit npc_shade_nightmare_whelp_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29: every boss add, every tick
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

struct npc_shade_personal_nightmare_rework : public ScriptedAI
{
    explicit npc_shade_personal_nightmare_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29: every boss add, every tick
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk shade <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_shade_of_eranikus_rework* FindShadeAI(ChatHandler* handler)
    {
        Creature* boss = SunkenTempleTest::FindBoss(handler, ShadeOfEranikus::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_shade_of_eranikus_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "The Shade of Eranikus is not running boss_shade_of_eranikus_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_shade_of_eranikus_rework::TestMechanic mechanic, char const* what)
    {
        boss_shade_of_eranikus_rework* ai = FindShadeAI(handler);
        if (!ai)
            return false;
        Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        std::string const error = ai->TestFire(mechanic, gm);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Shade of Eranikus: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return SunkenTempleTest::ShowBossInfo(handler, ShadeOfEranikus::kEntry, SLOT_SHADE);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_shade_of_eranikus_rework* ai = FindShadeAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Shade of Eranikus: {}", ai->TestState());
        return true;
    }

    bool HandleCloud(ChatHandler* handler)
    {
        return Fire(handler, boss_shade_of_eranikus_rework::TestMechanic::Cloud,
            "a Deep Slumber cloud at your feet (SH1)");
    }

    bool HandleSleep(ChatHandler* handler)
    {
        return Fire(handler, boss_shade_of_eranikus_rework::TestMechanic::Sleep,
            "a 2 s sleep on you, then Restless (SH1)");
    }

    bool HandleNightmare(ChatHandler* handler)
    {
        return Fire(handler, boss_shade_of_eranikus_rework::TestMechanic::Nightmare,
            "Waking Nightmare (SH2: the 4 s bar and a Soak per cloud)");
    }

    bool HandleRoar(ChatHandler* handler)
    {
        return Fire(handler, boss_shade_of_eranikus_rework::TestMechanic::Roar,
            "Bellowing Roar (SH3: the 3 s kickable bar)");
    }

    bool HandleBreath(ChatHandler* handler)
    {
        return Fire(handler, boss_shade_of_eranikus_rework::TestMechanic::Breath,
            "Corrosive Breath (SH4: the Frontal and the armor cut)");
    }

    bool HandleSweep(ChatHandler* handler)
    {
        return Fire(handler, boss_shade_of_eranikus_rework::TestMechanic::Sweep,
            "Tail Sweep (SH4: the rear cone and the throw)");
    }

    bool HandlePoison(ChatHandler* handler)
    {
        return Fire(handler, boss_shade_of_eranikus_rework::TestMechanic::Poison,
            "Lethargic Poison (SH5: two random players)");
    }

    bool HandleDreamer(ChatHandler* handler)
    {
        return Fire(handler, boss_shade_of_eranikus_rework::TestMechanic::Dreamer,
            "The Dreamer Sleeps (SH6: 10 s and a Lumbering Dreamwalker)");
    }

    bool HandleWhelps(ChatHandler* handler)
    {
        return Fire(handler, boss_shade_of_eranikus_rework::TestMechanic::Whelps,
            "Come, my children (SH7: two whelps from the north openings)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,                            SEC_GAMEMASTER, Console::No },
            { "hardmode",  SunkenTempleTest::HandleShadeHardMode, SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,                           SEC_GAMEMASTER, Console::No },
            { "cloud",     HandleCloud,                           SEC_GAMEMASTER, Console::No },
            { "sleep",     HandleSleep,                           SEC_GAMEMASTER, Console::No },
            { "nightmare", HandleNightmare,                       SEC_GAMEMASTER, Console::No },
            { "roar",      HandleRoar,                            SEC_GAMEMASTER, Console::No },
            { "breath",    HandleBreath,                          SEC_GAMEMASTER, Console::No },
            { "sweep",     HandleSweep,                           SEC_GAMEMASTER, Console::No },
            { "poison",    HandlePoison,                          SEC_GAMEMASTER, Console::No },
            { "dreamer",   HandleDreamer,                         SEC_GAMEMASTER, Console::No },
            { "whelps",    HandleWhelps,                          SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

// ShadeFight.h's registry (the boss keeps it; the hard mode WP registers its factory).
namespace ShadeRework
{
    namespace
    {
        WakeTheDreamerFactory& Factory()
        {
            static WakeTheDreamerFactory factory;
            return factory;
        }
    }

    void RegisterWakeTheDreamer(WakeTheDreamerFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<WakeTheDreamerPackage> CreateWakeTheDreamer(ShadeFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    bool WakeTheDreamerRegistered()
    {
        return static_cast<bool>(Factory());
    }

    ShadeFight* FindShadeFight(Map* map)
    {
        if (!map || map->GetId() != kMapSunkenTemple)
            return nullptr;
        InstanceMap* instanceMap = map->ToInstanceMap();
        InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
        Creature* boss = script ? script->GetCreature(kGuidBossBase + SLOT_SHADE) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_shade_of_eranikus_rework*>(boss->AI());
        return ai && ai->Live() ? ai : nullptr;
    }
}

void AddSC_boss_shade_of_eranikus_rework()
{
    RegisterDungeonReworkCreatureAI(boss_shade_of_eranikus_rework, SunkenTempleRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_lumbering_dreamwalker_rework, SunkenTempleRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_shade_nightmare_whelp_rework, SunkenTempleRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_shade_personal_nightmare_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
