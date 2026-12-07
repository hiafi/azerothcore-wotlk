/*
 * mod-dungeon-bosses, Stormwind Stockade: the Execution hostage trick (HostageTricks.h), Targorr's (WP-D1). Targorr
 * runs it on his three chained guards (TG2 Headsman's Guard + TG3 Execution; heroic also on a player gripped to the
 * block) and the hard mode's Headsman (D6H, HM5) runs the same code on a rescued guard with a flat 5,000 shield.
 *
 *   Start(victim)  the owner leaves his target (passive, threat untouched), says `startText`, runs to a spot 2.5 yd in
 *                  front of the victim (a kneeling guard: the way he faces; a player: toward the owner; RB-4: a 4 s
 *                  timeout channels where he stands). There he faces the victim, raises Headsman's Guard (the spec's
 *                  flat absorb, or its percent of his max health) with the interrupt immunity (kicks, interrupt and
 *                  silence mechanics: item procs such as Iron Knuckles' Pummel included, SG G9; the ZG Thekal
 *                  ShieldImmunities shape) and starts the 5 s Shadow self channel; the victim carries On the Block for
 *                  the channel's 5 s (the clock: "the channel follows the mark", a running player dies all the same).
 *   the break      the absorb used up: the immunity goes in the same call (Targorr's AuraScript on the shield,
 *                  spell_stockade_headsmans_guard, HostageTrickExecution.h); the channel can be kicked now.
 *   a kick         after the break (OnInterrupted from the owner's OnSpellFailed, or the channel gone early with the
 *                  shield down, rule 15): Staggered for 3 s (SetControlled stun: no aura of the stun mechanic, so the
 *                  boss's immunity set 1972 does not refuse it, rule 8), `savedText`, Outcome::Saved. A kick queued
 *                  from the engine's interrupt hook is acted on at the owner's next Update (rule 41, RB-64).
 *   the channel's end on the trick's own clock: the blow (SV 121) and the victim dies (a creature by DealDamage with
 *                  skipCombat, rule 30; a player by the kit's lethal strike), `killText`, Outcome::VictimDied. The
 *                  owner's own reaction (Blood on the Axe) is his `onEnd`.
 *   the release    the owner's react state comes back and he attacks his top threat again (threat never changed).
 *
 * The trick registers no registry shapes (the shield and the kick are the job; the bots read the owner's descriptor:
 * the interrupt list and HoldEntry::Interrupts on Headsman's Guard). Every phase change logs one INFO line
 * "stockade-build <bossKey> execution-<what> ...". Pure half: TargorrLogic.h (ExecutionFlow, StandSpot).
 */

#include "HostageTricks.h"
#include "HostageTrickExecution.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "CreatureTextMgr.h"
#include "DungeonKit.h"
#include "DungeonKitWalls.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "StockadeRework.h"
#include "StringFormat.h"
#include "TargorrLogic.h"
#include <algorithm>

namespace HostageTricks
{
    namespace
    {
        using namespace StockadeTargorr;

        uint32 constexpr kRunPointId = 0x45584543;      // "EXEC": the run's MovePoint id

        class TargorrExecution final : public Execution
        {
        public:
            TargorrExecution(Creature* owner, ExecutionSpec const& spec)
                : _map(owner ? owner->GetMap() : nullptr), _owner(owner ? owner->GetGUID() : ObjectGuid::Empty),
                _spec(spec), _flow(spec.channelMs, spec.staggerMs)
            {
            }

            ~TargorrExecution() override
            {
                // A destructor never touches the world: the owner's reset, evade and death call Clear() first.
            }

            bool Start(Unit* victim) override
            {
                Creature* owner = Owner();
                if (!owner || !owner->IsAlive() || !victim || !victim->IsAlive() || !victim->IsInMap(owner))
                    return false;
                if (_flow.Running())
                    return false;
                if (owner->HasUnitState(UNIT_STATE_STUNNED))
                    return false;   // held (the owner's own stagger, a GM)

                _victim = victim->GetGUID();
                _victimIsPlayer = victim->IsPlayer();
                _shieldRaised = false;
                _shieldBroken = false;
                _shieldAmount = 0;
                _kickPending = false;
                _nextCastMs = 0;
                _savedReact = owner->GetReactState();
                _held = true;
                owner->InterruptNonMeleeSpells(false);
                owner->AttackStop();
                owner->SetReactState(REACT_PASSIVE);

                Vec2 const victimAt{ victim->GetPositionX(), victim->GetPositionY() };
                Vec2 const ownerAt{ owner->GetPositionX(), owner->GetPositionY() };
                std::optional<float> facing;
                if (!_victimIsPlayer)
                    facing = victim->GetOrientation();
                Vec2 const stand = StandSpot(victimAt, facing, ownerAt, Tune::kStandOffYd);
                _stand = Position(stand.x, stand.y, victim->GetPositionZ());
                bool const run = _spec.runToVictim && DungeonKit::Distance(ownerAt, stand) > Tune::kArriveYd;
                _flow.Start(_clockMs, run);
                if (run)
                    owner->GetMotionMaster()->MovePoint(kRunPointId, _stand);
                else
                    owner->StopMoving();

                if (_spec.startText)
                    Talk(owner, *_spec.startText, victim);
                Log("execution-start", Acore::StringFormat("victim={} player={} run={} dist={:.1f} at=({:.1f}, {:.1f})",
                    victim->GetName(), _victimIsPlayer ? 1 : 0, run ? 1 : 0, DungeonKit::Distance(ownerAt, stand),
                    stand.x, stand.y));
                return true;
            }

            bool Running() const override { return _flow.Running(); }

            bool ShieldUp() const override
            {
                return _shieldRaised && !_shieldBroken
                    && (_flow.Phase() == ExecPhase::Brace || _flow.Phase() == ExecPhase::Channel);
            }

            ObjectGuid Victim() const override { return _flow.Running() ? _victim : ObjectGuid::Empty; }

            // From the owner's OnSpellFailed on the channel (the engine's interrupt hook): queued (rule 41).
            void OnInterrupted() override
            {
                if (_flow.Phase() == ExecPhase::Channel)
                    _kickPending = true;
            }

            void Stop(char const* why) override
            {
                if (!_flow.Running())
                    return;
                Creature* owner = Owner();
                Log("execution-stopped", Acore::StringFormat("why={} phase={}", why ? why : "?",
                    ExecPhaseName(_flow.Phase())));
                Undo(owner);
                Finish(Outcome::Stopped);
            }

            void Update(uint32 diff) override
            {
                _clockMs += diff;
                if (!_flow.Running())
                    return;
                Creature* owner = Owner();
                if (!owner || !owner->IsAlive())
                {
                    Clear();
                    return;
                }

                // A kick from the engine's hook, acted on here (rule 41).
                if (_kickPending)
                {
                    _kickPending = false;
                    if (_flow.Phase() == ExecPhase::Channel)
                    {
                        WatchShield(owner);
                        if (_flow.Kick(_clockMs, ShieldUp()))
                        {
                            Stagger(owner, "kick");
                            return;
                        }
                        Log("execution-kick-refused", "the shield still holds");
                    }
                }

                Unit* victim = VictimUnit(owner);
                if (_flow.Phase() != ExecPhase::Stagger && (!victim || !victim->IsAlive()))
                {
                    // The victim died to something else (or left): the round is over as a loss.
                    Log("execution-victim-gone", Acore::StringFormat("phase={}", ExecPhaseName(_flow.Phase())));
                    Undo(owner);
                    Finish(Outcome::VictimDied);
                    return;
                }

                switch (_flow.Phase())
                {
                    case ExecPhase::Run:
                        UpdateRun(owner);
                        return;
                    case ExecPhase::Brace:
                        UpdateBrace(owner, victim);
                        return;
                    case ExecPhase::Channel:
                        UpdateChannel(owner, victim);
                        return;
                    case ExecPhase::Stagger:
                        if (_flow.Update(_clockMs) == ExecTick::StaggerOver)
                        {
                            owner->SetControlled(false, UNIT_STATE_STUNNED);
                            owner->RemoveAurasDueToSpell(SPELL_STAGGERED);
                            Release(owner);
                            Log("execution-stagger-over", "");
                            Finish(Outcome::Saved);     // notified at the kick already: no second call
                        }
                        return;
                    default:
                        return;
                }
            }

            void Clear() override
            {
                if (!_flow.Running())
                {
                    _kickPending = false;
                    return;
                }
                Undo(Owner());
                Finish(Outcome::Cleared);
            }

            std::string Describe() const override
            {
                return Acore::StringFormat("execution: phase={} victim={} player={} shield={}/{} broken={} t={}ms",
                    ExecPhaseName(_flow.Phase()), _victim.ToString(), _victimIsPlayer ? 1 : 0, ShieldLeft(),
                    _shieldAmount, _shieldBroken ? 1 : 0, _flow.Running() ? _clockMs - _flow.PhaseStartMs() : 0);
            }

        private:
            Creature* Owner() const
            {
                return _map ? _map->GetCreature(_owner) : nullptr;
            }

            Unit* VictimUnit(Creature* owner) const
            {
                if (!owner || !_victim)
                    return nullptr;
                Unit* victim = ObjectAccessor::GetUnit(*owner, _victim);
                return victim && victim->IsInMap(owner) ? victim : nullptr;
            }

            uint32 ShieldLeft() const
            {
                Creature* owner = Owner();
                if (!owner || !_shieldRaised || _shieldBroken)
                    return 0;
                Aura* aura = owner->GetAura(SPELL_HEADSMANS_GUARD, owner->GetGUID());
                AuraEffect* effect = aura ? aura->GetEffect(EFFECT_0) : nullptr;
                return effect ? uint32(std::max(0, effect->GetAmount())) : 0;
            }

            void Talk(Creature* owner, uint8 group, WorldObject const* target)
            {
                if (owner && owner->IsAIEnabled && owner->AI())
                    owner->AI()->Talk(group, target);
            }

            void Log(char const* what, std::string const& detail) const
            {
                DungeonKit::LogMechanic(StockadeRework::kLogDungeon, _spec.bossKey, what, detail);
            }

            void UpdateRun(Creature* owner)
            {
                Vec2 const at{ owner->GetPositionX(), owner->GetPositionY() };
                bool const there = DungeonKit::Distance(at, Vec2{ _stand.GetPositionX(), _stand.GetPositionY() })
                    <= Tune::kArriveYd;
                if (there)
                {
                    owner->StopMoving();
                    _flow.Arrive(_clockMs);
                    Log("execution-arrive", Acore::StringFormat("after={}ms", _clockMs - _flow.PhaseStartMs()));
                    return;     // RB-19: no facing in the tick of the move; the brace faces next tick
                }
                if (_flow.Update(_clockMs) == ExecTick::RunTimedOut)
                {
                    owner->StopMoving();
                    Log("execution-run-timeout", Acore::StringFormat("left={:.1f}yd", DungeonKit::Distance(at,
                        Vec2{ _stand.GetPositionX(), _stand.GetPositionY() })));
                }
            }

            void UpdateBrace(Creature* owner, Unit* victim)
            {
                if (_flow.Update(_clockMs) == ExecTick::BraceGaveUp)
                {
                    Log("execution-refused", "the channel was refused for 3 s");
                    Undo(owner);
                    Finish(Outcome::Stopped);
                    return;
                }
                if (_clockMs < _nextCastMs)
                    return;

                owner->StopMoving();
                if (victim != owner)
                    owner->SetFacingToObject(victim);
                if (!_shieldRaised)
                    RaiseShield(owner);
                WatchShield(owner);

                SpellCastResult const result = owner->CastSpell(owner, SPELL_EXECUTION, false);
                if (result != SPELL_CAST_OK)
                {
                    _nextCastMs = _clockMs + Tune::kChannelRetryMs;
                    Log("execution-channel-refused", Acore::StringFormat("result={}", uint32(result)));
                    return;
                }
                _flow.ChannelStarted(_clockMs);
                owner->CastSpell(victim, SPELL_ON_THE_BLOCK, true);
                Log("execution-channel", Acore::StringFormat("victim={} shield={} hp={:.1f}", victim->GetName(),
                    _shieldAmount, owner->GetHealthPct()));
            }

            void UpdateChannel(Creature* owner, Unit* victim)
            {
                WatchShield(owner);
                if (_flow.Update(_clockMs) == ExecTick::ChannelDone)
                {
                    Complete(owner, victim);
                    return;
                }
                // Rule 15: the channel gone with no callback. Shield down: an interrupt landed. Shield up: cast again.
                if (!owner->FindCurrentSpellBySpellId(SPELL_EXECUTION) && _flow.ChannelVanishedEarly(_clockMs))
                {
                    if (!ShieldUp())
                    {
                        if (_flow.Kick(_clockMs, false))
                            Stagger(owner, "channel-gone");
                        return;
                    }
                    if (_clockMs >= _nextCastMs && !owner->HasUnitState(UNIT_STATE_CASTING))
                    {
                        _nextCastMs = _clockMs + Tune::kChannelRetryMs;
                        SpellCastResult const result = owner->CastSpell(owner, SPELL_EXECUTION, false);
                        Log("execution-channel-recast", Acore::StringFormat("result={}", uint32(result)));
                    }
                }
            }

            void RaiseShield(Creature* owner)
            {
                _shieldRaised = true;
                _shieldBroken = false;
                _shieldAmount = _spec.shieldAbsorb ? _spec.shieldAbsorb
                    : ShieldAbsorb(owner->GetMaxHealth(), _spec.shieldPctOfOwnerHealth);
                int32 const amount = int32(std::min<uint32>(_shieldAmount, 0x7FFFFFFF));
                owner->CastCustomSpell(owner, SPELL_HEADSMANS_GUARD, &amount, nullptr, nullptr, true);
                owner->CastSpell(owner, SPELL_GUARD_RAISE, true);
                if (_spec.interruptImmuneWhileShielded)
                    Immunities(owner, true);
                Log("execution-shield", Acore::StringFormat("absorb={} pct={:.1f} immune={}", _shieldAmount,
                    _spec.shieldAbsorb ? 0.f : _spec.shieldPctOfOwnerHealth,
                    _spec.interruptImmuneWhileShielded ? 1 : 0));
            }

            // The absorb used up (or gone): the break. The immunity goes with it.
            void WatchShield(Creature* owner)
            {
                if (!_shieldRaised || _shieldBroken)
                    return;
                if (owner->HasAura(SPELL_HEADSMANS_GUARD, owner->GetGUID()) && ShieldLeft() > 0)
                    return;
                _shieldBroken = true;
                owner->RemoveAurasDueToSpell(SPELL_HEADSMANS_GUARD);
                Immunities(owner, false);
                uint64 const into = _flow.Channeling() ? _clockMs - _flow.ChannelStartMs() : 0;
                Log("execution-shield-broken", Acore::StringFormat("absorb={} into-channel={}ms hp={:.1f}",
                    _shieldAmount, into, owner->GetHealthPct()));
            }

            void Stagger(Creature* owner, char const* how)
            {
                if (owner->FindCurrentSpellBySpellId(SPELL_EXECUTION))
                    owner->InterruptSpell(CURRENT_CHANNELED_SPELL, false);
                owner->RemoveAurasDueToSpell(SPELL_HEADSMANS_GUARD);
                Immunities(owner, false);
                owner->SetControlled(true, UNIT_STATE_STUNNED);
                owner->CastSpell(owner, SPELL_STAGGERED, true);
                owner->CastSpell(owner, SPELL_STAGGER_SHAKE, true);
                Unit* victim = VictimUnit(owner);
                if (victim)
                    victim->RemoveAurasDueToSpell(SPELL_ON_THE_BLOCK, owner->GetGUID());
                if (_spec.savedText)
                    Talk(owner, *_spec.savedText, victim);
                Log("execution-saved", Acore::StringFormat("how={} into-channel={}ms victim={}", how,
                    _clockMs - _flow.PhaseStartMs(), victim ? victim->GetName() : "gone"));
                Notify(Outcome::Saved);
            }

            void Complete(Creature* owner, Unit* victim)
            {
                // The flow is Idle already: the interrupt below never reads as a kick.
                if (owner->FindCurrentSpellBySpellId(SPELL_EXECUTION))
                    owner->InterruptSpell(CURRENT_CHANNELED_SPELL, false);
                owner->RemoveAurasDueToSpell(SPELL_HEADSMANS_GUARD);
                Immunities(owner, false);
                std::string const name = victim->GetName();
                owner->CastSpell(victim, SPELL_EXECUTION_KILL, true);
                victim->RemoveAurasDueToSpell(SPELL_ON_THE_BLOCK, owner->GetGUID());
                if (victim->IsPlayer())
                    DungeonKit::FinishLethalStrike(owner, victim);
                else if (victim->IsAlive())
                {
                    // Rule 30: a friendly unit dies through DealDamage with skipCombat (no player death, no fight).
                    Unit::DealDamage(owner, victim, victim->GetHealth(), nullptr, DIRECT_DAMAGE,
                        SPELL_SCHOOL_MASK_SHADOW, nullptr, false, true, nullptr, true);
                    if (victim->IsAlive())
                        Unit::Kill(owner, victim);
                }
                if (_spec.killText)
                    Talk(owner, *_spec.killText, nullptr);
                Log("execution-done", Acore::StringFormat("victim={} shield-broken={} hp={:.1f}", name,
                    _shieldBroken ? 1 : 0, owner->GetHealthPct()));
                Release(owner);
                Finish(Outcome::VictimDied);
            }

            // Every trace of a round on the owner and the victim (any phase; safe with the owner gone).
            void Undo(Creature* owner)
            {
                ExecPhase const phase = _flow.Phase();
                _flow.Stop(_clockMs);       // first: an interrupt below never reads as a kick
                _kickPending = false;
                if (!owner)
                    return;
                if (owner->FindCurrentSpellBySpellId(SPELL_EXECUTION))
                    owner->InterruptSpell(CURRENT_CHANNELED_SPELL, false);
                owner->RemoveAurasDueToSpell(SPELL_HEADSMANS_GUARD);
                Immunities(owner, false);
                if (phase == ExecPhase::Stagger)
                {
                    owner->SetControlled(false, UNIT_STATE_STUNNED);
                    owner->RemoveAurasDueToSpell(SPELL_STAGGERED);
                }
                if (phase == ExecPhase::Run)
                    owner->StopMoving();
                if (Unit* victim = VictimUnit(owner))
                    victim->RemoveAurasDueToSpell(SPELL_ON_THE_BLOCK, owner->GetGUID());
                if (owner->IsAlive())
                    Release(owner);
            }

            // Back to the fight: the saved react state, his top threat again (threat never changed).
            void Release(Creature* owner)
            {
                if (!_held || !owner)
                    return;
                _held = false;
                owner->SetReactState(_savedReact);
                if (!owner->IsAlive() || !owner->IsInCombat() || _savedReact == REACT_PASSIVE)
                    return;
                if (owner->IsAIEnabled && owner->AI())
                    if (Unit* target = owner->SelectVictim())
                        owner->AI()->AttackStart(target);
            }

            void Immunities(Creature* owner, bool apply)
            {
                if (!owner)
                    return;
                if (!apply)
                {
                    DropExecutionImmunities(owner);
                    return;
                }
                owner->ApplySpellImmune(0, IMMUNITY_EFFECT, SPELL_EFFECT_INTERRUPT_CAST, true);
                owner->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_INTERRUPT, true);
                owner->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_SILENCE, true);
            }

            // The outcome once per round (a Saved round ends later, after its stagger, with no second call).
            void Notify(Outcome outcome)
            {
                if (_notified)
                    return;
                _notified = true;
                ObjectGuid const victim = _victim;
                if (_spec.onEnd)
                    _spec.onEnd(victim, outcome);
            }

            void Finish(Outcome outcome)
            {
                Notify(outcome);
                _notified = false;
                _held = false;
                _shieldRaised = false;
                _shieldBroken = false;
                _victimIsPlayer = false;
                _victim.Clear();
            }

            Map* _map;
            ObjectGuid _owner;
            ExecutionSpec _spec;
            ExecutionFlow _flow;
            ObjectGuid _victim;
            Position _stand;
            uint64 _clockMs = 0;
            uint64 _nextCastMs = 0;
            uint32 _shieldAmount = 0;
            ReactStates _savedReact = REACT_AGGRESSIVE;
            bool _victimIsPlayer = false;
            bool _shieldRaised = false;
            bool _shieldBroken = false;
            bool _kickPending = false;
            bool _held = false;
            bool _notified = false;
        };
    }

    void DropExecutionImmunities(Unit* owner)
    {
        if (!owner)
            return;
        owner->ApplySpellImmune(0, IMMUNITY_EFFECT, SPELL_EFFECT_INTERRUPT_CAST, false);
        owner->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_INTERRUPT, false);
        owner->ApplySpellImmune(0, IMMUNITY_MECHANIC, MECHANIC_SILENCE, false);
    }

    std::unique_ptr<Execution> MakeExecution(Creature* owner, ExecutionSpec const& spec)
    {
        return std::make_unique<TargorrExecution>(owner, spec);
    }
}
