/*
 * mod-dungeon-bosses, Stormwind Stockade D1: Targorr the Dread (1696), "Death Row". Build spec
 * docs/dungeons/stormwind-stockade-rework.md "Targorr the Dread" (TG1-TG6, SP 287-510); handoff section 3.5 D1
 * digest, 3.6, 3.8 (his room), section 10. Bound by apps/dbc-tools source/npcs/stormwind_stockade/targorr.py (SmartAI
 * off: the S0 rev drops SmartAI 1696 rows 0-2, which this script replaces: Dual Wield 674 out of combat, Enrage 8599
 * and the stock emote at 30%). Thrash 3417 stays on his creature_template_addon (section 7 #30 a). Pure rules:
 * TargorrLogic.h; the Execution is the shared hostage trick (HostageTrickExecution.cpp, HostageTricks.h).
 *
 *   TG1 Executioner's Chop at 8 s, then every 12 s (8 s after TG5): he turns to a random player (the tank included;
 *       not the last Chop's target while anyone else stands), a 2 s bar and emote line 1; a registry lane 5 x 20 from
 *       him through that player's spot at the bar's start, clipped to the room: 40% (heroic 60%) and Weakened. Held
 *       while an Execution runs, then no sooner than 4 s after it (rule 42).
 *   TG2 Headsman's Guard, raised as each Execution's channel starts: absorbs a flat 740 (user ruling 2026-12-06;
 *       heroic 2% of his max health plus 0.5% per earlier Execution, no cap) and makes the channel unkickable while it
 *       holds (emote line 3). Heroic: the break pulses 15% to every player.
 *   TG3 Execution at 15 s, then every 25 s (heroic 20 s): yell line 2, he runs to the next chained guard (left to
 *       right; normal each guard once, at most three, none after TG5; heroic a saved guard goes back in the row) and
 *       channels 5 s. A kick after the break staggers him 3 s and the guard lives (the guard's line 11). Completion
 *       kills the guard ("Next!") and gives him Blood on the Axe (+15% damage a stack; cap 3, heroic none). Heroic,
 *       no chained guard left: a random player (the tank included) is dragged to the block (emote line 6, a 2 s stun)
 *       and the same shield and channel follow; completion kills that player.
 *   TG4 heroic: inside each channel three chained Chops 1.5 s apart at random players (60%, Weakened).
 *   TG5 at 30%: Enrage 8599 and the stock emote; every guard still alive breaks free (faction 495, his threat on them
 *       dropped every tick) and hits him 45 (heroic 625) a second; the guard's line 10. A guard's Execution running
 *       then is stopped (he is free).
 *   TG6 his stock melee (dual wield, Thrash).
 *
 * Boss data: the interrupt list (the Execution, priority 3) and HoldEntry::Interrupts while Headsman's Guard holds.
 * The shield's AuraScript (spell_stockade_headsmans_guard, bound by targorr.py) drops the kick immunity with the aura.
 * Every firing logs one INFO line "stockade-build targorr <mechanic> ... hp=<pct> t=<s>"; `.dbtest stockade targorr
 * info|state|chop|execution|frenzy` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was three SmartAI rows).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureTextMgr.h"
#include "DungeonKit.h"
#include "DungeonKitGuards.h"
#include "HostageTrickExecution.h"
#include "HostageTricks.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StockadeKit.h"
#include "StockadeRework.h"
#include "StockadeTestCommand.h"
#include "StringFormat.h"
#include "TargorrLogic.h"
#include "ThreatManager.h"
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace StockadeRework;
using namespace StockadeTargorr;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "targorr";
    uint8 constexpr kKickPriority = 3;          // the one kick of the fight (the bots' interrupt list)
    uint32 constexpr kDualWieldCheckMs = 1000;  // stock row 0: out of combat, every second

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }
}

struct boss_targorr_rework : public BossAI
{
    explicit boss_targorr_rework(Creature* creature)
        : BossAI(creature, BOSS_TARGORR), _arena(TargorrArena(), LeashOptions(kKey))
    {
        _execution = HostageTricks::MakeExecution(me, ExecutionSpecFor(0));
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
        DualWield();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_TARGORR;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _arena.Engage(me);

        DungeonKit::GuardRosterSpec guards;
        guards.hitPerSec = kFreedGuardDps(_heroic);
        guards.duelRing = false;
        _guards.Configure(guards);
        _guards.ShieldFrom(me->GetGUID());

        _chopDue = Tune::kChopFirstMs;
        _executionDue = Tune::kExecutionFirstMs;
        Mechanic::NoteNextCastIn(me, SPELL_EXECUTION, Ms(Tune::kExecutionFirstMs));
        Talk(YELL_AGGRO);
        OnBossPull(me, kKey);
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
        Log("death", Acore::StringFormat("chops={} executions={} saved={} lost={} blood={} frenzy={} killer={}",
            _chops, _executions, _saved, _lost, _blood, _frenzied ? 1 : 0, killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    // The Execution's channel was interrupted (the engine's hook): the trick acts on it at its next Update.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (spell && spell->Id == SPELL_EXECUTION && _execution)
            _execution->OnInterrupted();
    }

    void UpdateAI(uint32 diff) override
    {
        StockadeRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!me->IsEngaged())
        {
            _dualWieldMs += diff;
            if (_dualWieldMs >= kDualWieldCheckMs)
            {
                _dualWieldMs = 0;
                DualWield();
            }
        }
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading

        _execution->Update(diff);
        _guards.Update(me, diff);
        WatchExecution();
        UpdateFrenzy();
        UpdateGrip();
        Reassert(diff);
        UpdateBeats();
        if (ExecutionBusy() || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The beats (one bar at a time; a due beat stays due; the Execution first)
    // ----------------------------------------------------------------------------------------------------------------

    bool ExecutionBusy() const
    {
        return _execution->Running() || _grip.pending;
    }

    void UpdateBeats()
    {
        if (ExecutionBusy() || me->HasUnitState(UNIT_STATE_CASTING) || me->HasUnitState(UNIT_STATE_STUNNED))
            return;
        if (_clockMs >= _executionDue && ExecutionAllowed(_heroic, _frenzied, _executions))
        {
            uint32 const every = Tune::kExecutionEveryMs(_heroic);
            if (StartExecution(nullptr))
            {
                _executionDue = NextDue(_executionDue, every, _clockMs);
                Mechanic::NoteNextCastIn(me, SPELL_EXECUTION, Ms(_executionDue - _clockMs));
            }
            else
                _executionDue = _clockMs + Tune::kRetryMs;
            return;
        }
        if (_clockMs >= _chopDue)
        {
            if (StartChop(nullptr))
                _chopDue = NextDue(_chopDue, ChopEveryMs(_frenzied), _clockMs);
            else
                _chopDue = _clockMs + Tune::kRetryMs;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TG1 Executioner's Chop
    // ----------------------------------------------------------------------------------------------------------------

    bool StartChop(Player* forced)
    {
        Player* target = forced;
        if (!target)
            target = PickFight(_lastChopTarget);
        if (!target)
            return false;
        me->StopMoving();
        me->SetFacingToObject(target);
        SpellCastResult const result = me->CastSpell(me, SPELL_CHOP_CAST, false);
        if (result != SPELL_CAST_OK)
        {
            Log("chop-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;   // rule 15: tried again in 1 s, no lane drawn
        }
        Talk(EMOTE_CHOP, target);
        MechanicHandle const lane = ChopLane(target, kTagChop, Tune::kChopCastMs);
        _lastChopTarget = target->GetGUID();
        ++_chops;
        Log("chop", Acore::StringFormat("target={} tank={} pct={:.0f} lane={}", target->GetName(),
            target == me->GetVictim() ? 1 : 0, Tune::kChopPct(_heroic), lane ? 1 : 0));
        return true;
    }

    // The 5 x 20 lane from him through `target`'s spot now, fixed at registration, clipped to the room.
    MechanicHandle ChopLane(Unit* target, uint32 tag, uint32 warnMs)
    {
        DungeonKit::Vec2 const from = DungeonKit::PlaneOf(me);
        DungeonKit::LinePath const path = ChopPath(from, DungeonKit::PlaneOf(target), me->GetOrientation(),
            me->GetPositionZ());
        if (path.length <= 0.f)
            return MechanicHandle();
        Position const start(from.x, from.y, me->GetPositionZ(), path.facing);
        float const pct = Tune::kChopPct(_heroic);
        MechanicRef ref = Mechanic::Line(me, start, path.facing, path.length, Tune::kChopWidthYd, Ms(warnMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_CHOP_HIT).Weakened().Tag(tag)
            .Within(TargorrFloorBounds());
        MechanicHandle const handle = ref.Handle();
        Track(handle);
        return handle;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TG2-TG3 Execution (the shared trick), TG4 the chained Chops, the heroic shatter
    // ----------------------------------------------------------------------------------------------------------------

    HostageTricks::ExecutionSpec ExecutionSpecFor(uint32 earlier) const
    {
        HostageTricks::ExecutionSpec spec;
        spec.bossKey = kKey;
        spec.within = TargorrFloorBounds();
        ShieldSize const shield = ShieldPct(_heroic, earlier);
        spec.shieldAbsorb = _heroic ? 0 : Tune::kShieldFlatNormal;     // normal: the flat 740 (ruling 2026-12-06)
        spec.shieldPctOfOwnerHealth = shield.pct;
        spec.interruptImmuneWhileShielded = true;
        spec.channelMs = Tune::kChannelMs;
        spec.staggerMs = Tune::kStaggerMs;
        spec.runToVictim = true;
        spec.killText = YELL_NEXT;      // the start lines are his (guard or player), said before Start
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        spec.onEnd = [map, guid](ObjectGuid victim, HostageTricks::Outcome outcome)
        {
            if (boss_targorr_rework* ai = From(map, guid))
                ai->OnExecutionEnd(victim, outcome);
        };
        return spec;
    }

    // The 3-bit mask of his guards alive, kneeling in chains and not lost.
    uint32 ChainedGuards(std::array<Creature*, kGuardsPerTrio>& guards) const
    {
        guards = TrioGuards(instance, TRIO_TARGORR);
        uint32 const live = instance ? instance->GetData(uint32(DATA_LIVE_TRIO_BASE) + uint32(TRIO_TARGORR)) : 0;
        uint32 chained = 0;
        for (uint32 g = 0; g < kGuardsPerTrio; ++g)
            if (guards[g] && guards[g]->IsAlive() && guards[g]->HasAura(SPELL_SHACKLED) && (live & (1u << g))
                && !_guards.IsGuard(guards[g]->GetGUID()))
                chained |= 1u << g;
        return chained;
    }

    // `forced`: the `.dbtest` player (heroic's player branch on any difficulty); else the next chained guard, and on
    // heroic with none chained a random player.
    bool StartExecution(Player* forced)
    {
        if (_execution->Running() || _grip.pending)
            return false;
        uint32 const earlier = _executions;
        std::array<Creature*, kGuardsPerTrio> guards{};
        uint32 const chained = ChainedGuards(guards);
        std::optional<uint32> const guard = forced ? std::nullopt : NextGuard(_heroic, chained, _tried, _lastGuard);
        if (guard)
        {
            Creature* victim = guards[*guard];
            _execution = HostageTricks::MakeExecution(me, ExecutionSpecFor(earlier));
            Talk(YELL_EXECUTION, victim);
            if (!_execution->Start(victim))
            {
                Log("execution-refused", Acore::StringFormat("guard={}", *guard));
                return false;
            }
            _tried |= 1u << *guard;
            _lastGuard = guard;
            ++_executions;
            LogShield(earlier, "guard", Acore::StringFormat("guard={}", *guard));
            return true;
        }
        if (!_heroic && !forced)
            return false;       // normal: nobody left in chains (the Executions are over)
        Player* player = forced ? forced : PickFight(_lastVictim);
        if (!player)
            return false;
        // TG3 heroic: dragged to the block (rule 44: kTargorrBlock is inside his room, host test), stunned 2 s; the run
        // and the channel start once the jump has landed.
        Talk(EMOTE_BLOCK, player);
        me->CastSpell(player, SPELL_DRAGGED_STUN, true);
        Position const block(kTargorrBlock.x, kTargorrBlock.y, kTargorrBlock.z, kTargorrBlock.o);
        DungeonKit::JumpTo(player, block, Tune::kGripSpeedXY, Tune::kGripMinSpeedZ, SPELL_DRAGGED_GRIP, me);
        _grip.pending = true;
        _grip.player = player->GetGUID();
        _grip.atMs = _clockMs + Tune::kGripLandMs;
        _grip.earlier = earlier;
        _lastVictim = player->GetGUID();
        ++_executions;
        LogShield(earlier, "player", Acore::StringFormat("player={} tank={}", player->GetName(),
            player == me->GetVictim() ? 1 : 0));
        return true;
    }

    void UpdateGrip()
    {
        if (!_grip.pending || _clockMs < _grip.atMs)
            return;
        Grip const grip = _grip;
        _grip = Grip();
        Player* player = ObjectAccessor::GetPlayer(*me, grip.player);
        if (!CountsAsPlayer(player) || !player->IsInMap(me))
        {
            Log("execution-grip-gone", "");
            return;
        }
        _execution = HostageTricks::MakeExecution(me, ExecutionSpecFor(grip.earlier));
        if (!_execution->Start(player))
            Log("execution-refused", Acore::StringFormat("player={}", player->GetName()));
    }

    void LogShield(uint32 earlier, char const* kind, std::string const& who)
    {
        ShieldSize const shield = ShieldPct(_heroic, earlier);
        Log("execution", Acore::StringFormat("n={} on={} {} shield={:.1f}% absorb={}", earlier + 1, kind, who,
            shield.pct, ShieldFor(_heroic, earlier, me->GetMaxHealth())));
        if (shield.ceilingHit)
            Log("shield-ceiling", Acore::StringFormat("n={} pct={:.0f} (rule 48: technical ceiling)", earlier + 1,
                shield.pct));
    }

    // The trick's end of a round (called from inside the trick: never replace `_execution` here).
    void OnExecutionEnd(ObjectGuid victim, HostageTricks::Outcome outcome)
    {
        Creature* guard = victim.IsCreature() ? me->GetMap()->GetCreature(victim) : nullptr;
        switch (outcome)
        {
            case HostageTricks::Outcome::Saved:
                ++_saved;
                if (guard && guard->IsAlive())
                    sCreatureTextMgr->SendChat(guard, GUARD_SAY_SAVED);
                break;
            case HostageTricks::Outcome::VictimDied:
            {
                ++_lost;
                if (guard)
                    ReportHostageLost(instance, HostageBitOf(instance, guard));
                BloodStep const step = BloodAfter(_blood, _heroic);
                _blood = step.stacks;
                SetBlood();
                if (step.ceilingHit)
                    Log("blood-ceiling", Acore::StringFormat("stacks={} (rule 48: the client's counter)", _blood));
                break;
            }
            default:
                break;
        }
        Log("execution-end", Acore::StringFormat("outcome={} victim={} blood={} saved={} lost={}",
            HostageTricks::OutcomeName(outcome), victim.ToString(), _blood, _saved, _lost));
    }

    // The shield's edges (emote at the raise; heroic: the shatter at the break), TG4's lanes inside the channel, the
    // Chop's restart offset after a round (rule 42).
    void WatchExecution()
    {
        bool const running = _execution->Running();
        bool const shieldUp = running && _execution->ShieldUp();
        if (shieldUp && !_wasShieldUp)
            Talk(EMOTE_SHIELD);
        if (!shieldUp && _wasShieldUp && running && _heroic)
            Shatter();
        _wasShieldUp = shieldUp;

        bool const channel = running && me->FindCurrentSpellBySpellId(SPELL_EXECUTION) != nullptr;
        if (_heroic && channel && !_chain.on && !_chain.done)
        {
            _chain = Chain();
            _chain.on = true;
            _chain.startMs = _clockMs;
        }
        if (_chain.on)
        {
            while (channel && _chain.index < Tune::kChainChops
                && _clockMs >= ChainChopRegisterMs(_chain.startMs, _chain.index))
            {
                ChainChop();
                ++_chain.index;
            }
            if (!channel || _chain.index >= Tune::kChainChops)
            {
                _chain.on = false;
                _chain.done = true;     // one chain per round
            }
        }
        if (_wasRunning && !running)
        {
            _chopDue = ChopDueAfterExecution(_chopDue, _clockMs);
            _chain = Chain();
        }
        _wasRunning = running;
    }

    void ChainChop()
    {
        GuidSet taken = _chain.targets;
        Player* target = PickFight(ObjectGuid::Empty, &taken);
        if (!target)
            return;
        _chain.targets.insert(target->GetGUID());
        MechanicHandle const lane = ChopLane(target, kTagChopChain, Tune::kChainStepMs);
        Log("chop-chain", Acore::StringFormat("n={} target={} tank={} lane={}", _chain.index + 1, target->GetName(),
            target == me->GetVictim() ? 1 : 0, lane ? 1 : 0));
    }

    // TG2 heroic: the shield breaks, 15% to every player (unavoidable, no Weakened).
    void Shatter()
    {
        me->CastSpell(me, SPELL_SHATTER_LOOK, true);
        std::vector<Player*> const players = FightPlayers();
        for (Player* player : players)
            me->CastSpell(player, SPELL_SHATTER, true);
        Log("shatter", Acore::StringFormat("hit={} pct={:.0f}", players.size(), Tune::kShatterPct));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TG5 Frenzy
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateFrenzy()
    {
        if (!FrenzyDue(_frenzied, me->GetHealthPct()))
            return;
        Frenzy();
    }

    void Frenzy()
    {
        _frenzied = true;
        // A guard's round stops: he breaks free (a player's round on heroic goes on).
        if (_execution->Running())
        {
            ObjectGuid const victim = _execution->Victim();
            if (victim.IsCreature())
                _execution->Stop("frenzy");
        }
        me->CastSpell(me, SPELL_ENRAGE, true);
        Talk(EMOTE_FRENZY);
        uint32 freed = 0;
        for (Creature* guard : LivingTrioGuards(instance, TRIO_TARGORR))
        {
            ReleaseShackles(guard);
            if (!_guards.Track(guard, TRIO_TARGORR, DungeonKit::GuardState::Free))
                continue;
            if (!freed)
                sCreatureTextMgr->SendChat(guard, GUARD_YELL_FREE);
            ++freed;
        }
        _chopDue = std::min<uint64>(_chopDue, _clockMs + Tune::kChopFrenzyEveryMs);
        Log("frenzy", Acore::StringFormat("freed={} dps-each={}", freed, kFreedGuardDps(_heroic)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Blood on the Axe (rule 25: the stacks reasserted every second)
    // ----------------------------------------------------------------------------------------------------------------

    void SetBlood()
    {
        uint32 const have = DungeonKit::Stacks(me, SPELL_BLOOD_ON_THE_AXE, me->GetGUID());
        if (have == _blood)
            return;
        DungeonKit::AddStacks(me, SPELL_BLOOD_ON_THE_AXE, int32(_blood) - int32(have), me,
            Tune::kBloodTechnicalCeiling);
    }

    void Reassert(uint32 diff)
    {
        _reassertMs += diff;
        if (_reassertMs < Tune::kReassertMs)
            return;
        _reassertMs = 0;
        SetBlood();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data (SP "Bots"): the Execution on the interrupt list, the kick held while Headsman's Guard holds
    // ----------------------------------------------------------------------------------------------------------------

    void Describe()
    {
        BossMechanics::Descriptor d;
        d.interrupts.emplace_back(NPC_TARGORR, SPELL_EXECUTION, kKickPriority, Ms(Tune::kExecutionEveryMs(_heroic)));
        d.holds.push_back(BossMechanics::HoldEntry::Interrupts(NPC_TARGORR, SPELL_HEADSMANS_GUARD));
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest stockade targorr` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Chop,
        Execution,
        Frenzy,
    };

    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!me->IsEngaged())
            return "Targorr must be in combat (the picks read his threat list).";
        Player* forced = CountsAsPlayer(who) ? who : nullptr;
        switch (mechanic)
        {
            case TestMechanic::Chop:
                if (ExecutionBusy() || me->HasUnitState(UNIT_STATE_CASTING))
                    return "He is casting or executing already.";
                if (!StartChop(forced))
                    return "No Chop (nobody to aim at, or the bar was refused).";
                break;
            case TestMechanic::Execution:
                if (ExecutionBusy() || me->HasUnitState(UNIT_STATE_CASTING))
                    return "He is casting or executing already.";
                // The selected player: the heroic block on any difficulty; no selection: the next chained guard.
                if (!StartExecution(forced && forced != me->GetVictim() ? forced : nullptr))
                    return "No Execution (no chained guard on normal, or nobody to drag).";
                break;
            case TestMechanic::Frenzy:
                if (_frenzied)
                    return "He is in a frenzy already.";
                Frenzy();
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} chops={} executions={} saved={} lost={} blood={} "
            "frenzy={} tried={} next-chop={}s next-execution={}s freed={} | {}", _clockMs / 1000, _heroic ? 1 : 0,
            me->GetHealthPct(), _chops, _executions, _saved, _lost, _blood, _frenzied ? 1 : 0, _tried,
            _chopDue > _clockMs ? (_chopDue - _clockMs) / 1000 : 0,
            _executionDue > _clockMs ? (_executionDue - _clockMs) / 1000 : 0,
            _guards.Count(TRIO_TARGORR, DungeonKit::GuardState::Free), _execution->Describe());
    }

private:
    struct Grip
    {
        bool pending = false;
        ObjectGuid player;
        uint64 atMs = 0;
        uint32 earlier = 0;
    };

    struct Chain
    {
        bool on = false;
        bool done = false;
        uint64 startMs = 0;
        uint32 index = 0;
        GuidSet targets;
    };

    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    void DualWield()
    {
        if (me->IsAlive() && !me->HasAura(SPELL_DUAL_WIELD))
            me->CastSpell(me, SPELL_DUAL_WIELD, true);
    }

    // The players on his threat list the fight acts on.
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(me))
                out.push_back(player);
        }
        return out;
    }

    // A random player of the fight, the tank included; rule 46: not `avoid` (the last one marked) nor anyone in
    // `taken` while anyone else qualifies.
    Player* PickFight(ObjectGuid avoid, GuidSet const* taken = nullptr) const
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        if (avoid)
            rule.exclude.push_back(avoid.GetRawValue());
        if (taken)
            DungeonKit::ExcludeGuids(rule, *taken);
        Creature* self = me;
        if (Player* player = DungeonKit::PickPlayer(self, rule))
            return player;
        DungeonKit::PickRule anyone;
        anyone.nonTank = false;
        return DungeonKit::PickPlayer(self, anyone);
    }

    static boss_targorr_rework* From(Map* map, ObjectGuid guid)
    {
        if (!map)
            return nullptr;
        Creature* boss = map->GetCreature(guid);
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_targorr_rework*>(boss->AI());
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        _live.push_back(handle);
        if (_live.size() > 64)      // the oldest lanes resolved long ago
            _live.erase(_live.begin(), _live.begin() + 32);
    }

    // RB-1: every aura, shape, unit hold, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        _execution->Clear();
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        _guards.Clear(me, false);   // freed guards stay where they are: the instance rebuilds or commits the trio
        for (uint32 spell : { uint32(SPELL_BLOOD_ON_THE_AXE), SPELL_ENRAGE, uint32(SPELL_STAGGERED),
            uint32(SPELL_HEADSMANS_GUARD) })
            me->RemoveAurasDueToSpell(spell);
        if (instance)
            for (uint32 spell : { uint32(SPELL_DRAGGED_STUN), uint32(SPELL_ON_THE_BLOCK) })
                instance->DoRemoveAurasDueToSpellOnPlayers(spell);
        _grip = Grip();
        _chain = Chain();
        _clockMs = 0;
        _chopDue = 0;
        _executionDue = 0;
        _reassertMs = 0;
        _chops = 0;
        _executions = 0;
        _saved = 0;
        _lost = 0;
        _blood = 0;
        _tried = 0;
        _lastGuard.reset();
        _lastChopTarget.Clear();
        _lastVictim.Clear();
        _frenzied = false;
        _wasShieldUp = false;
        _wasRunning = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::GuardRoster _guards;
    std::unique_ptr<HostageTricks::Execution> _execution;
    std::vector<MechanicHandle> _live;
    Grip _grip;
    Chain _chain;
    uint64 _clockMs = 0;            // ms since the pull: every timer of the fight
    uint64 _chopDue = 0;
    uint64 _executionDue = 0;
    uint32 _reassertMs = 0;
    uint32 _dualWieldMs = 0;
    uint32 _chops = 0;
    uint32 _executions = 0;         // started (guard or player): the heroic shield's "earlier" count
    uint32 _saved = 0;
    uint32 _lost = 0;
    uint32 _blood = 0;
    uint32 _tried = 0;              // guard bits an Execution started on (normal: each guard once)
    std::optional<uint32> _lastGuard;
    ObjectGuid _lastChopTarget;
    ObjectGuid _lastVictim;
    bool _heroic = false;
    bool _frenzied = false;
    bool _wasShieldUp = false;
    bool _wasRunning = false;
};

namespace
{
    boss_targorr_rework* FindTargorrAI(ChatHandler* handler)
    {
        Creature* boss = StockadeTest::FindBoss(handler, NPC_TARGORR);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_targorr_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Targorr is not running boss_targorr_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_targorr_rework::TestMechanic mechanic, char const* what)
    {
        boss_targorr_rework* ai = FindTargorrAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Targorr: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return StockadeTest::ShowBossInfo(handler, NPC_TARGORR, BOSS_TARGORR);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_targorr_rework* ai = FindTargorrAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Targorr: {}", ai->TestState());
        return true;
    }

    bool HandleChop(ChatHandler* handler)
    {
        return Fire(handler, boss_targorr_rework::TestMechanic::Chop,
            "Executioner's Chop (TG1: a 5 x 20 lane through the selected player, else random)");
    }

    bool HandleExecution(ChatHandler* handler)
    {
        return Fire(handler, boss_targorr_rework::TestMechanic::Execution,
            "Execution (TG3: the next chained guard; a selected non-tank player is dragged to the block)");
    }

    bool HandleFrenzy(ChatHandler* handler)
    {
        return Fire(handler, boss_targorr_rework::TestMechanic::Frenzy,
            "Frenzy (TG5: Enrage, the living guards break free; his health is unchanged)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "chop",      HandleChop,      SEC_GAMEMASTER, Console::No },
            { "execution", HandleExecution, SEC_GAMEMASTER, Console::No },
            { "frenzy",    HandleFrenzy,    SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Headsman's Guard 216582 (TG2; the hard mode's Headsman casts the same shield): when the aura goes (the absorb used
// up, or any removal) the kick, interrupt and silence immunity goes in the same call. The trick dropped it only at its
// owner's next update, so a bot updated in between could waste its kick on an immune boss (R-1-A m1).
// ---------------------------------------------------------------------------------------------------------------------
class spell_stockade_headsmans_guard : public AuraScript
{
    PrepareAuraScript(spell_stockade_headsmans_guard);

    void AfterRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        HostageTricks::DropExecutionImmunities(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_stockade_headsmans_guard::AfterRemove, EFFECT_0,
            SPELL_AURA_SCHOOL_ABSORB, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_boss_targorr_rework()
{
    RegisterDungeonReworkCreatureAI(boss_targorr_rework, StockadeRework::kInstanceScriptName);
    RegisterSpellScript(spell_stockade_headsmans_guard);
    StockadeTest::RegisterBoss("targorr", TestCommands());
}
