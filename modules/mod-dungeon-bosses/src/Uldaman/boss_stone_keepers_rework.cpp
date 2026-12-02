/*
 * mod-dungeon-bosses, Uldaman D8: the Stone Keepers (4857 x4, The Inheritance) and the trial controller (301250), the
 * first encounter of section 3 (slot 8, encounter 1115 / heroic 1123), normal and heroic. Build spec: SP 2142-2372
 * (SK0-SK6, Build spec 2309), rulings 4, 27, 28, 29, 36; handoff section 3.5 row D8, rules 1-47, sections 3.6, 3.8 (the
 * upper hall within 33 yd), 3.10, s7 #5 A, #10 A, #11 A, #17 A, #25 A, #26 (j) A, #29 A, section 10. The per-guid
 * SmartAI blocks of the four are dropped by rev_stone_keepers_uldaman.sql; bound by apps/dbc-tools source/npcs/uldaman/
 * stone_keepers.py; numbers in StoneKeepersLogic.h, health in UldamanRework.h Health.
 *
 *   The frame  The stock altar ritual 11568 wakes the Keeper nearest its caster (its spell script's SetData(1, 1)): the
 *              Keeper sends Set(DATA_TRIAL_STATE, TRIAL_RUNNING), the instance summons the trial controller 301250 at
 *              the altar, and the controller owns the trial: the registry encounter and the descriptor (rule 31: a
 *              dying Keeper cannot own the Core Burst it warns), the wakes, the powers' clocks, the Restless Ring,
 *              the reset and the end. Sleepers are stone (SPELL_DORMANT, a copy of Stoned 10255 the stun-immune set
 *              lets through: RB-5), passive and immune to all, until their core arrives.
 *   SK0        A dying Keeper cracks (emote 1): 3 s later the Core Burst, an 8 yd circle on the corpse, 40% / 60%;
 *              then the core flies 3 s to the nearest sleeper (a tie within 1 yd to the stock chain order, s7 #17 A),
 *              which wakes with an Inherited Core for every Keeper dead before it and their powers on top of its own.
 *   SK1-SK4    Powers by spawn (s7 #17 A): Trample the south Keeper (2 s bar, 8 yd on it, 40% / 60%, first 4 s, every
 *              10 s), Fault Line the east (2.5 s bar at a random player, tank included, a 4 x 30 yd line from the
 *              Keeper through them, 40% / 60%, first 6 s, every 12 s, emote 2), Boulder the west (an 8 yd Stack at a
 *              random player's spot, a 3 s flight, 100% / 140% split evenly, alone 75% / 140%, first 8 s, every
 *              15 s, emote 3), Granite Shell the north (an absorb of 6,000 / 20,000 for 8 s, first 10 s, every 20 s,
 *              emote 4; broken: gone; held: 25% / 35% to everyone). One cast at a time, each power on its own clock.
 *   SK5        Heroic, the Restless Ring: the three other pedestals (sleepers, and the dead Keepers' pedestals as
 *              echoes, s7 #26 (j) A) each use their own power every 20 s from 7 s, staggered; the Shell pedestal
 *              wards the awake Keeper (20,000).
 *   SK6        Heroic, Inherited Core: +15% damage done per core; the heir's own Trample and Fault Line hit 15%
 *              harder per core.
 *   The end    The fourth death (emote 5): Set(DATA_TRIAL_STATE, TRIAL_DONE): the instance writes slot 8 DONE,
 *              credits 1115 by spell 215030, opens the east Temple Door 124367 and places the chest 301400 / 301401.
 *   The reset  The awake Keeper's evade (its arena guard: the upper hall within 33 yd, RB-26), nobody alive in the hall
 *              for 10 s, or a lost unit: every Keeper back to stone at its pedestal, the dead respawned (RB-20), the
 *              controller gone (TRIAL_DORMANT). A dormant Keeper restores its dead or missing kin (a restart mid-trial
 *              leaves them on a 24 h respawn: RB-23).
 *
 * Every firing logs one INFO line "uldaman-build keepers <mechanic> ..."; `.dbtest uldaman keepers` has info, state,
 * wake, trample, fault, boulder, shell, restless and reset.
 *
 * No stock code is mirrored: the stock instance's spell scripts 11568 and 10255 are called as they are (rule 41).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MechanicProviders.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StoneKeepersLogic.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"
#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace UldamanRework;
using namespace UldamanKeepers;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "keepers";

    // Registered only once bound (R-1-FW m-4): stone_keepers.py binds 4857, 301250 and 301251 (test_uldaman_npcs.py
    // pins the pair).
    bool constexpr kBound = true;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    void LogSk(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    bool Counts(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // s7 #17 A, rule 39: the fight's floor is the upper hall within 33 yd of the altar, on its own floor.
    Arena const& Hall()
    {
        static Arena const hall = KeepersHallArena();
        return hall;
    }

    bool InHall(WorldObject const* o)
    {
        return o && Hall().Contains(DungeonKit::PlaneOf(o), o->GetPositionZ())
            && UldamanRework::SameFloor(kKeepersFloorZ, o->GetPositionZ());
    }

    // The players of the trial: alive, not GMs, in the hall (every pick and every scripted hit; a corpse runner or a
    // player on Archaedas's floor is never picked).
    std::vector<Player*> HallPlayers(Map* map)
    {
        std::vector<Player*> out;
        for (auto const& ref : map->GetPlayers())
            if (Player* player = ref.GetSource())
                if (Counts(player) && InHall(player))
                    out.push_back(player);
        return out;
    }

    Player* RandomOf(std::vector<Player*> const& pool)
    {
        return pool.empty() ? nullptr : pool[urand(0, uint32(pool.size() - 1))];
    }

    std::string NameOf(WorldObject const* o)
    {
        return o ? o->GetName() : std::string("-");
    }

    // The Keeper of `index` (KeeperIndexOf: 0 north, 1 east, 2 west, 3 south), tracked by the instance by spawn guid
    // (RB-3); nullptr when its object is not on the map.
    Creature* KeeperAt(WorldObject const* from, uint32 index)
    {
        InstanceScript* instance = UldamanInstance(from);
        if (!instance || index >= kKeeperCount)
            return nullptr;
        ObjectGuid const guid = instance->GetGuidData(kGuidKeeperBase + index);
        return guid.IsEmpty() ? nullptr : from->GetMap()->GetCreature(guid);
    }

    Creature* ControllerOf(WorldObject const* from)
    {
        InstanceScript* instance = UldamanInstance(from);
        ObjectGuid const guid = instance ? instance->GetGuidData(kGuidTrialController) : ObjectGuid::Empty;
        return guid.IsEmpty() ? nullptr : from->GetMap()->GetCreature(guid);
    }

    char const* KeeperName(uint32 index)
    {
        return index < kKeeperCount ? kKeeperNames[index] : "-";
    }

    // A percent hit of the owner's reference row (the tank row on the tank: RefFlatOn), dealt as a script hit's base
    // point (rule 2).
    void Hit(Creature* owner, Unit* target, uint32 spellId, float pct)
    {
        if (!owner || !target)
            return;
        int32 const amount = int32(DungeonKit::RefFlatOn(owner, target, pct));
        if (amount > 0)
            owner->CastCustomSpell(target, spellId, &amount, nullptr, nullptr, true);
    }

    // RB-20 / RB-30: every dead or missing Keeper back (a dead object respawns in place; one that left the map comes
    // back by spawn id). Returns how many were called back.
    uint32 RestoreRing(WorldObject const* from, char const* why)
    {
        uint32 restored = 0;
        std::string detail;
        for (uint32 i = 0; i < kKeeperCount; ++i)
        {
            Creature* keeper = KeeperAt(from, i);
            switch (RouteFor(keeper != nullptr, keeper && keeper->IsAlive()))
            {
                case RespawnRoute::Object:
                    keeper->Respawn(true);
                    detail += Acore::StringFormat(" {}:object", KeeperName(i));
                    ++restored;
                    break;
                case RespawnRoute::SpawnId:
                    from->GetMap()->ForceCreatureRespawn(kKeeperSpawns[i]);
                    detail += Acore::StringFormat(" {}:spawn", KeeperName(i));
                    ++restored;
                    break;
                case RespawnRoute::None:
                default:
                    break;
            }
        }
        if (restored)
            LogSk("restore", Acore::StringFormat("why={}{}", why, detail));
        return restored;
    }
}

struct npc_uldaman_trial_controller;

namespace
{
    npc_uldaman_trial_controller* TrialAI(Creature* controller);
}

// The Stone Keeper 4857 (four spawns, one entry): a body the trial controller drives. Asleep it is stone (passive,
// immune to all); woken it fights with its arena guard; it tells the controller when it dies, evades or loses a bar.
struct boss_stone_keeper_rework : public ScriptedAI
{
    explicit boss_stone_keeper_rework(Creature* creature)
        : ScriptedAI(creature), _arena(KeepersHallArena(), LeashOptions(kKey))
    {
    }

    void Reset() override
    {
        _arena.Reset();
        _awake = false;
        _lastVictim.Clear();
        _watchMs = 0;
        _restoreMs = 0;
        Settle("reset");
    }

    // The stock altar ritual (spell_uldaman_sub_boss_agro_keepers, 11568): SetData(1, 1) on the alive Keeper nearest
    // its caster, a player or a bot (DC's event 70/2 casts it).
    void SetData(uint32 id, uint32 value) override
    {
        if (id == kAltarDataId && value == kAltarDataValue)
            OnAltar();
    }

    void JustEngagedWith(Unit* /*who*/) override
    {
        _arena.Engage(me);
    }

    void EnterEvadeMode(EvadeReason why) override;
    void JustDied(Unit* killer) override;
    void OnSpellFailed(SpellInfo const* spell) override;

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        _watchMs += diff;
        if (!_awake)
        {
            DormantTick();
            return;
        }
        if (_watchMs >= Tune::kWatchMs)
        {
            _watchMs = 0;
            if (!TrialHolds())
            {
                LogSk("keeper-orphaned", Acore::StringFormat("keeper={} (no running trial owns it)", me->GetName()));
                EnterEvadeMode(EVADE_REASON_OTHER);
                return;
            }
        }
        if (Unit* victim = me->GetVictim())
            _lastVictim = victim->GetGUID();
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off the hall, or nobody on it for 10 s: evading (the trial resets with it, RB-26)
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        DoMeleeAttackIfReady();
    }

    // ---- the controller's calls ------------------------------------------------------------------------------------

    bool IsAwake() const
    {
        return _awake;
    }

    ObjectGuid LastVictim() const
    {
        return _lastVictim;
    }

    // Its core arrived (or the altar chose it): no longer stone, its cores on.
    void Wake(uint32 cores, bool heroic)
    {
        _awake = true;
        _watchMs = 0;
        me->RemoveAurasDueToSpell(SPELL_DORMANT);
        me->RemoveAurasDueToSpell(SPELL_STONED_STOCK);
        me->SetReactState(REACT_AGGRESSIVE);
        if (me->IsImmuneToAll())
            me->SetImmuneToAll(false);
        SetCores(cores, heroic);
    }

    // SK0 / SK6 (rule 25: reasserted every second by the controller): the Inherited Core stacks.
    void SetCores(uint32 cores, bool heroic)
    {
        uint32 const spell = heroic ? SPELL_INHERITED_CORE_HEROIC : SPELL_INHERITED_CORE;
        uint32 const have = DungeonKit::Stacks(me, spell);
        if (have != cores)
            DungeonKit::AddStacks(me, spell, int32(cores) - int32(have), me, Tune::kMaxCores);
    }

    // Back to its sleep: no shell, no cores, stone.
    void Settle(char const* why)
    {
        me->RemoveAurasDueToSpell(SPELL_GRANITE_SHELL);
        me->RemoveAurasDueToSpell(SPELL_INHERITED_CORE);
        me->RemoveAurasDueToSpell(SPELL_INHERITED_CORE_HEROIC);
        Petrify(why);
    }

private:
    void OnAltar();
    bool TrialHolds() const;

    // Rule 41: a sleeper is stone; SPELL_DORMANT's AuraScript (the stock spell_uldaman_stoned_aura) makes it passive
    // and immune to all; the flags are kept by hand too (also before it is in the world, at its creation: a sleeper
    // 14 yd from the altar must never aggro), so a missing aura row never leaves a sleeper awake.
    void Petrify(char const* why)
    {
        if (_awake || !me->IsAlive())
            return;
        if (me->IsInWorld() && !me->HasAura(SPELL_DORMANT))
        {
            me->CastSpell(me, SPELL_DORMANT, true);
            if (!me->HasAura(SPELL_DORMANT) && !_petrifyRefusedLogged)
            {
                _petrifyRefusedLogged = true;
                LogSk("petrify-refused", Acore::StringFormat("keeper={} why={} (flags set by hand)", me->GetName(),
                    why));
            }
        }
        if (me->GetReactState() != REACT_PASSIVE)
            me->SetReactState(REACT_PASSIVE);
        if (!me->IsImmuneToAll())
            me->SetImmuneToAll(true);
    }

    // Asleep, every second: stay stone (the trial is not over); while the trial is dormant, call back every dead or
    // missing Keeper (a restart mid-trial, a wipe the controller could not clean: RB-23).
    void DormantTick()
    {
        if (_watchMs < Tune::kWatchMs)
            return;
        uint32 const step = _watchMs;
        _watchMs = 0;
        InstanceScript* instance = UldamanInstance(me);
        if (!instance || !me->IsAlive())
            return;
        uint32 const trial = instance->GetData(DATA_TRIAL_STATE);
        if (trial != TRIAL_DONE)
            Petrify("watch");
        if (trial != TRIAL_DORMANT)
        {
            _restoreMs = 0;
            return;
        }
        _restoreMs += step;
        if (_restoreMs < Tune::kRestoreRingMs)
            return;
        _restoreMs = 0;
        RestoreRing(me, "dormant");
    }

    DungeonKit::ArenaGuard _arena;
    ObjectGuid _lastVictim;
    uint32 _watchMs = 0;
    uint32 _restoreMs = 0;
    bool _awake = false;
    bool _petrifyRefusedLogged = false;
};

namespace
{
    boss_stone_keeper_rework* KeeperAI(Creature* keeper)
    {
        return (keeper && keeper->IsAIEnabled) ? dynamic_cast<boss_stone_keeper_rework*>(keeper->AI()) : nullptr;
    }
}

// The trial controller 301250: an invisible, passive helper the instance summons at the altar when the first Keeper
// wakes (TRIAL_RUNNING) and removes when the trial ends or resets. It owns the registry encounter and the descriptor
// (rule 31), the wakes and their powers, the cores, the Restless Ring and every scripted hit.
struct npc_uldaman_trial_controller : public ScriptedAI
{
    explicit npc_uldaman_trial_controller(Creature* creature)
        : ScriptedAI(creature), _bounds(KeepersHallFloorBounds()), _sink(std::make_shared<StackSink>())
    {
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetCombatMovement(false);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }    // it never fights: the trial's reset is ResetTrial

    bool Running() const
    {
        return _running;
    }

    bool IsAwakeKeeper(Creature const* keeper) const
    {
        if (!_running || _awake < 0 || !keeper)
            return false;
        std::optional<uint32> const index = KeeperIndexOf(keeper->GetSpawnId());
        return index && int32(*index) == _awake;
    }

    // ---- the start --------------------------------------------------------------------------------------------------

    // The altar chose `first` (s7 #17 A: the Keeper nearest the ritual's caster).
    void Begin(Creature* first)
    {
        if (_running || !first)
        {
            LogSk("begin-ignored", Acore::StringFormat("running={} keeper={}", _running ? 1 : 0, NameOf(first)));
            return;
        }
        std::optional<uint32> const index = KeeperIndexOf(first->GetSpawnId());
        if (!index)
        {
            LogSk("begin-refused", Acore::StringFormat("spawn={} is not one of the four", first->GetSpawnId()));
            ResetTrial("unknown-keeper");
            return;
        }
        ClearState();
        _running = true;
        _heroic = DungeonKit::IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_STONE_KEEPERS;
        Mechanic::BeginEncounter(me, options);
        Describe();
        if (_heroic)
            _ring = StartRing(*index);
        Wake(first, *index, ObjectGuid::Empty);
        if (boss_stone_keeper_rework* ai = KeeperAI(first))
            ai->Talk(EMOTE_TRIAL_BEGINS);
        OnBossPull(first, kKey);
        LogSk("begin", Acore::StringFormat("first={} ({}) power={} heroic={} hall-players={}", KeeperName(*index),
            first->GetSpawnId(), PowerName(PowerOf(*index)), _heroic ? 1 : 0, HallPlayers(me->GetMap()).size()));
    }

    // ---- the Keepers' reports ---------------------------------------------------------------------------------------

    void OnKeeperDied(Creature* keeper, Unit* killer)
    {
        if (!_running || !keeper)
            return;
        std::optional<uint32> const index = KeeperIndexOf(keeper->GetSpawnId());
        if (!index)
            return;
        uint8 const bit = uint8(1u << *index);
        if (_deadMask & bit)
        {
            LogSk("death-again", Acore::StringFormat("keeper={}", KeeperName(*index)));
            return;
        }
        _deadMask |= bit;
        ++_deaths;
        bool const wasAwake = _awake == int32(*index);
        boss_stone_keeper_rework* ai = KeeperAI(keeper);
        ObjectGuid const victim = ai ? ai->LastVictim() : ObjectGuid::Empty;
        if (wasAwake)
        {
            _awake = -1;
            _powers = 0;
            CancelBar("death");
        }
        DropShells(keeper);
        LogSk("death", Acore::StringFormat("keeper={} killer={} awake={} deaths={} at={}ms", KeeperName(*index),
            NameOf(killer), wasAwake ? 1 : 0, _deaths, _now));
        if (TrialComplete(_deadMask))
        {
            Finish(keeper);
            return;
        }
        if (!wasAwake)
        {
            // A sleeper killed by other means (a GM): its pedestal echoes on heroic; no core, no heir.
            if (_heroic)
                SummonEcho(*index);
            return;
        }
        StartInheritance(keeper, *index, victim);
    }

    void OnKeeperEvaded(Creature* keeper, EvadeReason why)
    {
        if (!_running || !keeper)
            return;
        LogSk("evade", Acore::StringFormat("keeper={} reason={}", keeper->GetName(), uint32(why)));
        ResetTrial("evade");
    }

    // Rule 15: a bar that failed ends its shape.
    void OnBarFailed(Creature* keeper, uint32 spellId)
    {
        if (_bar.active && keeper && _bar.source == keeper->GetGUID() && _bar.spell == spellId)
            CancelBar("bar-failed");
    }

    // ---- the reset (RB-1, RB-26: one condition, explicit) -----------------------------------------------------------

    void ResetTrial(char const* why)
    {
        if (_resetting)
            return;
        _resetting = true;
        LogSk("reset", Acore::StringFormat("why={} deaths={} at={}ms awake={}", why, _deaths, _now,
            _awake >= 0 ? KeeperName(uint32(_awake)) : "-"));
        Cleanup(why);
        for (uint32 i = 0; i < kKeeperCount; ++i)
        {
            Creature* keeper = KeeperAt(me, i);
            boss_stone_keeper_rework* ai = KeeperAI(keeper);
            if (keeper && keeper->IsAlive() && ai)
            {
                if (ai->IsAwake())
                    keeper->AI()->EnterEvadeMode(EVADE_REASON_OTHER);  // walks home and turns to stone (Reset)
                else
                    ai->Settle(why);
            }
        }
        RestoreRing(me, why);
        _running = false;
        // Last: the instance removes this controller (deferred to the map's remove list; nothing below this line).
        if (InstanceScript* instance = UldamanInstance(me))
            instance->SetData(DATA_TRIAL_STATE, TRIAL_DORMANT);
    }

    // ---- `.dbtest uldaman keepers` ----------------------------------------------------------------------------------

    bool ForcePower(Power power)
    {
        if (!_running || _awake < 0)
            return false;
        _forced = power;
        return true;
    }

    uint32 ForceRestless()
    {
        if (!_running)
            return 0;
        uint32 cast = 0;
        for (uint32 i = 0; i < kKeeperCount; ++i)
        {
            if (int32(i) == _awake || (_core.active && i == _core.heir))
                continue;
            CastRestless(i);
            ++cast;
        }
        return cast;
    }

    std::string DescribeState() const
    {
        std::string powers;
        for (std::size_t i = 0; i < kPowerCount; ++i)
            if (_powers & PowerBit(Power(i)))
                powers += Acore::StringFormat(" {}@{}", kPowerNames[i], int32(_due[i]) - int32(_now));
        std::string ring;
        for (uint32 i = 0; i < kKeeperCount; ++i)
            if (_ring.on[i])
                ring += Acore::StringFormat(" {}@{}", KeeperName(i), int32(_ring.at[i]) - int32(_now));
        return Acore::StringFormat("running={} heroic={} now={} awake={} cores={} dead=0x{:X} | powers:{} | bar={} "
            "core={} boulders={} shells={} | ring:{} | wakes={} tramples={} faults={} boulders={} shells={} "
            "broken={} held={} restless={}", _running ? 1 : 0, _heroic ? 1 : 0, _now,
            _awake >= 0 ? KeeperName(uint32(_awake)) : "-", _cores, uint32(_deadMask), powers.empty() ? " -" : powers,
            _bar.active ? PowerName(_bar.power) : "-", _core.active ? Acore::StringFormat("{}->{}",
            KeeperName(_core.dying), KeeperName(_core.heir)) : std::string("-"), _boulders.size(), _shells.size(),
            ring.empty() ? " -" : ring, _wakes, _tramples, _faults, _boulderCount, _shellCount, _shellsBroken,
            _shellsHeld, _restless);
    }

    // ---- the clock --------------------------------------------------------------------------------------------------

    void UpdateAI(uint32 diff) override
    {
        if (!_running)
            return;
        if (_pendingReset)
        {
            ResetTrial(_pendingReset);
            return;
        }
        _now += diff;
        _watchMs += diff;
        if (_watchMs >= Tune::kWatchMs)
        {
            uint32 const step = _watchMs;
            _watchMs = 0;
            if (!Watch(step))
                return;     // reset
        }
        DrainSink();
        UpdateBar();
        UpdateLooks();
        UpdateBoulders();
        UpdateShells();
        if (!UpdateCore())
            return;         // reset
        if (_heroic)
            UpdateRing();
        UpdatePowers();
    }

private:
    struct StackSink
    {
        std::vector<std::pair<uint32, std::vector<ObjectGuid>>> results;
    };

    // The awake Keeper's power in flight (one cast at a time; Boulder and Shell have no bar).
    struct Bar
    {
        bool active = false;
        Power power = Power::Trample;
        uint32 spell = 0;
        uint32 resolveAt = 0;
        MechanicHandle shape;
        ObjectGuid source;
    };

    // A look its caster plays as a shape resolves.
    struct Look
    {
        uint32 at = 0;
        ObjectGuid source;
        uint32 spell = 0;
        uint32 shapeId = 0;
    };

    struct Boulder
    {
        MechanicHandle stack;
        Position at;
        ObjectGuid source;
        ObjectGuid target;
        uint32 launchAt = 0;
        uint32 landAt = 0;
        bool launched = false;
        bool done = false;
        bool restless = false;
    };

    struct Shell
    {
        ObjectGuid keeper;
        uint32 raisedAt = 0;
        bool ward = false;
    };

    // SK0: a core between a corpse and its heir.
    struct Core
    {
        bool active = false;
        uint32 dying = 0;
        uint32 heir = 0;
        Position corpse;
        uint32 burstAt = 0;
        uint32 wakeAt = 0;
        bool burstDone = false;
        MechanicHandle burst;
        ObjectGuid stalker;
        ObjectGuid victim;
    };

    Creature* Keeper(int32 index) const
    {
        return index < 0 ? nullptr : KeeperAt(me, uint32(index));
    }

    Creature* Find(ObjectGuid const& guid) const
    {
        return guid.IsEmpty() ? nullptr : me->GetMap()->GetCreature(guid);
    }

    void ClearState()
    {
        _now = 0;
        _watchMs = 0;
        _nobodyMs = 0;
        _deadMask = 0;
        _deaths = 0;
        _awake = -1;
        _cores = 0;
        _powers = 0;
        _due.fill(0);
        _forced.reset();
        _bar = Bar();
        _looks.clear();
        _boulders.clear();
        _shells.clear();
        _core = Core();
        _ring = RingClocks();
        _echo.fill(ObjectGuid::Empty);
        _sink->results.clear();
        _resetting = false;
        _pendingReset = nullptr;
        _wakes = _tramples = _faults = _boulderCount = _shellCount = _shellsBroken = _shellsHeld = _restless = 0;
    }

    // Boss data (SP Bots, s7 #11 A): kill order a Granite Shell while it holds, then the awake Keeper; the sleepers
    // (stone, immune) are left alone; no interrupt, no dispel (the kick and dispel table).
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(uint32(NPC_STONE_KEEPER), int8(2), BossMechanics::Who::Dps,
            BossMechanics::Condition::HasAura(SPELL_GRANITE_SHELL));
        d.targets.emplace_back(uint32(NPC_STONE_KEEPER), int8(1), BossMechanics::Who::Dps,
            BossMechanics::Condition::LacksAura(SPELL_DORMANT));
        d.ignores.emplace_back(uint32(NPC_STONE_KEEPER), BossMechanics::Condition::HasAura(SPELL_DORMANT));
        Mechanic::Describe(me, std::move(d));
    }

    // ---- wakes ------------------------------------------------------------------------------------------------------

    // Rule 19: the heir picks the tank first (the fallen Keeper's last victim, else a tank by role, nearest), then the
    // nearest player.
    Unit* PickTank(ObjectGuid const& victim, std::vector<Player*> const& players, Creature* keeper) const
    {
        if (!victim.IsEmpty())
            if (Unit* v = ObjectAccessor::GetUnit(*me, victim))
                if (v->IsAlive() && InHall(v))
                    return v;
        Player* tank = nullptr;
        Player* nearest = nullptr;
        for (Player* p : players)
        {
            if (!nearest || keeper->GetExactDist2d(p) < keeper->GetExactDist2d(nearest))
                nearest = p;
            BossMechanics::Role const role = BossMechanics::GetRoleProvider().Get(nullptr, p);
            if (BossMechanics::HasRole(role, BossMechanics::Role::Tank)
                && (!tank || keeper->GetExactDist2d(p) < keeper->GetExactDist2d(tank)))
                tank = p;
        }
        return tank ? tank : nearest;
    }

    void Wake(Creature* keeper, uint32 index, ObjectGuid const& victim)
    {
        _awake = int32(index);
        _cores = CoresOf(_deadMask);
        _powers = PowersOf(index, _deadMask);
        for (std::size_t i = 0; i < kPowerCount; ++i)
            _due[i] = _now + kFirstMs[i];
        _forced.reset();
        if (boss_stone_keeper_rework* ai = KeeperAI(keeper))
            ai->Wake(_cores, _heroic);
        std::vector<Player*> const players = HallPlayers(me->GetMap());
        for (Player* p : players)
        {
            keeper->EngageWithTarget(p);
            for (Unit* pet : p->m_Controlled)
                if (pet && pet->IsAlive() && InHall(pet))
                    keeper->EngageWithTarget(pet);
        }
        Unit* tank = PickTank(victim, players, keeper);
        if (tank)
        {
            keeper->AddThreat(tank, Tune::kWakeTankThreat);
            keeper->AI()->AttackStart(tank);
        }
        Mechanic::TrackUnit(me, keeper);
        ++_wakes;
        std::string powers;
        for (std::size_t i = 0; i < kPowerCount; ++i)
            if (_powers & PowerBit(Power(i)))
                powers += Acore::StringFormat("{}{}", powers.empty() ? "" : ",", kPowerNames[i]);
        LogSk("wake", Acore::StringFormat("keeper={} power={} cores={} powers={} tank={} engaged={}",
            KeeperName(index), PowerName(PowerOf(index)), _cores, powers, NameOf(tank), players.size()));
    }

    // The sleepers that may inherit: alive, stone, never dead in this trial, not the awake one.
    std::array<std::optional<Vec2>, kKeeperCount> Sleepers() const
    {
        std::array<std::optional<Vec2>, kKeeperCount> out{};
        for (uint32 i = 0; i < kKeeperCount; ++i)
        {
            if ((_deadMask & (1u << i)) || int32(i) == _awake)
                continue;
            Creature* keeper = KeeperAt(me, i);
            boss_stone_keeper_rework* ai = KeeperAI(keeper);
            if (keeper && keeper->IsAlive() && ai && !ai->IsAwake())
                out[i] = DungeonKit::PlaneOf(keeper);
        }
        return out;
    }

    // ---- SK0 the Inheritance ----------------------------------------------------------------------------------------

    void StartInheritance(Creature* keeper, uint32 dying, ObjectGuid const& victim)
    {
        if (boss_stone_keeper_rework* ai = KeeperAI(keeper))
            ai->Talk(EMOTE_CORE);
        Position const corpse = keeper->GetPosition();
        std::optional<uint32> const heir = PickHeir(DungeonKit::PlaneOf(keeper), Sleepers(), dying);
        if (!heir)
        {
            // inside the Keeper's JustDied: the reset (which respawns the dead) waits for the next tick
            _pendingReset = "no-heir";
            return;
        }
        float const pct = Tune::kCoreBurstPct(_heroic);
        MechanicRef burst = Mechanic::Circle(me, BossMechanics::Anchor(corpse), Tune::kCoreBurstRadiusYd,
            Ms(Tune::kCrackMs));
        if (burst.IsValid())
            burst.Damage(pct).TankDamage(pct).Spell(SPELL_CORE_BURST_HIT).ZTolerance(kSameFloorYd).Within(_bounds)
                .Tag(TAG_CORE_BURST);
        _core = Core();
        _core.active = true;
        _core.dying = dying;
        _core.heir = *heir;
        _core.corpse = corpse;
        _core.burstAt = _now + Tune::kCrackMs;
        _core.wakeAt = _now + Tune::kCrackMs + Tune::kCoreFlightMs;
        _core.burst = burst.Handle();
        _core.victim = victim;
        if (TempSummon* stalker = me->SummonCreature(NPC_KEEPER_PEDESTAL, corpse, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kCrackMs + Tune::kCoreFlightMs + 2000))
            _core.stalker = stalker->GetGUID();
        if (_heroic)
        {
            HandOverRing(_ring, dying, *heir);
            SummonEcho(dying);
        }
        Creature* heirUnit = KeeperAt(me, *heir);
        LogSk("core", Acore::StringFormat("dying={} heir={} distance={:.1f} chain-steps={} pct={:.0f} next-cores={}",
            KeeperName(dying), KeeperName(*heir), heirUnit ? heirUnit->GetExactDist2d(corpse.GetPositionX(),
            corpse.GetPositionY()) : -1.f, ChainSteps(dying, *heir), pct, CoresOf(_deadMask)));
    }

    // False when it reset the trial.
    bool UpdateCore()
    {
        if (!_core.active)
            return true;
        if (!_core.burstDone && _now >= _core.burstAt)
        {
            _core.burstDone = true;
            Creature* stalker = Find(_core.stalker);
            Creature* heir = KeeperAt(me, _core.heir);
            if (stalker)
            {
                stalker->CastSpell(stalker, SPELL_CORE_BURST_LOOK, true);
                if (heir)
                    stalker->CastSpell(heir->GetPositionX(), heir->GetPositionY(), heir->GetPositionZ(),
                        SPELL_CORE_FLIGHT, true);
            }
            LogSk("core-burst", Acore::StringFormat("dying={} heir={}", KeeperName(_core.dying),
                KeeperName(_core.heir)));
        }
        if (_now < _core.wakeAt)
            return true;
        Core const core = _core;
        _core = Core();
        std::optional<uint32> heir = core.heir;
        Creature* keeper = KeeperAt(me, *heir);
        boss_stone_keeper_rework* ai = KeeperAI(keeper);
        if (!keeper || !keeper->IsAlive() || (_deadMask & (1u << *heir)) || !ai || ai->IsAwake())
        {
            // its heir is gone (a GM, a despawn): the next nearest sleeper inherits
            heir = PickHeir(Vec2{ core.corpse.GetPositionX(), core.corpse.GetPositionY() }, Sleepers(), core.dying);
            keeper = heir ? KeeperAt(me, *heir) : nullptr;
            LogSk("heir-repicked", Acore::StringFormat("was={} now={}", KeeperName(core.heir),
                heir ? KeeperName(*heir) : "-"));
            if (!keeper)
            {
                ResetTrial("heir-lost");
                return false;
            }
            if (_heroic)
                HandOverRing(_ring, core.heir, *heir);   // the lost heir's pedestal echoes in the new heir's turn
        }
        Wake(keeper, *heir, core.victim);
        return true;
    }

    void SummonEcho(uint32 index)
    {
        if (!_echo[index].IsEmpty())
            return;
        Point3 const& spot = kKeeperSpots[index];
        if (TempSummon* echo = me->SummonCreature(NPC_KEEPER_PEDESTAL, Position(spot.x, spot.y, spot.z, spot.o),
            TEMPSUMMON_MANUAL_DESPAWN))
            _echo[index] = echo->GetGUID();
    }

    // ---- SK1-SK4 the awake Keeper's powers --------------------------------------------------------------------------

    void UpdatePowers()
    {
        if (!_running || _awake < 0 || _bar.active)
            return;
        Creature* keeper = Keeper(_awake);
        boss_stone_keeper_rework* ai = KeeperAI(keeper);
        if (!keeper || !keeper->IsAlive() || !ai || !ai->IsAwake() || !keeper->IsInCombat()
            || keeper->HasUnitState(UNIT_STATE_CASTING) || keeper->IsInEvadeMode())
            return;
        bool const forced = _forced.has_value();
        std::optional<Power> const power = forced ? _forced : NextPower(_powers, _due, _now);
        _forced.reset();
        if (power)
            StartPower(*power, keeper, ai, forced);
    }

    void Reschedule(Power power, bool forced)
    {
        std::size_t const i = std::size_t(power);
        if (!forced || (_powers & PowerBit(power)))
            _due[i] = NextDue(_due[i], EveryMs(power), _now);
    }

    void Refused(Power power, SpellCastResult result)
    {
        _due[std::size_t(power)] = _now + Tune::kBarRetryMs;    // rule 15
        LogSk("bar-refused", Acore::StringFormat("power={} result={}", PowerName(power), uint32(result)));
    }

    void StartPower(Power power, Creature* keeper, boss_stone_keeper_rework* ai, bool forced)
    {
        switch (power)
        {
            case Power::Trample:
            {
                SpellCastResult const result = keeper->CastSpell(keeper, SPELL_TRAMPLE_BAR, false);
                if (result != SPELL_CAST_OK)
                {
                    Refused(power, result);
                    return;
                }
                float const pct = HeirHitPct(Tune::kTramplePct(_heroic), _cores, _heroic);
                MechanicHandle const h = RegisterTrample(keeper, BossMechanics::Anchor(keeper), pct, TAG_TRAMPLE);
                StartBar(power, SPELL_TRAMPLE_BAR, Tune::kTrampleCastMs, h, keeper);
                ++_tramples;
                Reschedule(power, forced);
                LogSk("trample", Acore::StringFormat("keeper={} pct={:.1f} cores={}", keeper->GetName(), pct,
                    _cores));
                return;
            }
            case Power::FaultLine:
            {
                Player* target = RandomOf(HallPlayers(me->GetMap()));
                if (!target)
                {
                    _due[std::size_t(power)] = _now + Tune::kBarRetryMs;
                    return;
                }
                SpellCastResult const result = keeper->CastSpell(target, SPELL_FAULT_LINE_BAR, false);
                if (result != SPELL_CAST_OK)
                {
                    Refused(power, result);
                    return;
                }
                ai->Talk(EMOTE_FAULT_LINE, target);
                float const pct = HeirHitPct(Tune::kFaultPct(_heroic), _cores, _heroic);
                MechanicHandle const h = RegisterFaultLine(keeper, keeper->GetPosition(), target, pct,
                    TAG_FAULT_LINE);
                StartBar(power, SPELL_FAULT_LINE_BAR, Tune::kFaultCastMs, h, keeper);
                ++_faults;
                Reschedule(power, forced);
                LogSk("fault-line", Acore::StringFormat("keeper={} target={} pct={:.1f} cores={}", keeper->GetName(),
                    target->GetName(), pct, _cores));
                return;
            }
            case Power::Boulder:
            {
                Player* target = RandomOf(HallPlayers(me->GetMap()));
                if (!target)
                {
                    _due[std::size_t(power)] = _now + Tune::kBarRetryMs;
                    return;
                }
                ai->Talk(EMOTE_BOULDER, target);
                ThrowBoulder(keeper, target, false);
                Reschedule(power, forced);
                return;
            }
            case Power::Shell:
            default:
            {
                Reschedule(power, forced);
                if (keeper->HasAura(SPELL_GRANITE_SHELL))
                {
                    LogSk("shell-skipped", Acore::StringFormat("keeper={} (a shell already holds)",
                        keeper->GetName()));
                    return;
                }
                ai->Talk(EMOTE_SHELL);
                RaiseShell(keeper, false);
                return;
            }
        }
    }

    void StartBar(Power power, uint32 spell, uint32 castMs, MechanicHandle shape, Creature* keeper)
    {
        _bar = Bar();
        _bar.active = true;
        _bar.power = power;
        _bar.spell = spell;
        _bar.resolveAt = _now + castMs;
        _bar.shape = shape;
        _bar.source = keeper->GetGUID();
        uint32 const look = power == Power::Trample ? SPELL_TRAMPLE_LOOK : SPELL_FAULT_LINE_LOOK;
        _looks.push_back({ _now + castMs, keeper->GetGUID(), look, shape.id });
    }

    void UpdateBar()
    {
        if (_bar.active && _now >= _bar.resolveAt)
            _bar = Bar();   // the registry resolved its shape
    }

    void CancelBar(char const* why)
    {
        if (!_bar.active)
            return;
        if (_bar.shape)
            Mechanic::Cancel(me, _bar.shape);
        uint32 const id = _bar.shape.id;
        _looks.erase(std::remove_if(_looks.begin(), _looks.end(), [id](Look const& l) { return l.shapeId == id; }),
            _looks.end());
        LogSk("bar-cancelled", Acore::StringFormat("power={} why={}", PowerName(_bar.power), why));
        _bar = Bar();
    }

    // SK1 (and its pedestal echo): an 8 yd circle, the tank included (rule 17).
    MechanicHandle RegisterTrample(Creature* /*source*/, BossMechanics::Anchor const& at, float pct, uint32 tag)
    {
        MechanicRef ref = Mechanic::Circle(me, at, Tune::kTrampleRadiusYd, Ms(Tune::kTrampleCastMs));
        if (ref.IsValid())
            ref.Damage(pct).TankDamage(pct).Spell(SPELL_TRAMPLE_HIT).ZTolerance(kSameFloorYd).Within(_bounds)
                .Tag(tag);
        return ref.Handle();
    }

    // SK2 (and its pedestal echo): 4 yd wide, 30 yd from `from` through `target`, fixed at the bar's start.
    MechanicHandle RegisterFaultLine(Creature* /*source*/, Position const& from, Unit* target, float pct, uint32 tag)
    {
        float const facing = DungeonKit::BearingTo(Vec2{ from.GetPositionX(), from.GetPositionY() },
            DungeonKit::PlaneOf(target));
        Position const start(from.GetPositionX(), from.GetPositionY(), from.GetPositionZ(), facing);
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(start), facing, Tune::kFaultLengthYd,
            Tune::kFaultWidthYd, Ms(Tune::kFaultCastMs));
        if (ref.IsValid())
            ref.Damage(pct).TankDamage(pct).Spell(SPELL_FAULT_LINE_HIT).ZTolerance(kSameFloorYd).Within(_bounds)
                .Tag(tag);
        return ref.Handle();
    }

    void UpdateLooks()
    {
        for (auto it = _looks.begin(); it != _looks.end();)
        {
            if (_now < it->at)
            {
                ++it;
                continue;
            }
            if (Creature* source = Find(it->source))
                if (source->IsAlive() && source->IsInWorld())
                    source->CastSpell(source, it->spell, true);
            it = _looks.erase(it);
        }
    }

    // ---- SK3 Boulder ------------------------------------------------------------------------------------------------

    void ThrowBoulder(Creature* source, Player* target, bool restless)
    {
        Position const at = target->GetPosition();
        std::weak_ptr<StackSink> weak = _sink;
        MechanicRef ref = Mechanic::Stack(me, BossMechanics::Anchor(at), Tune::kBoulderRadiusYd,
            Ms(Tune::kBoulderFlightMs));
        if (ref.IsValid())
        {
            BossMechanics::Eligibility everyone;
            everyone.playersOnly = true;    // a pet takes no share
            ref.Eligible(everyone).ZTolerance(kSameFloorYd).Within(_bounds)
                .Tag(restless ? TAG_RESTLESS_BOULDER : TAG_BOULDER)
                .OnResolve([weak](BossMechanics::ResolveResult const& r)
                {
                    // rule 11, RB-35: queue only; the controller deals the shares on its next tick
                    if (std::shared_ptr<StackSink> sink = weak.lock())
                        sink->results.push_back({ r.mechanicId, r.hits });
                });
        }
        Boulder b;
        b.stack = ref.Handle();
        b.at = at;
        b.source = source ? source->GetGUID() : ObjectGuid::Empty;
        b.target = target->GetGUID();
        b.landAt = _now + Tune::kBoulderFlightMs;
        b.launchAt = _now + BoulderLaunchDelayMs(source ? source->GetExactDist2d(at.GetPositionX(),
            at.GetPositionY()) : 0.f);
        b.restless = restless;
        _boulders.push_back(b);
        ++_boulderCount;
        LogSk(restless ? "restless-boulder" : "boulder", Acore::StringFormat("source={} target={} registered={}",
            NameOf(source), target->GetName(), b.stack ? 1 : 0));
    }

    void DrainSink()
    {
        if (_sink->results.empty())
            return;
        std::vector<std::pair<uint32, std::vector<ObjectGuid>>> results;
        results.swap(_sink->results);
        for (auto const& [id, hits] : results)
            for (Boulder& b : _boulders)
                if (!b.done && b.stack.id == id)
                    ResolveBoulder(b, &hits, "registry");
    }

    void UpdateBoulders()
    {
        for (Boulder& b : _boulders)
        {
            if (!b.launched && _now >= b.launchAt)
            {
                b.launched = true;
                if (Creature* source = Find(b.source))
                    if (source->IsAlive() && source->IsInWorld())
                        source->CastSpell(b.at.GetPositionX(), b.at.GetPositionY(), b.at.GetPositionZ(),
                            SPELL_BOULDER_THROW, true);
            }
            if (!b.done && _now >= b.landAt + Tune::kResolveGraceMs)
                ResolveBoulder(b, nullptr, "script");   // rule 15: the registry refused it or never answered
        }
        _boulders.erase(std::remove_if(_boulders.begin(), _boulders.end(), [](Boulder const& b) { return b.done; }),
            _boulders.end());
    }

    void ResolveBoulder(Boulder& b, std::vector<ObjectGuid> const* hits, char const* by)
    {
        b.done = true;
        std::vector<Player*> inside;
        if (hits)
        {
            for (ObjectGuid const& g : *hits)
                if (Player* p = ObjectAccessor::GetPlayer(*me, g))
                    if (Counts(p))
                        inside.push_back(p);
        }
        else
        {
            Vec2 const center{ b.at.GetPositionX(), b.at.GetPositionY() };
            for (Player* p : HallPlayers(me->GetMap()))
                if (InCircle(center, b.at.GetPositionZ(), DungeonKit::PlaneOf(p), p->GetPositionZ(),
                    Tune::kBoulderRadiusYd))
                    inside.push_back(p);
        }
        float const pct = BoulderSharePct(uint32(inside.size()), _heroic);
        std::vector<Player*> struck = inside;
        if (struck.empty())
            if (Player* target = ObjectAccessor::GetPlayer(*me, b.target))
                if (Counts(target) && InHall(target))
                    struck.push_back(target);   // nobody came: the boulder finds its target (designer question)
        std::string detail;
        for (Player* p : struck)
        {
            Hit(me, p, SPELL_BOULDER_SHARE, pct);
            detail += Acore::StringFormat(" {}", p->GetName());
        }
        LogSk("boulder-lands", Acore::StringFormat("by={} restless={} inside={} pct={:.1f} struck={}{}", by,
            b.restless ? 1 : 0, inside.size(), pct, struck.size(), detail));
    }

    // ---- SK4 Granite Shell ------------------------------------------------------------------------------------------

    void RaiseShell(Creature* keeper, bool ward)
    {
        int32 const absorb = int32(Health::kGraniteShell(_heroic));
        keeper->CastCustomSpell(keeper, SPELL_GRANITE_SHELL, &absorb, nullptr, nullptr, true);
        if (!keeper->HasAura(SPELL_GRANITE_SHELL))
        {
            LogSk("shell-refused", Acore::StringFormat("keeper={} ward={}", keeper->GetName(), ward ? 1 : 0));
            return;
        }
        _shells.push_back({ keeper->GetGUID(), _now, ward });
        ++_shellCount;
        LogSk(ward ? "restless-ward" : "shell", Acore::StringFormat("keeper={} absorb={}", keeper->GetName(),
            absorb));
    }

    void UpdateShells()
    {
        for (auto it = _shells.begin(); it != _shells.end();)
        {
            Creature* keeper = Find(it->keeper);
            if (!keeper || !keeper->IsAlive())
            {
                it = _shells.erase(it);
                continue;
            }
            switch (ShellState(keeper->HasAura(SPELL_GRANITE_SHELL), it->raisedAt, _now))
            {
                case ShellEnd::Holding:
                    ++it;
                    continue;
                case ShellEnd::Broken:
                    ++_shellsBroken;
                    LogSk("shell-broken", Acore::StringFormat("keeper={} ward={} after={}ms", keeper->GetName(),
                        it->ward ? 1 : 0, _now - it->raisedAt));
                    break;
                case ShellEnd::Held:
                default:
                {
                    keeper->RemoveAurasDueToSpell(SPELL_GRANITE_SHELL);
                    std::vector<Player*> const everyone = HallPlayers(me->GetMap());
                    for (Player* p : everyone)
                        Hit(me, p, SPELL_SHELL_BURST, Tune::kShellBurstPct(_heroic));
                    ++_shellsHeld;
                    LogSk("shell-held", Acore::StringFormat("keeper={} ward={} struck={} pct={:.0f}",
                        keeper->GetName(), it->ward ? 1 : 0, everyone.size(), Tune::kShellBurstPct(_heroic)));
                    break;
                }
            }
            it = _shells.erase(it);
        }
    }

    void DropShells(Creature* keeper)
    {
        keeper->RemoveAurasDueToSpell(SPELL_GRANITE_SHELL);
        ObjectGuid const guid = keeper->GetGUID();
        _shells.erase(std::remove_if(_shells.begin(), _shells.end(), [guid](Shell const& s)
        {
            return s.keeper == guid;
        }), _shells.end());
    }

    // ---- SK5 the Restless Ring (heroic) -----------------------------------------------------------------------------

    void UpdateRing()
    {
        for (uint32 i = 0; i < kKeeperCount; ++i)
        {
            if (!_ring.on[i] || _now < _ring.at[i])
                continue;
            _ring.at[i] = NextDue(_ring.at[i], Tune::kRestlessEveryMs, _now);
            CastRestless(i);
        }
    }

    // A pedestal's caster: its sleeper, or a dead Keeper's echo stalker.
    Creature* PedestalSource(uint32 index)
    {
        if (!(_deadMask & (1u << index)))
            if (Creature* keeper = KeeperAt(me, index))
                if (keeper->IsAlive())
                    return keeper;
        if (_echo[index].IsEmpty())
            SummonEcho(index);
        return Find(_echo[index]);
    }

    void CastRestless(uint32 index)
    {
        Power const power = PowerOf(index);
        Point3 const& spot = kKeeperSpots[index];
        Position const at(spot.x, spot.y, spot.z, spot.o);
        Creature* source = PedestalSource(index);
        bool const echo = (_deadMask & (1u << index)) != 0;
        ++_restless;
        switch (power)
        {
            case Power::Trample:
            {
                float const pct = Tune::kTramplePct(_heroic);
                MechanicHandle const h = RegisterTrample(source, BossMechanics::Anchor(at), pct, TAG_RESTLESS_TRAMPLE);
                if (source)
                    _looks.push_back({ _now + Tune::kTrampleCastMs, source->GetGUID(), SPELL_TRAMPLE_LOOK, h.id });
                break;
            }
            case Power::FaultLine:
            {
                Player* target = RandomOf(HallPlayers(me->GetMap()));
                if (!target)
                    break;
                float const pct = Tune::kFaultPct(_heroic);
                MechanicHandle const h = RegisterFaultLine(source, at, target, pct, TAG_RESTLESS_FAULT_LINE);
                if (source)
                    _looks.push_back({ _now + Tune::kFaultCastMs, source->GetGUID(), SPELL_FAULT_LINE_LOOK, h.id });
                break;
            }
            case Power::Boulder:
            {
                if (Player* target = RandomOf(HallPlayers(me->GetMap())))
                    ThrowBoulder(source, target, true);
                break;
            }
            case Power::Shell:
            default:
            {
                Creature* awake = Keeper(_awake);
                boss_stone_keeper_rework* ai = KeeperAI(awake);
                if (awake && awake->IsAlive() && ai && ai->IsAwake() && !awake->HasAura(SPELL_GRANITE_SHELL))
                    RaiseShell(awake, true);
                else
                    LogSk("restless-ward-skipped", Acore::StringFormat("awake={} shell={}", NameOf(awake),
                        awake && awake->HasAura(SPELL_GRANITE_SHELL) ? 1 : 0));
                break;
            }
        }
        LogSk("restless", Acore::StringFormat("pedestal={} power={} source={}", KeeperName(index), PowerName(power),
            echo ? "echo" : "sleeper"));
    }

    // ---- the watch, the end, the cleanup ----------------------------------------------------------------------------

    // Every second: nobody alive in the hall for 10 s resets the trial; the awake Keeper's cores are reasserted (rule
    // 25); a lost awake Keeper resets it. False when it reset.
    bool Watch(uint32 step)
    {
        if (HallPlayers(me->GetMap()).empty())
        {
            _nobodyMs += step;
            if (_nobodyMs >= Tune::kNobodyResetMs)
            {
                ResetTrial("nobody");
                return false;
            }
        }
        else
            _nobodyMs = 0;
        if (_awake >= 0)
        {
            Creature* keeper = Keeper(_awake);
            if (!keeper)
            {
                ResetTrial("lost-keeper");
                return false;
            }
            if (!keeper->IsAlive())
            {
                OnKeeperDied(keeper, nullptr);  // a death its AI never reported
                return _running;
            }
            if (boss_stone_keeper_rework* ai = KeeperAI(keeper))
                if (ai->IsAwake())
                    ai->SetCores(_cores, _heroic);
        }
        return true;
    }

    void Finish(Creature* last)
    {
        if (boss_stone_keeper_rework* ai = KeeperAI(last))
            ai->Talk(EMOTE_LAST_KEEPER);
        LogSk("trial-done", Acore::StringFormat("at={}ms wakes={} tramples={} faults={} boulders={} shells={} "
            "broken={} held={} restless={} heroic={}", _now, _wakes, _tramples, _faults, _boulderCount, _shellCount,
            _shellsBroken, _shellsHeld, _restless, _heroic ? 1 : 0));
        Cleanup("done");
        _running = false;
        // Last: slot 8 DONE, the credit, the door and the chest; the instance removes this controller.
        if (InstanceScript* instance = UldamanInstance(me))
            instance->SetData(DATA_TRIAL_STATE, TRIAL_DONE);
    }

    // RB-1: everything the trial put out, in one place (reset, end, and the controller's own removal by the instance).
    void Cleanup(char const* why)
    {
        CancelBar(why);
        for (Boulder const& b : _boulders)
            if (!b.done && b.stack)
                Mechanic::Cancel(me, b.stack);
        _boulders.clear();
        _looks.clear();
        _sink->results.clear();
        if (_core.active && _core.burst)
            Mechanic::Cancel(me, _core.burst);
        if (Creature* stalker = Find(_core.stalker))
            stalker->DespawnOrUnsummon();
        _core = Core();
        for (Shell const& s : _shells)
            if (Creature* keeper = Find(s.keeper))
                keeper->RemoveAurasDueToSpell(SPELL_GRANITE_SHELL);
        _shells.clear();
        for (ObjectGuid& echo : _echo)
        {
            if (Creature* stalker = Find(echo))
                stalker->DespawnOrUnsummon();
            echo.Clear();
        }
        _awake = -1;
        _powers = 0;
        _forced.reset();
        _ring = RingClocks();
        Mechanic::EndEncounter(me);
    }

    BossMechanics::SpotBounds _bounds;
    std::shared_ptr<StackSink> _sink;
    Bar _bar;
    std::vector<Look> _looks;
    std::vector<Boulder> _boulders;
    std::vector<Shell> _shells;
    Core _core;
    RingClocks _ring;
    std::array<ObjectGuid, kKeeperCount> _echo{};
    std::array<uint32, kPowerCount> _due{};
    std::optional<Power> _forced;
    uint32 _now = 0;
    uint32 _watchMs = 0;
    uint32 _nobodyMs = 0;
    uint32 _deaths = 0;
    uint32 _cores = 0;
    int32 _awake = -1;
    uint8 _deadMask = 0;
    uint8 _powers = 0;
    char const* _pendingReset = nullptr;
    bool _running = false;
    bool _heroic = false;
    bool _resetting = false;
    uint32 _wakes = 0;
    uint32 _tramples = 0;
    uint32 _faults = 0;
    uint32 _boulderCount = 0;
    uint32 _shellCount = 0;
    uint32 _shellsBroken = 0;
    uint32 _shellsHeld = 0;
    uint32 _restless = 0;
};

namespace
{
    npc_uldaman_trial_controller* TrialAI(Creature* controller)
    {
        return (controller && controller->IsAIEnabled) ? dynamic_cast<npc_uldaman_trial_controller*>(controller->AI())
            : nullptr;
    }
}

// The Keepers' pedestal stalker 301251: an invisible, passive helper the controller summons as a corpse's Core Burst
// caster and (heroic) a dead Keeper's echo. Its own dead-man switch: gone with its summoner (RB-1).
struct npc_uldaman_keeper_pedestal : public ScriptedAI
{
    explicit npc_uldaman_keeper_pedestal(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetCombatMovement(false);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void IsSummonedBy(WorldObject* summoner) override
    {
        _summoner = summoner ? summoner->GetGUID() : ObjectGuid::Empty;
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 diff) override
    {
        _pollMs += diff;
        if (_pollMs < Tune::kWatchMs)
            return;
        _pollMs = 0;
        Creature* summoner = _summoner.IsEmpty() ? nullptr : me->GetMap()->GetCreature(_summoner);
        if (!summoner || !summoner->IsAlive())
            me->DespawnOrUnsummon();
    }

private:
    ObjectGuid _summoner;
    uint32 _pollMs = 0;
};

// ---- the Keeper's calls into the trial (after the controller's definition) ------------------------------------------

void boss_stone_keeper_rework::OnAltar()
{
    InstanceScript* instance = UldamanInstance(me);
    uint32 const trial = instance ? instance->GetData(DATA_TRIAL_STATE) : uint32(TRIAL_DONE);
    if (!instance || trial != TRIAL_DORMANT || _awake || !me->IsAlive())
    {
        LogSk("altar-ignored", Acore::StringFormat("keeper={} trial={} awake={}", me->GetName(),
            trial < kTrialNames.size() ? kTrialNames[trial] : "-", _awake ? 1 : 0));
        return;
    }
    instance->SetData(DATA_TRIAL_STATE, TRIAL_RUNNING);     // the instance summons the controller at the altar
    npc_uldaman_trial_controller* trialAI = TrialAI(ControllerOf(me));
    if (!trialAI)
    {
        LogSk("altar-no-controller", Acore::StringFormat("keeper={} (controller {} missing)", me->GetName(),
            uint32(NPC_TRIAL_CONTROLLER)));
        instance->SetData(DATA_TRIAL_STATE, TRIAL_DORMANT);
        return;
    }
    trialAI->Begin(me);
}

bool boss_stone_keeper_rework::TrialHolds() const
{
    InstanceScript* instance = UldamanInstance(me);
    if (!instance || instance->GetData(DATA_TRIAL_STATE) != TRIAL_RUNNING)
        return false;
    npc_uldaman_trial_controller* trialAI = TrialAI(ControllerOf(me));
    return trialAI && trialAI->IsAwakeKeeper(me);
}

void boss_stone_keeper_rework::EnterEvadeMode(EvadeReason why)
{
    bool const wasAwake = _awake;
    _awake = false;     // first: the controller's reset must not evade this Keeper again
    _arena.Reset();
    if (wasAwake)
        if (npc_uldaman_trial_controller* trialAI = TrialAI(ControllerOf(me)))
            trialAI->OnKeeperEvaded(me, why);
    ScriptedAI::EnterEvadeMode(why);    // walks home; Reset turns it back to stone
}

void boss_stone_keeper_rework::JustDied(Unit* killer)
{
    _arena.Reset();
    _awake = false;
    me->RemoveAurasDueToSpell(SPELL_GRANITE_SHELL);
    if (npc_uldaman_trial_controller* trialAI = TrialAI(ControllerOf(me)))
        trialAI->OnKeeperDied(me, killer);
    else
        LogSk("death-no-trial", Acore::StringFormat("keeper={} killer={}", me->GetName(), NameOf(killer)));
}

void boss_stone_keeper_rework::OnSpellFailed(SpellInfo const* spell)
{
    if (!spell || (spell->Id != SPELL_TRAMPLE_BAR && spell->Id != SPELL_FAULT_LINE_BAR))
        return;
    if (npc_uldaman_trial_controller* trialAI = TrialAI(ControllerOf(me)))
        trialAI->OnBarFailed(me, spell->Id);
}

// ---- `.dbtest uldaman keepers` --------------------------------------------------------------------------------------

namespace
{
    npc_uldaman_trial_controller* GmTrial(ChatHandler* handler)
    {
        if (!UldamanTest::GmInstance(handler))
            return nullptr;
        npc_uldaman_trial_controller* trialAI = TrialAI(ControllerOf(handler->GetPlayer()));
        if (!trialAI || !trialAI->Running())
        {
            handler->SendErrorMessage("No Keepers' trial is running: use the altar or `.dbtest uldaman keepers wake`.");
            return nullptr;
        }
        return trialAI;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return UldamanTest::ShowBossInfo(handler, NPC_STONE_KEEPER, BOSS_STONE_KEEPERS);
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = UldamanTest::GmInstance(handler);
        if (!instance)
            return false;
        Player* gm = handler->GetPlayer();
        uint32 const trial = instance->GetData(DATA_TRIAL_STATE);
        handler->PSendSysMessage("keepers: trial {} slot 8 {}", trial < kTrialNames.size() ? kTrialNames[trial] : "-",
            SlotState(instance, BOSS_STONE_KEEPERS));
        for (uint32 i = 0; i < kKeeperCount; ++i)
        {
            Creature* keeper = KeeperAt(gm, i);
            boss_stone_keeper_rework* ai = KeeperAI(keeper);
            handler->PSendSysMessage("  {} {} ({}): {} {} {} health {}", KeeperName(i), kKeeperSpawns[i],
                PowerName(PowerOf(i)), !keeper ? "absent" : keeper->IsAlive() ? "alive" : "dead",
                keeper && keeper->HasAura(SPELL_DORMANT) ? "stone" : "-", ai && ai->IsAwake() ? "awake" : "-",
                keeper ? keeper->GetHealth() : 0);
        }
        if (npc_uldaman_trial_controller* trialAI = TrialAI(ControllerOf(gm)))
            handler->PSendSysMessage("controller: {}", trialAI->DescribeState());
        else
            handler->PSendSysMessage("controller: none");
        return true;
    }

    // The altar's call on the selected Keeper (or the nearest alive one).
    bool HandleWake(ChatHandler* handler)
    {
        Creature* keeper = UldamanTest::FindBoss(handler, NPC_STONE_KEEPER);
        if (!keeper || !keeper->IsAIEnabled)
            return false;
        keeper->AI()->SetData(kAltarDataId, kAltarDataValue);
        handler->PSendSysMessage("keepers wake: the altar's call sent to {} ({}).", keeper->GetName(),
            keeper->GetSpawnId());
        return true;
    }

    bool Force(ChatHandler* handler, Power power)
    {
        npc_uldaman_trial_controller* trialAI = GmTrial(handler);
        if (!trialAI)
            return false;
        if (!trialAI->ForcePower(power))
        {
            handler->SendErrorMessage("No Keeper is awake (a core is in flight?).");
            return false;
        }
        handler->PSendSysMessage("keepers {}: due now. {}", PowerName(power), trialAI->DescribeState());
        return true;
    }

    bool HandleTrample(ChatHandler* handler) { return Force(handler, Power::Trample); }
    bool HandleFault(ChatHandler* handler) { return Force(handler, Power::FaultLine); }
    bool HandleBoulder(ChatHandler* handler) { return Force(handler, Power::Boulder); }
    bool HandleShell(ChatHandler* handler) { return Force(handler, Power::Shell); }

    bool HandleRestless(ChatHandler* handler)
    {
        npc_uldaman_trial_controller* trialAI = GmTrial(handler);
        if (!trialAI)
            return false;
        handler->PSendSysMessage("keepers restless: {} pedestals cast.", trialAI->ForceRestless());
        return true;
    }

    bool HandleReset(ChatHandler* handler)
    {
        npc_uldaman_trial_controller* trialAI = GmTrial(handler);
        if (!trialAI)
            return false;
        trialAI->ResetTrial("gm");
        handler->PSendSysMessage("keepers: the trial is reset (the Keepers return to stone, the dead respawn).");
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,     SEC_GAMEMASTER, Console::No },
            { "state",    HandleState,    SEC_GAMEMASTER, Console::No },
            { "wake",     HandleWake,     SEC_GAMEMASTER, Console::No },
            { "trample",  HandleTrample,  SEC_GAMEMASTER, Console::No },
            { "fault",    HandleFault,    SEC_GAMEMASTER, Console::No },
            { "boulder",  HandleBoulder,  SEC_GAMEMASTER, Console::No },
            { "shell",    HandleShell,    SEC_GAMEMASTER, Console::No },
            { "restless", HandleRestless, SEC_GAMEMASTER, Console::No },
            { "reset",    HandleReset,    SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_stone_keepers_rework()
{
    if (kBound)
        RegisterDungeonReworkCreatureAI(boss_stone_keeper_rework, UldamanRework::kInstanceScriptName);
    if (kBound)
        RegisterDungeonReworkCreatureAI(npc_uldaman_trial_controller, UldamanRework::kInstanceScriptName);
    if (kBound)
        RegisterDungeonReworkCreatureAI(npc_uldaman_keeper_pedestal, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("keepers", TestCommands());
}
