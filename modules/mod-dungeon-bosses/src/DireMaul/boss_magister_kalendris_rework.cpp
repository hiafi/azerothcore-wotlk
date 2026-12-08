/*
 * mod-dungeon-bosses, Dire Maul D7: Magister Kalendris (11487), "Shadowform and Shared Pain". Build spec
 * docs/dungeons/dire-maul-2-west.md "Magister Kalendris" (MK1-MK9, Build spec 566-620), hub rulings 44-46 and 130;
 * handoff section 3.5 D7 digest, 3.6, 3.8 (NAVMESH West 3), 3.9 row 7, section 10. Bound by apps/dbc-tools
 * source/npcs/dire_maul/magister_kalendris.py (SmartAI off: the D7 rev drops his rows 0-6, Dominate Mind with them,
 * ruling 45). Pure rules: KalendrisLogic.h.
 *
 *   MK1 The two shapes: Shadowform at the pull, a shape every 25 s with a 2 s bar and a line. Shadowform takes 40% less
 *       Physical damage and casts the shadow spells; his own shape (the Magister) takes 40% less magic damage, casts
 *       Mend the Shade and melees (MK9). No immunity in either.
 *   MK2 Shadow Word: Pain every 10 s in Shadowform from 5 s into it, on a random player without one (the tank
 *       included): 6% / 8% of the reference row every 3 s, Magic, never ends on its own. The ledger is this script's:
 *       a Pain gone without a dispel (an immunity, a class effect) is put back; a carrier's death ends it.
 *   MK3 every 12 s each Pain copies itself to the nearest player without one within 8 yd / 12 yd.
 *   MK4 a dispel (spell_dm_kalendris_pain, queued to the next update): normal, it jumps to the nearest player without
 *       Pain within 15 yd, else it ends. Heroic before 75%: so in his own shape; in Shadowform it jumps and doubles
 *       wherever the carrier stands (nobody to take it: back on the carrier, doubled). Heroic from 75%: it ends only
 *       within 10 yd of the Magister, anywhere else it jumps and doubles. A doubling is a stack (rule 48 ceiling 128).
 *   MK5 Mind Blast 12 s into Shadowform, every 12 s: a 2.5 s bar on a random player (the tank included), 30% / 40%
 *       plus 15% / 20% for every Pain in the group, no cap; line 3 at three Pains or more.
 *   MK6 Mend the Shade 3.5 s into his own shape, every 8 s, three a shape: a 3 s kickable bar (cast triggered: a kick
 *       never locks the next one, the D3 pattern); it heals 4% plus 2% / 3% a Pain. Its schedule is anchored on the
 *       shape's start, so a kick does not move the next Mend (rule 42's restart offset: none).
 *   MK7 Mind Flay every 8 s in Shadowform from 2 s into it: a 3 s channel on the tank, 15% / 20% a second and a 50%
 *       slow (the kit's spell_dungeon_refflat_periodic ticks).
 *   MK8 heroic at 75%, Body and Shade (line 4): his Shade tears free 25 yd from him (KalendrisLogic.h ShadeSpot) and
 *       stays in Shadowform; he keeps his own shape and holds his spot (rooted: section "Designer questions" in the
 *       D7 report). One health bar (DungeonKit::SharedHealthPool, the Shade first so the pool's death tick kills it
 *       before him). The Shade casts Pain, Mind Blast and Mind Flay (on his tank) on the Shadowform clocks without a
 *       pause; he casts Mend every 8 s without a pause. Every 25 s the Shade's 2 s bar, then the two trade places (a
 *       blink at each end).
 *
 * Boss data: the interrupt list (Mend); the dispel list (Pain) held while a player without Pain stands within 15 yd
 * of the carrier (BM-D1 NearPlayerLacking); heroic: only in his own shape (phase 2), and from 75% (phase 3) only
 * within 10 yd of the Magister; a ranged Spread of 8 / 12 yd while any Pain lives (tag 528); a carrier's 15 yd
 * run-out while a cleanse can end it (tag 529); heroic from 75% the carriers walk into 8 yd of him (tag 530); heroic
 * weapon users on him, casters on the Shade (BM-D1 Who::Weapon / Who::Spell). Every firing logs one INFO line
 * "dire-maul-build kalendris <mechanic> ... hp=<pct> t=<s>"; `.dbtest diremaul kalendris ...` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was seven SmartAI rows; the death row's aura trap
 * deactivation is kept in JustDied).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitPool.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "KalendrisLogic.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <map>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulKalendris;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "kalendris";
    // Every bar is cast triggered (TRIGGERED_IGNORE_GCD, the D3 / Azuregos pattern): Spell::CheckCast skips
    // Creature::IsSpellProhibited, so a kick's school lockout on Mend never refuses the next bar; the cast time and the
    // bar stay, and Spell::EffectInterruptCast still stops a kickable one (Mend only: the others carry InterruptFlags
    // 0).
    TriggerCastFlags constexpr kBarCastFlags = TRIGGERED_IGNORE_GCD;
    uint8 constexpr kKickMend = 1;
    uint8 constexpr kDispelPain = 2;
    int8 constexpr kBodyTargetPriority = 2;
    float constexpr kHeightSearchYd = 5.f;
    float constexpr kHeightBandYd = 4.f;

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    uint32 ShiftSpellInto(Shape shape)
    {
        return shape == Shape::Shadow ? SPELL_SHIFT_SHADOW : SPELL_SHIFT_MAGISTER;
    }

    uint32 ShapeAura(Shape shape)
    {
        return shape == Shape::Shadow ? SPELL_SHADOWFORM : SPELL_MAGISTER;
    }
}

struct boss_magister_kalendris_rework : public BossAI
{
    enum class BarKind : uint8
    {
        None,
        Shift,
        Blast,
        Mend,
        Flay,
        Trade,
    };

    // A bar in flight, one per caster (him, the Shade).
    struct Bar
    {
        BarKind kind = BarKind::None;
        uint32 spell = 0;
        ObjectGuid target;
        uint64 startMs = 0;
        uint32 castMs = 0;
    };

    struct PendingDispel
    {
        ObjectGuid carrier;
        ObjectGuid dispeller;
        uint32 stacks = 1;
    };

    explicit boss_magister_kalendris_rework(Creature* creature)
        : BossAI(creature, BOSS_KALENDRIS), _arena(KalendrisArena(), LeashOptions(kKey)), _floor(KalendrisArena()),
          _bounds(BoundsOf(KalendrisBotArena())), _pool(PoolSpec(0))
    {
    }

    // The boss AI of `any`'s instance (the dispel script, the Shade), or nullptr.
    static boss_magister_kalendris_rework* Of(WorldObject const* any)
    {
        if (!any || !any->IsInWorld())
            return nullptr;
        InstanceScript* instance = any->GetInstanceScript();
        if (!instance)
            return nullptr;
        Creature* boss = ObjectAccessor::GetCreature(*any, instance->GetGuidData(kGuidBossBase + BOSS_KALENDRIS));
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_magister_kalendris_rework*>(boss->AI());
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
        _oocMs = 0;
        _oocChanneled = false;
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        _selfInterrupt = true;
        me->InterruptNonMeleeSpells(true);      // the out of combat channel
        _selfInterrupt = false;
        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_KALENDRIS;
        Mechanic::BeginEncounter(me, options);
        _shape.Start(_clockMs);
        EnterShape(Shape::Shadow, false);
        _spreadDue = Tune::kSpreadEveryMs;
        Describe();
        _arena.Engage(me);
        Talk(YELL_AGGRO);
        OnBossPull(me, kKey);
        Log("pull", Acore::StringFormat("heroic={} shape=shadowform", _heroic ? 1 : 0));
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
        Talk(YELL_DEATH);
        Log("death", Acore::StringFormat("shifts={} pains={} jumps={} ends={} spreads={} mends={} kicks={} blasts={} "
            "split={} trades={} killer={}", _shape.Shifts(), _painsCast, _jumps, _ends, _spreadCopies, _mendsLanded,
            _kicks, _blasts, _shape.IsSplit() ? 1 : 0, _trades, killer ? killer->GetName() : "none"));
        Cleanup(false);
        // Stock row 5: his death deactivates the aura trap under him.
        if (GameObject* trap = me->FindNearestGameObject(GO_AURA_TRAP, kAuraTrapSearchYd))
            trap->SetLootState(GO_JUST_DEACTIVATED);
        BossAI::JustDied(killer);
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        _pool.DamageTaken(me, attacker, damage, type);      // heroic from 75% only (not engaged otherwise)
    }

    void HealReceived(Unit* healer, uint32& heal) override
    {
        _pool.HealReceived(me, healer, heal);
    }

    void JustSummoned(Creature* summon) override
    {
        BossAI::JustSummoned(summon);
        if (!summon || summon->GetEntry() != NPC_SHADE)
            return;
        summon->SetReactState(REACT_PASSIVE);
        summon->SetControlled(true, UNIT_STATE_ROOT);
        summon->CastSpell(summon, SPELL_SHADOWFORM, true);
        Mechanic::TrackUnit(me, summon);
        for (Player* player : FightPlayers())
            summon->EngageWithTarget(player);
    }

    // His own bars finished.
    void OnSpellCast(SpellInfo const* spell) override
    {
        if (!spell || !_bar.spell || spell->Id != _bar.spell)
            return;
        if (_bar.kind == BarKind::Flay)
            return;     // the channel began; it ends in WatchBars
        Bar const bar = _bar;
        _bar = Bar();
        Resolve(bar, me);
    }

    // A bar ended early: a kick on Mend, or his own stop (flagged).
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (!spell || _selfInterrupt || !_bar.spell || spell->Id != _bar.spell)
            return;
        Bar const bar = _bar;
        _bar = Bar();
        if (bar.kind == BarKind::Mend)
        {
            ++_kicks;
            Log("mend-interrupted", Acore::StringFormat("n={} pains={} next={}s", _kicks, _pains.size(),
                _mBeats.mendDue > _clockMs ? (_mBeats.mendDue - _clockMs) / 1000 : 0));
            return;
        }
        Log("bar-stopped", Acore::StringFormat("spell={}", spell->Id));
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!me->IsEngaged())
            UpdateOutOfCombat(diff);
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        _pool.Update(me);
        if (!me->IsAlive())
            return;     // the pool's death tick
        if (!_arena.Update(me, diff))
            return;     // off his hall, or nobody on it for 10 s: evading

        ProcessDispels();
        UpdateSplit();
        UpdateShape();
        UpdateSpread();
        Reassert(diff);
        WatchBars();
        UpdateBeats();
        UpdateShade(diff);
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (_shape.Phase() != FightPhase::Shadow)
            DoMeleeAttackIfReady();     // MK9: he melees in his own shape only
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MK1 the shapes
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateShape()
    {
        if (_shape.ShiftBarDue(_clockMs) && _clockMs >= _shiftRetryAt)
            StartShiftBar();
        if (_shape.SwitchDue(_clockMs))
        {
            Shape const next = _shape.Switch(_clockMs);
            EnterShape(next, true);
        }
    }

    void StartShiftBar()
    {
        if (_bar.spell)
            StopOwnBar("shift");    // the beats fit before the bar; a late one gives way
        Shape const next = _shape.NextShape();
        SpellCastResult const result = me->CastSpell(me, ShiftSpellInto(next), kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            _shiftRetryAt = _clockMs + Tune::kRetryMs;
            Log("shift-refused", Acore::StringFormat("into={} result={}", ShapeName(next), uint32(result)));
            return;
        }
        _shape.BarStarted();
        _bar = Bar{ BarKind::Shift, ShiftSpellInto(next), me->GetGUID(), _clockMs, Tune::kShiftCastMs };
        Talk(next == Shape::Shadow ? YELL_SHADOWFORM : YELL_MAGISTER);
    }

    // The shape's aura, the beats, the descriptor phase and the bots' jobs. `announce`: the change's log line.
    void EnterShape(Shape shape, bool announce)
    {
        SetShapeAura(shape);
        if (shape == Shape::Shadow)
            _mBeats.EnterShadow(_clockMs);
        else
            _mBeats.EnterMagister(_clockMs);
        Mechanic::SetPhase(me, PhaseId(_shape.Phase()));
        SyncJobs();
        if (announce)
            Log("shape", Acore::StringFormat("into={} n={} pains={}", ShapeName(shape), _shape.Shifts(),
                _pains.size()));
    }

    void SetShapeAura(Shape shape)
    {
        me->RemoveAurasDueToSpell(ShapeAura(shape == Shape::Shadow ? Shape::Magister : Shape::Shadow));
        if (!me->HasAura(ShapeAura(shape)))
            me->CastSpell(me, ShapeAura(shape), true);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // His beats (pre-split: the shape's spells; split: Mend every 8 s)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateBeats()
    {
        if (_shape.IsSplit())
        {
            if (MendDue(_mBeats, _clockMs, true) && !_bar.spell && !me->HasUnitState(UNIT_STATE_CASTING)
                && _clockMs >= _beatRetryAt)
            {
                if (StartMend())
                    _mBeats.mendDue = NextDue(_mBeats.mendDue, Tune::kMendEveryMs, _clockMs);
                else
                    _beatRetryAt = _clockMs + Tune::kRetryMs;
            }
            return;
        }
        if (_shape.Current() == Shape::Shadow)
        {
            ShadowBeats(_mBeats, me);
            return;
        }
        if (MendDue(_mBeats, _clockMs, false) && _shape.Fits(_clockMs, Tune::kMendCastMs) && !_bar.spell
            && !me->HasUnitState(UNIT_STATE_CASTING) && _clockMs >= _beatRetryAt)
        {
            if (StartMend())
            {
                ++_mBeats.mends;
                _mBeats.mendDue = NextDue(_mBeats.mendDue, Tune::kMendEveryMs, _clockMs);
            }
            else
                _beatRetryAt = _clockMs + Tune::kRetryMs;
        }
    }

    // The shadow spells of `caster` (him in Shadowform, or the Shade): Pain (instant), then Mind Flay, then Blast.
    void ShadowBeats(Beats& beats, Creature* caster)
    {
        Bar& bar = caster == me ? _bar : _shadeBar;
        uint64& retryAt = caster == me ? _beatRetryAt : _shadeRetryAt;
        if (beats.painDue && _clockMs >= beats.painDue && _shape.Fits(_clockMs, 0))
        {
            CastPain(caster);
            beats.painDue = NextDue(beats.painDue, Tune::kPainEveryMs, _clockMs);
        }
        if (bar.spell || caster->HasUnitState(UNIT_STATE_CASTING) || _clockMs < retryAt)
            return;
        if (beats.flayDue && _clockMs >= beats.flayDue)
        {
            if (!_shape.Fits(_clockMs, Tune::kFlayChannelMs))
                beats.flayDue = 0;      // not in this shape
            else if (StartFlay(caster))
                beats.flayDue = NextDue(beats.flayDue, Tune::kFlayEveryMs, _clockMs);
            else
                retryAt = _clockMs + Tune::kRetryMs;
            return;
        }
        if (beats.blastDue && _clockMs >= beats.blastDue)
        {
            if (!_shape.Fits(_clockMs, Tune::kBlastCastMs))
                beats.blastDue = 0;
            else if (StartBlast(caster, nullptr))
                beats.blastDue = NextDue(beats.blastDue, Tune::kBlastEveryMs, _clockMs);
            else
                retryAt = _clockMs + Tune::kRetryMs;
        }
    }

    bool StartMend()
    {
        SpellCastResult const result = me->CastSpell(me, SPELL_MEND, kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            Log("mend-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _bar = Bar{ BarKind::Mend, SPELL_MEND, me->GetGUID(), _clockMs, Tune::kMendCastMs };
        Mechanic::NoteNextCastIn(me, SPELL_MEND, Ms(Tune::kMendEveryMs));
        return true;
    }

    bool StartFlay(Creature* caster)
    {
        Unit* tank = me->GetVictim();
        if (!tank)
            return false;
        if (caster == me)
            me->StopMoving();       // rule 15: no move under the channel
        SpellCastResult const result = caster->CastSpell(tank, SPELL_MIND_FLAY, kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            Log("flay-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        (caster == me ? _bar : _shadeBar) = Bar{ BarKind::Flay, SPELL_MIND_FLAY, tank->GetGUID(), _clockMs,
            Tune::kFlayChannelMs };
        ++_flays;
        Log("flay", Acore::StringFormat("by={} tank={} pct={:.0f}/s", caster == me ? "him" : "shade",
            tank->GetName(), Tune::kFlayPctPerSec(_heroic)));
        return true;
    }

    bool StartBlast(Creature* caster, Player* forced)
    {
        Player* target = forced ? forced : PickFight(_lastBlastTarget, false);
        if (!target)
            return false;
        SpellCastResult const result = caster->CastSpell(target, SPELL_MIND_BLAST, kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            Log("blast-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _lastBlastTarget = target->GetGUID();
        (caster == me ? _bar : _shadeBar) = Bar{ BarKind::Blast, SPELL_MIND_BLAST, target->GetGUID(), _clockMs,
            Tune::kBlastCastMs };
        return true;
    }

    // A bar of `caster` finished (him, or the Shade through its AI).
    void Resolve(Bar const& bar, Creature* caster)
    {
        switch (bar.kind)
        {
            case BarKind::Blast:
            {
                Player* target = PlayerOf(bar.target);
                if (!target)
                {
                    Log("blast-fizzled", "the target is gone");
                    return;
                }
                uint32 const pains = uint32(_pains.size());
                float const pct = BlastPct(_heroic, pains);
                DungeonKit::RegistryHitSpec spec;
                spec.pct = pct;
                spec.tankPct = pct;
                spec.school = SPELL_SCHOOL_SHADOW;
                spec.spellId = SPELL_MIND_BLAST_HIT;
                spec.weakened = false;
                spec.tag = kTagHit;
                Track(DungeonKit::RegistryHit(me, GuidSet{ target->GetGUID() }, spec));
                ++_blasts;
                if (pains >= Tune::kBlastYellPains && _clockMs >= _painsYellAt)
                {
                    Talk(YELL_PAINS);
                    _painsYellAt = _clockMs + Tune::kShapeMs;
                }
                Log("mind-blast", Acore::StringFormat("by={} target={} tank={} pains={} pct={:.0f}",
                    caster == me ? "him" : "shade", target->GetName(), target == me->GetVictim() ? 1 : 0, pains, pct));
                return;
            }
            case BarKind::Mend:
            {
                uint32 const pains = uint32(_pains.size());
                float const pct = MendPct(_heroic, pains);
                uint32 healed = 0;
                if (_pool.Engaged())
                    healed = _pool.RestorePct(me, pct);
                else
                {
                    healed = std::min<uint32>(me->GetMaxHealth() - me->GetHealth(),
                        uint32(float(me->GetMaxHealth()) * pct / 100.f));
                    me->ModifyHealth(int32(healed));
                }
                me->CastSpell(me, SPELL_MEND_LOOK, true);
                ++_mendsLanded;
                Log("mend", Acore::StringFormat("pains={} pct={:.0f} healed={} landed={}", pains, pct, healed,
                    _mendsLanded));
                return;
            }
            case BarKind::Trade:
                Trade("bar");
                return;
            default:
                return;     // the shift bar is a look: the clock changes the shape
        }
    }

    // Rule 15 (LESSONS A.2 #5): a bar gone with neither callback lands nothing (a trade happens anyway); a channel's
    // end frees its caster.
    void WatchBars()
    {
        WatchBar(_bar, me);
        if (Creature* shade = Shade())
            WatchBar(_shadeBar, shade);
        else
            _shadeBar = Bar();
    }

    void WatchBar(Bar& bar, Creature* caster)
    {
        if (!bar.spell || caster->FindCurrentSpellBySpellId(bar.spell))
            return;
        if (bar.kind == BarKind::Flay)
        {
            if (_clockMs > bar.startMs + Tune::kBarLostSlackMs)
                bar = Bar();    // the channel ended
            return;
        }
        if (_clockMs <= bar.startMs + bar.castMs + Tune::kBarLostSlackMs)
            return;
        Bar const lost = bar;
        bar = Bar();
        Log("bar-lost", Acore::StringFormat("spell={} by={}", lost.spell, caster == me ? "him" : "shade"));
        if (lost.kind == BarKind::Trade)
            Trade("bar-lost");
    }

    void StopOwnBar(char const* why)
    {
        _selfInterrupt = true;
        me->InterruptNonMeleeSpells(false);
        _selfInterrupt = false;
        if (_bar.spell)
            Log("bar-cut", Acore::StringFormat("spell={} why={}", _bar.spell, why));
        _bar = Bar();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MK2-MK4 Shadow Word: Pain
    // ----------------------------------------------------------------------------------------------------------------

    // MK2: a random fight player without Pain (the tank included). Everyone carrying one: nothing (logged).
    void CastPain(Creature* caster)
    {
        std::vector<Player*> free;
        for (Player* player : FightPlayers())
            if (!_pains.count(player->GetGUID()))
                free.push_back(player);
        if (free.empty())
        {
            Log("pain-all-carry", Acore::StringFormat("pains={}", _pains.size()));
            return;
        }
        Player* target = free[urand(0, uint32(free.size()) - 1)];
        ApplyPain(target, 1, caster);
        ++_painsCast;
        Log("pain", Acore::StringFormat("by={} target={} tank={} pains={}", caster == me ? "him" : "shade",
            target->GetName(), target == me->GetVictim() ? 1 : 0, _pains.size()));
    }

    // The ledger's carrier at `stacks` (he is every Pain's caster; `lookFrom` draws the landing).
    void ApplyPain(Player* target, uint32 stacks, Unit* lookFrom)
    {
        if (!target)
            return;
        if (lookFrom)
            lookFrom->CastSpell(target, SPELL_PAIN_LOOK, true);
        uint32 const have = DungeonKit::Stacks(target, SPELL_PAIN, me->GetGUID());
        if (have != stacks)
            DungeonKit::AddStacks(target, SPELL_PAIN, int32(stacks) - int32(have), me, Tune::kPainStackCeiling);
        _pains[target->GetGUID()] = stacks;
        SyncJobs();
    }

    // From spell_dm_kalendris_pain's AfterDispel: handled on the next update (rule 41: no aura work in the hook).
    void QueueDispel(ObjectGuid carrier, uint32 stacks, ObjectGuid dispeller)
    {
        if (!me->IsEngaged())
            return;
        _dispels.push_back({ carrier, dispeller, std::max<uint32>(1, stacks) });
    }

    void ProcessDispels()
    {
        if (_dispels.empty())
            return;
        std::vector<PendingDispel> const queue = std::move(_dispels);
        _dispels.clear();
        for (PendingDispel const& ev : queue)
        {
            auto it = _pains.find(ev.carrier);
            if (it == _pains.end())
                continue;
            uint32 const stacks = std::max<uint32>(it->second, ev.stacks);
            _pains.erase(it);
            Player* carrier = PlayerOf(ev.carrier);
            if (!carrier)
                continue;
            std::vector<Player*> players;
            std::vector<PlayerPoint> const points = FightPoints(carrier, players);
            std::size_t const self = std::size_t(std::find(players.begin(), players.end(), carrier)
                - players.begin());
            float const toMagister = carrier->GetExactDist2d(me);
            DispelVerdict const v = Dispel(_heroic, _shape.Phase(), toMagister, points, self);
            Player* to = v.to ? players[*v.to] : nullptr;
            Player* by = ev.dispeller ? ObjectAccessor::GetPlayer(*me, ev.dispeller) : nullptr;
            Doubled const doubled = Double(stacks);
            switch (v.kind)
            {
                case DispelKind::End:
                    carrier->CastSpell(carrier, SPELL_PAIN_END, true);
                    ++_ends;
                    break;
                case DispelKind::Jump:
                    ApplyPain(to, stacks, carrier);
                    ++_jumps;
                    break;
                case DispelKind::JumpDouble:
                    ApplyPain(to, doubled.stacks, carrier);
                    ++_jumps;
                    break;
                case DispelKind::BackDouble:
                    ApplyPain(carrier, doubled.stacks, carrier);
                    break;
            }
            if (doubled.ceilingHit && (v.kind == DispelKind::JumpDouble || v.kind == DispelKind::BackDouble))
                Log("pain-ceiling", Acore::StringFormat("stacks={} (rule 48: the technical ceiling)",
                    doubled.stacks));
            Log("dispel", Acore::StringFormat("carrier={} by={} self={} verdict={} to={} stacks={} magister={:.1f} "
                "phase={} pains={}", carrier->GetName(), by ? by->GetName() : std::string("-"), by == carrier ? 1 : 0,
                DispelKindName(v.kind), to ? to->GetName() : std::string("-"),
                v.kind == DispelKind::JumpDouble || v.kind == DispelKind::BackDouble ? doubled.stacks : stacks,
                toMagister, PhaseName(_shape.Phase()), _pains.size()));
        }
        SyncJobs();
    }

    // MK3: every 12 s from the pull.
    void UpdateSpread()
    {
        if (!_spreadDue || _clockMs < _spreadDue)
            return;
        _spreadDue = NextDue(_spreadDue, Tune::kSpreadEveryMs, _clockMs);
        FireSpread();
    }

    void FireSpread()
    {
        if (_pains.empty())
            return;
        std::vector<Player*> players;
        std::vector<PlayerPoint> const points = FightPoints(nullptr, players);
        auto const copies = SpreadCopies(points, Tune::kSpreadYd(_heroic));
        for (auto const& [from, to] : copies)
            ApplyPain(players[to], 1, players[from]);
        _spreadCopies += uint32(copies.size());
        Log("spread", Acore::StringFormat("copies={} pains={} radius={:.0f}", copies.size(), _pains.size(),
            Tune::kSpreadYd(_heroic)));
    }

    // Rule 25: the ledger against the auras every second (a Pain gone without a dispel is put back; a carrier who died
    // or left loses it), the shape aura, the Shade's look, and the bots' jobs.
    void Reassert(uint32 diff)
    {
        _reassertMs += diff;
        if (_reassertMs < Tune::kReassertMs)
            return;
        _reassertMs = 0;
        for (auto it = _pains.begin(); it != _pains.end();)
        {
            Player* player = PlayerOf(it->first);
            if (!player)
            {
                Log("pain-gone", "the carrier died or left");
                it = _pains.erase(it);
                continue;
            }
            uint32 const have = DungeonKit::Stacks(player, SPELL_PAIN, me->GetGUID());
            if (have != it->second)
            {
                DungeonKit::AddStacks(player, SPELL_PAIN, int32(it->second) - int32(have), me,
                    Tune::kPainStackCeiling);
                if (!have)
                    Log("pain-reasserted", Acore::StringFormat("carrier={} stacks={} (removed without a dispel)",
                        player->GetName(), it->second));
            }
            ++it;
        }
        SetShapeAura(_shape.Current());
        if (Creature* shade = Shade())
            if (!shade->HasAura(SPELL_SHADOWFORM))
                shade->CastSpell(shade, SPELL_SHADOWFORM, true);
        SyncJobs();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MK8 heroic: Body and Shade
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateSplit()
    {
        if (!_heroic || _shape.IsSplit() || !me->HealthBelowPct(int32(Tune::kSplitPct)))
            return;
        Split();
    }

    void Split()
    {
        if (_bar.spell)
            StopOwnBar("split");
        _shape.Split(_clockMs);
        SetShapeAura(Shape::Magister);
        Talk(YELL_SPLIT);
        me->StopMoving();
        me->SetControlled(true, UNIT_STATE_ROOT);      // he holds his spot (D7 question 1)
        _rooted = true;
        _mBeats.Clear();
        _mBeats.mendDue = _clockMs + Tune::kMendFirstMs;
        _sBeats.EnterShade(_clockMs);
        Creature* shade = SummonShade();
        Mechanic::SetPhase(me, kPhaseSplit);
        Describe();
        SyncJobs();
        Log("split", Acore::StringFormat("shade={} pains={}", shade ? 1 : 0, _pains.size()));
    }

    // The Shade 25 yd from him (KalendrisLogic.h ShadeSpot; ground within 4 yd of his height and in his sight), its
    // pool built with the Shade first (the death tick kills it before him) at his health now.
    Creature* SummonShade()
    {
        Map* map = me->GetMap();
        float const z0 = me->GetPositionZ();
        auto ok = [this, map, z0](Vec2 s)
        {
            float const z = map->GetHeight(me->GetPhaseMask(), s.x, s.y, z0 + kHeightSearchYd);
            return z > INVALID_HEIGHT && std::fabs(z - z0) <= kHeightBandYd && me->IsWithinLOS(s.x, s.y, z + 2.f);
        };
        std::optional<Vec2> spot = ShadeSpot(DungeonKit::PlaneOf(me), ok);
        if (!spot)
        {
            spot = AtBearing(kSpawn.XY(), 270.f, Tune::kShadeYd);      // NAVMESH: 28 yd clear from his spawn
            Log("shade-spot-fallback", Acore::StringFormat("at={:.1f},{:.1f}", spot->x, spot->y));
        }
        float z = map->GetHeight(me->GetPhaseMask(), spot->x, spot->y, z0 + kHeightSearchYd);
        if (z <= INVALID_HEIGHT)
            z = kFloorZ;
        float const facing = DungeonKit::BearingTo(*spot, DungeonKit::PlaneOf(me));
        Creature* shade = me->SummonCreature(NPC_SHADE, spot->x, spot->y, z, facing, TEMPSUMMON_MANUAL_DESPAWN);
        if (!shade)
        {
            Log("shade-failed", "the summon was refused");
            return nullptr;
        }
        _shadeGuid = shade->GetGUID();
        _shadeMissingMs = 0;
        BuildPool(shade);
        shade->CastSpell(shade, SPELL_TRADE_LOOK, true);
        return shade;
    }

    void BuildPool(Creature* shade)
    {
        float const pct = me->GetHealthPct();
        _pool = DungeonKit::SharedHealthPool(PoolSpec(me->GetMaxHealth()));    // his max, whatever the Shade's row
        _pool.Add(shade);
        _pool.Add(me);
        _pool.Engage(me);           // both members full for this tick
        uint32 lost = uint32(float(me->GetMaxHealth()) * (100.f - pct) / 100.f);
        if (lost >= me->GetMaxHealth())
            lost = me->GetMaxHealth() - 1;
        if (lost)
        {
            uint32 damage = lost;
            _pool.DamageTaken(me, nullptr, damage, SPELL_DIRECT_DAMAGE);
            if (damage && damage < me->GetHealth())
                me->SetHealth(me->GetHealth() - damage);
        }
        _pool.Update(me);
        _pool.Update(shade);
        Log("pool", Acore::StringFormat("pct={:.1f} pool={}/{}", pct, _pool.Current(), _pool.Max()));
    }

    void UpdateShade(uint32 diff)
    {
        if (!_shape.IsSplit())
            return;
        Creature* shade = Shade();
        if (!shade || !shade->IsAlive())
        {
            if (_pool.Dead())
                return;
            _shadeMissingMs += diff;
            if (_shadeMissingMs >= Tune::kShadeMissingMs)
            {
                _shadeBar = Bar();
                Log("shade-missing", "the Shade stands again");
                SummonShade();
            }
            return;
        }
        ShadowBeats(_sBeats, shade);
        if (_sBeats.tradeBarAt && _clockMs >= _sBeats.tradeBarAt && !_shadeBar.spell
            && !shade->HasUnitState(UNIT_STATE_CASTING) && _clockMs >= _shadeRetryAt)
        {
            SpellCastResult const result = shade->CastSpell(shade, SPELL_TRADE_BAR, kBarCastFlags);
            if (result != SPELL_CAST_OK)
            {
                _shadeRetryAt = _clockMs + Tune::kRetryMs;
                Log("trade-refused", Acore::StringFormat("result={}", uint32(result)));
                return;
            }
            _shadeBar = Bar{ BarKind::Trade, SPELL_TRADE_BAR, shade->GetGUID(), _clockMs, Tune::kTradeCastMs };
            _sBeats.tradeBarAt = 0;
        }
    }

    // MK8: the two trade places, a blink at each end; the next trade 25 s on.
    void Trade(char const* why)
    {
        Creature* shade = Shade();
        _sBeats.tradeBarAt = _clockMs + Tune::kTradeEveryMs - Tune::kTradeCastMs;
        if (!shade || !shade->IsAlive())
            return;
        Position const at = me->GetPosition();
        Position const shadeAt = shade->GetPosition();
        me->CastSpell(me, SPELL_TRADE_LOOK, true);
        shade->CastSpell(shade, SPELL_TRADE_LOOK, true);
        me->NearTeleportTo(shadeAt.GetPositionX(), shadeAt.GetPositionY(), shadeAt.GetPositionZ(),
            me->GetOrientation());
        shade->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), shade->GetOrientation());
        me->CastSpell(me, SPELL_TRADE_LOOK, true);
        shade->CastSpell(shade, SPELL_TRADE_LOOK, true);
        ++_trades;
        Log("trade", Acore::StringFormat("n={} why={} dist={:.1f}", _trades, why, at.GetExactDist2d(&shadeAt)));
    }

    // From the Shade's AI.
    void OnShadeCast(Creature* shade, SpellInfo const* spell)
    {
        if (!spell || !_shadeBar.spell || spell->Id != _shadeBar.spell || _shadeBar.kind == BarKind::Flay)
            return;
        Bar const bar = _shadeBar;
        _shadeBar = Bar();
        Resolve(bar, shade);
    }

    void OnShadeFailed(SpellInfo const* spell)
    {
        if (!spell || !_shadeBar.spell || spell->Id != _shadeBar.spell)
            return;
        Bar const bar = _shadeBar;
        _shadeBar = Bar();
        Log("shade-bar-stopped", Acore::StringFormat("spell={}", spell->Id));
        if (bar.kind == BarKind::Trade)
            Trade("bar-stopped");
    }

    void ShadeDamageTaken(Creature* shade, Unit* attacker, uint32& damage, DamageEffectType type)
    {
        _pool.DamageTaken(shade, attacker, damage, type);
    }

    void ShadeHealReceived(Creature* shade, Unit* healer, uint32& heal)
    {
        _pool.HealReceived(shade, healer, heal);
    }

    void ShadeTick(Creature* shade)
    {
        _pool.Update(shade);
    }

    bool OwnsShade(Creature const* shade) const
    {
        return me->IsEngaged() && _shape.IsSplit() && shade && shade->GetGUID() == _shadeGuid;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots' jobs (SP "Bots") and the boss data
    // ----------------------------------------------------------------------------------------------------------------

    // The ranged Spread while any Pain lives; a 15 yd run-out on each carrier while a cleanse can end it (normal
    // always, heroic in his own shape before 75%); heroic from 75% the carriers' walk into 8 yd of him.
    void SyncJobs()
    {
        if (!me->IsEngaged())
            return;
        bool const anyPain = !_pains.empty();
        if (anyPain && !_spread)
        {
            BossMechanics::Eligibility ranged;
            ranged.roles = BossMechanics::Role::Ranged | BossMechanics::Role::Healer;
            MechanicRef ref = Mechanic::Spread(me, Tune::kSpreadYd(_heroic), Ms(Tune::kJobWarnMs));
            ref.Persistent(Ms(Tune::kJobMs), Ms(Tune::kJobTickMs)).Eligible(ranged).NoFillTimer().Within(_bounds)
                .Tag(kTagPainSpread);
            _spread = ref.Handle();
        }
        else if (!anyPain && _spread)
        {
            Mechanic::Cancel(me, _spread);
            _spread = MechanicHandle();
        }

        bool const runOuts = !_shape.IsSplit() && (!_heroic || _shape.Current() == Shape::Magister);
        for (auto it = _runOuts.begin(); it != _runOuts.end();)
        {
            if (runOuts && _pains.count(it->first))
            {
                ++it;
                continue;
            }
            Mechanic::Cancel(me, it->second);
            it = _runOuts.erase(it);
        }
        if (runOuts)
            for (auto const& [guid, stacks] : _pains)
            {
                if (_runOuts.count(guid))
                    continue;
                Player* carrier = PlayerOf(guid);
                if (!carrier)
                    continue;
                MechanicRef ref = Mechanic::RunOut(me, carrier, Tune::kRunOutYd, Ms(Tune::kJobWarnMs));
                ref.Persistent(Ms(Tune::kJobMs), Ms(Tune::kJobTickMs)).NoFillTimer().Within(_bounds)
                    .Tag(kTagPainRunOut);
                if (MechanicHandle const h = ref.Handle())
                    _runOuts[guid] = h;
            }

        bool const walk = _shape.IsSplit() && anyPain;
        if (walk && !_walk)
        {
            BossMechanics::Eligibility carriers;
            carriers.auraSpell = SPELL_PAIN;
            carriers.minStacks = 1;
            MechanicRef ref = Mechanic::Stack(me, BossMechanics::Anchor(me), Tune::kWalkYd, Ms(Tune::kJobWarnMs));
            ref.Persistent(Ms(Tune::kJobMs), Ms(Tune::kJobTickMs)).Eligible(carriers).NoFillTimer().Within(_bounds)
                .Tag(kTagPainWalk);
            _walk = ref.Handle();
        }
        else if (!walk && _walk)
        {
            Mechanic::Cancel(me, _walk);
            _walk = MechanicHandle();
        }
    }

    void Describe()
    {
        using BossMechanics::Condition;
        BossMechanics::Descriptor d;
        d.interrupts.emplace_back(NPC_MAGISTER, SPELL_MEND, kKickMend, Ms(Tune::kMendEveryMs));
        Condition const spaced = Condition::Not(Condition::NearPlayerLacking(SPELL_PAIN, Tune::kJumpYd));
        if (!_heroic)
            d.dispels.emplace_back(SPELL_PAIN, kDispelPain, false, Ms(0), spaced);
        else
        {
            d.dispels.emplace_back(SPELL_PAIN, kDispelPain, false, Ms(0), Condition::AnyOf({
                Condition::AllOf({ Condition::Phase(kPhaseMagister), spaced }),
                Condition::AllOf({ Condition::Phase(kPhaseSplit),
                    Condition::NearUnit(NPC_MAGISTER, Tune::kEndNearMagisterYd) }) }));
            d.targets.emplace_back(NPC_MAGISTER, kBodyTargetPriority, BossMechanics::Who::Weapon);
            d.targets.emplace_back(NPC_SHADE, kBodyTargetPriority, BossMechanics::Who::Spell);
        }
        Mechanic::Describe(me, std::move(d));
        Mechanic::SetPhase(me, PhaseId(_shape.Phase()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul kalendris` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Shape,
        Pain,
        Spread,
        Dispel,
        Blast,
        Mend,
        Flay,
        Split,
        Trade,
    };

    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!me->IsEngaged())
            return "Kalendris must be in combat (the picks read his threat list).";
        Player* forced = CountsAsPlayer(who) ? who : nullptr;
        switch (mechanic)
        {
            case TestMechanic::Shape:
                if (_shape.IsSplit())
                    return "He is split (heroic below 75%): no more shapes.";
                EnterShape(_shape.Switch(_clockMs), true);
                break;
            case TestMechanic::Pain:
                if (forced)
                {
                    ApplyPain(forced, 1, me);
                    ++_painsCast;
                    Log("pain", Acore::StringFormat("by=test target={} pains={}", forced->GetName(), _pains.size()));
                }
                else
                    CastPain(me);
                break;
            case TestMechanic::Spread:
                FireSpread();
                break;
            case TestMechanic::Dispel:
                if (!forced || !_pains.count(forced->GetGUID()))
                    return "Select a player who carries his Pain.";
                forced->RemoveAurasDueToSpell(SPELL_PAIN, me->GetGUID(), 0, AURA_REMOVE_BY_ENEMY_SPELL);
                QueueDispel(forced->GetGUID(), _pains[forced->GetGUID()], forced->GetGUID());
                break;
            case TestMechanic::Blast:
            case TestMechanic::Mend:
            case TestMechanic::Flay:
            {
                if (_bar.spell || me->HasUnitState(UNIT_STATE_CASTING))
                    return "He is casting already.";
                bool const ok = mechanic == TestMechanic::Blast ? StartBlast(me, forced)
                    : mechanic == TestMechanic::Mend ? StartMend() : StartFlay(me);
                if (!ok)
                    return "The bar was refused (no target, or the cast failed).";
                break;
            }
            case TestMechanic::Split:
                if (_shape.IsSplit())
                    return "He is split already.";
                Split();
                break;
            case TestMechanic::Trade:
                if (!_shape.IsSplit() || !Shade())
                    return "There is no Shade (split first).";
                Trade("test");
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} phase={} shifts={} pains={} cast={} spreads={} jumps={} "
            "ends={} blasts={} flays={} mends={} kicks={} trades={} pool={} next-shape={}s", _clockMs / 1000,
            _heroic ? 1 : 0, me->GetHealthPct(), PhaseName(_shape.Phase()), _shape.Shifts(), _pains.size(),
            _painsCast, _spreadCopies, _jumps, _ends, _blasts, _flays, _mendsLanded, _kicks, _trades,
            _pool.Engaged() ? 1 : 0, _shape.IsSplit() || _shape.EndsAt() < _clockMs ? 0
            : (_shape.EndsAt() - _clockMs) / 1000);
    }

private:
    static DungeonKit::SharedHealthPoolSpec PoolSpec(uint32 maxHealth)
    {
        DungeonKit::SharedHealthPoolSpec spec;
        spec.maxHealth = maxHealth;
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        return spec;
    }

    void UpdateOutOfCombat(uint32 diff)
    {
        if (_oocChanneled || !me->IsAlive())
            return;
        _oocMs += diff;
        if (_oocMs < Tune::kOocChannelMs)
            return;
        _oocChanneled = true;       // stock row 6: once, 10 s after a reset
        me->CastSpell(me, SPELL_DARK_CHANNELING, false);
    }

    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    Creature* Shade() const
    {
        if (!_shadeGuid)
            return nullptr;
        return ObjectAccessor::GetCreature(*me, _shadeGuid);
    }

    Player* PlayerOf(ObjectGuid guid) const
    {
        Player* player = guid ? ObjectAccessor::GetPlayer(*me, guid) : nullptr;
        return CountsAsPlayer(player) && player->IsInMap(me) ? player : nullptr;
    }

    // The players on his threat list standing in his hall (rule 5).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(me)
                && _floor.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    // The fight's players as plain points (KalendrisLogic.h), `extra` added when it is not among them (a carrier
    // off the threat list). `players` holds the same order.
    std::vector<PlayerPoint> FightPoints(Player* extra, std::vector<Player*>& players) const
    {
        players = FightPlayers();
        if (extra && std::find(players.begin(), players.end(), extra) == players.end())
            players.push_back(extra);
        std::vector<PlayerPoint> points;
        for (Player* player : players)
            points.push_back({ player->GetGUID().GetRawValue(), DungeonKit::PlaneOf(player), player->GetPositionZ(),
                _pains.count(player->GetGUID()) != 0 });
        return points;
    }

    // A random fight player (the tank included unless `nonTank`); rule 46: not `avoid` while anyone else qualifies.
    Player* PickFight(ObjectGuid avoid, bool nonTank) const
    {
        std::vector<Player*> all = FightPlayers();
        std::vector<Player*> pool;
        for (Player* player : all)
            if (player->GetGUID() != avoid && (!nonTank || player != me->GetVictim()))
                pool.push_back(player);
        if (pool.empty())
            pool = all;
        if (pool.empty())
            return nullptr;
        return pool[urand(0, uint32(pool.size()) - 1)];
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        _live.push_back(handle);
        if (_live.size() > 64)      // the oldest hits resolved long ago
            _live.erase(_live.begin(), _live.begin() + 32);
    }

    // RB-1: every aura, shape, unit, latch and clock of a pull, in one place (reset, evade, death, a new pull). On a
    // death the Shade is BossAI's (summons) and the pool is left to finish its death tick.
    void Cleanup(bool full = true)
    {
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        for (MechanicHandle* handle : { &_spread, &_walk })
        {
            if (*handle)
                Mechanic::Cancel(me, *handle);
            *handle = MechanicHandle();
        }
        for (auto const& [guid, handle] : _runOuts)
            Mechanic::Cancel(me, handle);
        _runOuts.clear();
        for (uint32 spell : { uint32(SPELL_SHADOWFORM), uint32(SPELL_MAGISTER) })
            me->RemoveAurasDueToSpell(spell);
        if (instance)
        {
            instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_PAIN);
            instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_MIND_FLAY);
        }
        if (_rooted)
        {
            me->SetControlled(false, UNIT_STATE_ROOT);
            _rooted = false;
        }
        if (full)
        {
            if (Creature* shade = Shade())
                shade->DespawnOrUnsummon();
            _pool = DungeonKit::SharedHealthPool(PoolSpec(0));
        }
        _shadeGuid.Clear();
        _pains.clear();
        _dispels.clear();
        _shape = ShapeClock();
        _mBeats.Clear();
        _sBeats.Clear();
        _bar = Bar();
        _shadeBar = Bar();
        _lastBlastTarget.Clear();
        _clockMs = 0;
        _spreadDue = 0;
        _shiftRetryAt = 0;
        _beatRetryAt = 0;
        _shadeRetryAt = 0;
        _painsYellAt = 0;
        _reassertMs = 0;
        _shadeMissingMs = 0;
        _painsCast = 0;
        _spreadCopies = 0;
        _jumps = 0;
        _ends = 0;
        _blasts = 0;
        _flays = 0;
        _mendsLanded = 0;
        _kicks = 0;
        _trades = 0;
        _selfInterrupt = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena const _floor;
    BossMechanics::SpotBounds const _bounds;
    DungeonKit::SharedHealthPool _pool;
    ShapeClock _shape;
    Beats _mBeats;                  // his (pre-split: the shape's; split: Mend)
    Beats _sBeats;                  // the Shade's (split)
    Bar _bar;
    Bar _shadeBar;
    std::map<ObjectGuid, uint32> _pains;            // MK2 the ledger: carrier -> stacks
    std::vector<PendingDispel> _dispels;
    std::map<ObjectGuid, MechanicHandle> _runOuts;
    std::vector<MechanicHandle> _live;
    MechanicHandle _spread;
    MechanicHandle _walk;
    ObjectGuid _shadeGuid;
    ObjectGuid _lastBlastTarget;
    uint64 _clockMs = 0;            // ms since the pull: every timer of the fight
    uint64 _spreadDue = 0;
    uint64 _shiftRetryAt = 0;
    uint64 _beatRetryAt = 0;
    uint64 _shadeRetryAt = 0;
    uint64 _painsYellAt = 0;
    uint32 _reassertMs = 0;
    uint32 _shadeMissingMs = 0;
    uint32 _oocMs = 0;
    uint32 _painsCast = 0;
    uint32 _spreadCopies = 0;
    uint32 _jumps = 0;
    uint32 _ends = 0;
    uint32 _blasts = 0;
    uint32 _flays = 0;
    uint32 _mendsLanded = 0;
    uint32 _kicks = 0;
    uint32 _trades = 0;
    bool _heroic = false;
    bool _selfInterrupt = false;
    bool _rooted = false;
    bool _oocChanneled = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// The Shade of Kalendris (301670), heroic from 75%: rooted, passive, never melees; every hit and heal goes through his
// pool; its casts are his script's (the callbacks go back to him). Despawned with his summons (reset, evade, death).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_dm_shade_of_kalendris : public ScriptedAI
{
    explicit npc_dm_shade_of_kalendris(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }      // his evade despawns it

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        if (boss_magister_kalendris_rework* boss = Boss())
            boss->ShadeDamageTaken(me, attacker, damage, type);
    }

    void HealReceived(Unit* healer, uint32& heal) override
    {
        if (boss_magister_kalendris_rework* boss = Boss())
            boss->ShadeHealReceived(me, healer, heal);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (boss_magister_kalendris_rework* boss = Boss())
            boss->OnShadeCast(me, spell);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (boss_magister_kalendris_rework* boss = Boss())
            boss->OnShadeFailed(spell);
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick
        boss_magister_kalendris_rework* boss = Boss();
        if (!boss)
        {
            me->DespawnOrUnsummon();    // an orphan (his fight is over)
            return;
        }
        boss->ShadeTick(me);
    }

private:
    boss_magister_kalendris_rework* Boss() const
    {
        boss_magister_kalendris_rework* boss = boss_magister_kalendris_rework::Of(me);
        return boss && boss->OwnsShade(me) ? boss : nullptr;
    }
};

// MK4 Shadow Word: Pain 217724: a dispel takes every stack at once and hands the carrier to his script (the jump,
// the end, the heroic doubling), on its next update. The tick is the kit's spell_dungeon_refflat_periodic (bound
// beside this one). A Pain removed any other way is put back by his ledger.
class spell_dm_kalendris_pain : public AuraScript
{
    PrepareAuraScript(spell_dm_kalendris_pain);

    void TakeEveryStack(DispelInfo* dispelInfo)
    {
        _stacks = GetStackAmount();
        dispelInfo->SetRemovedCharges(std::max<uint8>(1, _stacks));
    }

    void AfterDispelled(DispelInfo* dispelInfo)
    {
        Unit* owner = GetUnitOwner();
        Player* carrier = owner ? owner->ToPlayer() : nullptr;
        if (!carrier)
            return;
        Unit* dispeller = dispelInfo ? dispelInfo->GetDispeller() : nullptr;
        if (boss_magister_kalendris_rework* boss = boss_magister_kalendris_rework::Of(carrier))
            boss->QueueDispel(carrier->GetGUID(), _stacks, dispeller ? dispeller->GetGUID() : ObjectGuid::Empty);
    }

    void Register() override
    {
        OnDispel += AuraDispelFn(spell_dm_kalendris_pain::TakeEveryStack);
        AfterDispel += AuraDispelFn(spell_dm_kalendris_pain::AfterDispelled);
    }

    uint8 _stacks = 1;
};

namespace
{
    boss_magister_kalendris_rework* FindKalendrisAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_MAGISTER);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_magister_kalendris_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Kalendris is not running boss_magister_kalendris_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_magister_kalendris_rework::TestMechanic mechanic, char const* what)
    {
        boss_magister_kalendris_rework* ai = FindKalendrisAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Kalendris: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    using Test = boss_magister_kalendris_rework::TestMechanic;

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_MAGISTER, BOSS_KALENDRIS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_magister_kalendris_rework* ai = FindKalendrisAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Kalendris: {}", ai->TestState());
        return true;
    }

    bool HandleShape(ChatHandler* handler)
    {
        return Fire(handler, Test::Shape, "the shape change (MK1, now)");
    }

    bool HandlePain(ChatHandler* handler)
    {
        return Fire(handler, Test::Pain, "Shadow Word: Pain (MK2: the selected player, else random)");
    }

    bool HandleSpread(ChatHandler* handler)
    {
        return Fire(handler, Test::Spread, "the spread (MK3, now)");
    }

    bool HandleDispel(ChatHandler* handler)
    {
        return Fire(handler, Test::Dispel, "a dispel of the selected carrier's Pain (MK4)");
    }

    bool HandleBlast(ChatHandler* handler)
    {
        return Fire(handler, Test::Blast, "Mind Blast (MK5: the 2.5 s bar on the selected player, else random)");
    }

    bool HandleMend(ChatHandler* handler)
    {
        return Fire(handler, Test::Mend, "Mend the Shade (MK6: the 3 s bar)");
    }

    bool HandleFlay(ChatHandler* handler)
    {
        return Fire(handler, Test::Flay, "Mind Flay (MK7: the 3 s channel on his tank)");
    }

    bool HandleSplit(ChatHandler* handler)
    {
        return Fire(handler, Test::Split, "Body and Shade (MK8, now, any difficulty)");
    }

    bool HandleTrade(ChatHandler* handler)
    {
        return Fire(handler, Test::Trade, "the trade of places (MK8, now)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "shape",  HandleShape,  SEC_GAMEMASTER, Console::No },
            { "pain",   HandlePain,   SEC_GAMEMASTER, Console::No },
            { "spread", HandleSpread, SEC_GAMEMASTER, Console::No },
            { "dispel", HandleDispel, SEC_GAMEMASTER, Console::No },
            { "blast",  HandleBlast,  SEC_GAMEMASTER, Console::No },
            { "mend",   HandleMend,   SEC_GAMEMASTER, Console::No },
            { "flay",   HandleFlay,   SEC_GAMEMASTER, Console::No },
            { "split",  HandleSplit,  SEC_GAMEMASTER, Console::No },
            { "trade",  HandleTrade,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_magister_kalendris_rework()
{
    RegisterDungeonReworkCreatureAI(boss_magister_kalendris_rework, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_dm_shade_of_kalendris, DireMaulRework::kInstanceScriptName);
    RegisterSpellScript(spell_dm_kalendris_pain);
    DireMaulTest::RegisterBoss("kalendris", TestCommands());
}
