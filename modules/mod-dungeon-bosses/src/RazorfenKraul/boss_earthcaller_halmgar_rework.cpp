/*
 * mod-dungeon-bosses, Razorfen Kraul D5: Earthcaller Halmgar (4842), the 30% rare, "the Rumbler's keeper". Build spec
 * docs/dungeons/razorfen-kraul-rework.md "Earthcaller Halmgar (rare)" (S:721-780); handoff section 3.5 D5 digest, 3.6,
 * 3.8, 3.9 row 6, section 7 #12 A, #17 A, #21 A, #33 A and section 10. A light slot: the Stone Rumbler is the fight and
 * Halmgar points it. WP-S0's shell (the slot, the arena leash, the pull line, NoAssist, the saved roll's despawn) is
 * kept as it shipped; bound by apps/dbc-tools source/npcs/razorfen_kraul/earthcaller_halmgar.py. The roll is the
 * instance's (DATA_HALMGAR_ROLL, rolled once per instance and saved): his Reset() and respawn read it and send him away
 * when it is absent; he never rolls. Pure rules and numbers: HalmgarLogic.h.
 *
 *   Totems       from 6 s, every 12 s, an Earthbind Totem (301890) at a random player's feet, the tank included
 *                (heroic two totems under two players). Each totem has a yellow 8 yd slow area (a PuddleField: 50%,
 *                heroic 70%, re-applied every 0.5 s to everyone inside) until it is killed or slammed.
 *   Ground Slam  the Stone Rumbler (301889) turns to the totem and winds up (a visible bar: 3 s, heroic 4 s: s7 #21 A),
 *                then an 8 yd Circle on the totem's spot lands: 40% (heroic 60%) of the reference row, the tank row on
 *                the tank, and Weakened (registry tag 802). Heroic: the second totem's slam comes 2 s after the first
 *                (a 2 s bar that starts when the first lands); a slam that lands on a LIVING totem makes the
 *                Rumbler 15% stronger (melee, compounding, no design cap; rule 48's technical ceiling 40, logged)
 *                and bigger up to 2x its base scale (the visual cap keeps its melee reach nominal). A Rumbler kill
 *                resets the growth (user ruling R-1-B Q1 C).
 *   The Rumbler  summoned out of combat (the watch keeps one up), dies with Halmgar, resummoned 5 s after its own death
 *                (a death cancels its pending slams: their circles, areas and totems lapse). Never a kill target.
 *                Its own arena guard (the kit's leash) keeps it off the rim drops; it leaves if Halmgar is gone.
 *   Lightning Bolt  stock, kept: a 3 s bar at his victim every 3 to 3.5 s (a copy of 9532; not kickable: no
 *                interrupt list here), 5% (heroic 8%) of the reference row through the registry on landing.
 *   Flee at 15% is removed (the S0 rev dropped the SmartAI).
 *
 * Boss data: kill order the totem (priority 5, ranged only: it stands in the slam circle and the slow area, as
 * Uldaman's Magma Totem), Halmgar; the Rumbler is on the ignore list. No
 * interrupt or dispel list; the registry's Circle (slam) is the bots' warning, the totem's slow area a telegraph-only
 * zone. Every timer runs on the AI's own clock (ms since the pull); one beat at a time (rule 11). Every firing logs one
 * INFO line "razorfen-kraul-build halmgar <mechanic> ... hp=<pct> t=<s>"; `.dbtest kraul halmgar
 * info|state|totem|rumbler` fires one on demand. No text lines (the spec has none).
 * Mirrored stock code (AGENTS.md credit rule): none; the rare's roll hold follows the Wailing Caverns Faerie Dragon
 * (this repo), the totem's rooted passive AI Dire Maul's Lightning Totem.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "HalmgarLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <cmath>
#include <functional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;
using namespace RazorfenKraulHalmgar;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "halmgar";

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    // The exact body, as King Gordok's adds and totems: the template's modifier gives the normal number, the script
    // sets it on every summon (the heroic template is WP-H's: the number does not wait for it).
    void SetCreatureHealth(Creature* creature, uint32 health)
    {
        if (!creature || !health || !creature->IsAlive())
            return;
        creature->SetCreateHealth(health);
        creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
        creature->UpdateMaxHealth();
        creature->SetHealth(creature->GetMaxHealth());
    }

    // His bolt bar (must land: InterruptFlags 0, rule 86: the kit's latch).
    constexpr DungeonKit::BarSpec kBoltBar{ .spell = SPELL_LIGHTNING_BOLT, .tag = BAR_BOLT, .name = "lightning-bolt",
        .kickable = false, .retryMs = Tune::kRetryMs };

    // The Rumbler's wind-up bar of slam `index` (3 s; heroic 4 s, then 2 s).
    DungeonKit::BarSpec SlamBar(bool heroic, uint32 index)
    {
        DungeonKit::BarSpec spec;
        spec.spell = StepOf(heroic, index).spell;
        spec.tag = BAR_SLAM;
        spec.name = "ground-slam";
        spec.kickable = false;
        spec.retryMs = Tune::kRetryMs;
        return spec;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The Stone Rumbler (301889): a melee add that turns and winds up when Halmgar points it at a totem. Its bar is a latch
// of its own (rule 86); the slam itself is Halmgar's registry circle (rule 2: the boss owns every percent hit).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_rfk_stone_rumbler_rework : public ScriptedAI
{
    explicit npc_rfk_stone_rumbler_rework(Creature* creature)
        : ScriptedAI(creature), _arena(HalmgarArena(), LeashOptions("halmgar-rumbler")), _bars(kLogDungeon, kKey)
    {
    }

    void IsSummonedBy(WorldObject* summoner) override
    {
        _boss = summoner ? summoner->GetGUID() : ObjectGuid::Empty;
        if (_baseScale <= 0.f)
            _baseScale = me->GetObjectScale();
    }

    void Reset() override
    {
        _bars.Reset();
        _arena.Reset();
    }

    // Whoever strikes the Rumbler first pulls Halmgar too.
    void JustEngagedWith(Unit* who) override
    {
        ScriptedAI::JustEngagedWith(who);
        _arena.Engage(me);
        if (Creature* boss = Boss())
            if (!boss->IsInCombat() && boss->IsAIEnabled)
                boss->AI()->AttackStart(who);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        _bars.Cancel(me);
        _bars.Reset();
        _arena.Reset();
        ScriptedAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        _bars.Reset();
        _arena.Reset();
        ScriptedAI::JustDied(killer);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellCast(spell);
        _bars.OnSpellCast(me, spell);   // a landed bar needs nothing: the circle is the boss's
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellFailed(spell);
        _bars.OnSpellFailed(me, spell);     // an interrupted bar never cancels the slam: the circle still lands
    }

    // Halmgar's order: turn to `toward` and start the bar. The result is the latch's (Busy, Locked and Refused retry).
    DungeonKit::BarStart StartWindup(WorldObject* toward, DungeonKit::BarSpec const& spec)
    {
        if (!me->IsAlive())
            return DungeonKit::BarStart::Refused;
        if (toward)
        {
            me->StopMoving();
            me->SetFacingToObject(toward);
        }
        return _bars.Start(me, me, spec);
    }

    // Heroic: 15% stronger a living-totem slam (compounding, no design cap, held at rule 48's ceiling) and bigger up
    // to the visual cap (its melee reach stays nominal). A Rumbler kill resets it (the next one starts at 0).
    void SetGrown(uint32 grown)
    {
        if (_baseScale <= 0.f)
            _baseScale = me->GetObjectScale();
        me->SetObjectScale(_baseScale * ScaleMult(grown));
        _grown = grown;
        ApplyGrowthDamage();
    }

    uint32 Grown() const { return _grown; }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);      // rule 29: every boss add, every tick, before UpdateVictim
        _bars.Check(me);                        // a stale bar clears itself (rule 86)
        if (LeaveWithoutHalmgar(diff))
            return;
        if (_grown)
            ApplyGrowthDamage();                // an aura that changed the factor since the last tick (R-1-B m1)
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off Halmgar's room (the rim drops): evading home, the boss re-points it (R-1-B m6)
        if (_bars.Busy(me))
            return;
        DoMeleeAttackIfReady();
    }

private:
    Creature* Boss() const
    {
        return _boss.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, _boss);
    }

    // The main hand's TOTAL_PCT is the engine's aura factor times the growth (GrownDamageFactor). The engine rewrites
    // that modifier from the physical damage-done auras alone whenever one changes (Unit::UpdateDamagePctDoneMods),
    // so the growth is re-derived from the same auras every tick: a debuff neither erases the growth nor is erased.
    void ApplyGrowthDamage()
    {
        float const auras = me->GetTotalAuraMultiplier(SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, [this](AuraEffect const* eff)
        {
            return (eff->GetMiscValue() & SPELL_SCHOOL_MASK_NORMAL)
                && me->CheckAttackFitToAuraRequirement(BASE_ATTACK, eff);
        });
        float const want = GrownDamageFactor(auras, _grown);
        if (std::fabs(me->GetPctModifierValue(UNIT_MOD_DAMAGE_MAINHAND, TOTAL_PCT) - want) > 0.0001f)
            me->SetStatPctModifier(UNIT_MOD_DAMAGE_MAINHAND, TOTAL_PCT, want);
    }

    // Halmgar despawned (a GM despawn or the rare's hold runs no Cleanup, R-1-B n3): his Rumbler goes with him. A
    // dead Halmgar is still found (his corpse) and his own death despawns the set.
    bool LeaveWithoutHalmgar(uint32 diff)
    {
        _ownerMs += diff;
        if (_ownerMs < Tune::kWatchMs)
            return false;
        _ownerMs = 0;
        if (_boss.IsEmpty() || Boss())
            return false;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "rumbler-orphaned", "Halmgar is gone: the Rumbler leaves");
        me->DespawnOrUnsummon();
        return true;
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    ObjectGuid _boss;
    float _baseScale = 0.f;
    uint32 _grown = 0;
    uint32 _ownerMs = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// The Earthbind Totem (301890): rooted, passive, almost no health; Halmgar sets its body, owns its slow area and its
// slam. It only pulses the slow's look.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_rfk_earthbind_totem_rework : public ScriptedAI
{
    explicit npc_rfk_earthbind_totem_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
        _pulseMs = 0;
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);      // rule 29: every boss add, every tick
        _pulseMs += diff;
        if (_pulseMs >= Tune::kSlowPulseMs)
        {
            _pulseMs = 0;
            me->CastSpell(me, SPELL_SLOW_LOOK, true);
        }
    }

private:
    uint32 _pulseMs = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// Earthcaller Halmgar
// ---------------------------------------------------------------------------------------------------------------------
struct boss_earthcaller_halmgar_rework : public BossAI
{
    // One totem of a volley and its slam: the circle, the slow area, the Rumbler's bar and what became of it.
    struct TotemRec
    {
        ObjectGuid totem;
        uint32 puddle = 0;
        uint32 index = 0;
        Position spot;
        MechanicHandle circle;
        uint64 landedAt = 0;
        uint64 barDue = 0;
        uint64 slamAt = 0;
        bool barStarted = false;
        bool killed = false;        // killed before its slam: the slam does not grow the Rumbler
        bool resolved = false;      // the registry resolved its circle (Drain finishes it on the next tick)
        bool fizzled = false;
        uint32 hits = 0;
    };

    enum class TestMechanic : uint8
    {
        Totem,
        Rumbler,
    };

    explicit boss_earthcaller_halmgar_rework(Creature* creature)
        : BossAI(creature, BOSS_HALMGAR), _arena(HalmgarArena(), LeashOptions(kKey)), _bars(kLogDungeon, kKey),
          _slow(Milliseconds(Tune::kSlowTickMs))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        _Reset();
        Cleanup(false);
        _ending = false;
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        HoldAbsentRoll();           // after _Reset: its KillAllEvents cancels a despawn queued before it
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup(true);  // a `.dbtest` firing out of combat may have left something behind; the Rumbler stays
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_HALMGAR;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Describe();
        _now = 0;
        _totemAt = Tune::kFirstTotemMs;
        _boltAt = Tune::kFirstBoltMs;
        OnBossPull(me, kKey);
        if (Creature* rumbler = Rumbler())
        {
            SetCreatureHealth(rumbler, Tune::kRumblerHealth(_heroic));
            if (rumbler->IsAIEnabled)
                rumbler->AI()->AttackStart(who);
        }
        else
            _resummonAt = _now + 1;     // no Rumbler stands: one now
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup(false);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        _ending = true;     // the Rumbler crumbles: its death is nothing to answer
        Log("death", Acore::StringFormat("volleys={} totems={} slams={} kills={} grown={} rumblers={} bolts={} "
            "killer={}", _volleys, _totems, _slams, _totemKills, _grown, _rumblers, _bolts,
            killer ? killer->GetName() : "none"));
        Cleanup(false);
        BossAI::JustDied(killer);
    }

    // The saved roll is the instance's (s7 #17 A): an absent one keeps him away until his slot is DONE. The instance
    // despawns him at his create (a queued despawn _Reset cancels on his first update) and its watch backs this up;
    // this queues it again from Reset(), which also runs when he respawns (CreatureAI::JustRespawned calls Reset).
    void HoldAbsentRoll()
    {
        if (!instance || !me->IsInWorld())
            return;
        uint32 const roll = instance->GetData(RollDataOf(BOSS_HALMGAR));
        if (!RareDespawnNow(roll, SlotState(instance, BOSS_HALMGAR), me->IsAlive(), me->IsInCombat()))
            return;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "roll", "absent (despawned at reset)");
        me->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Summons (W15: one SummonSet; BossAI's list is never used, so no totem is zoned into the fight)
    // ----------------------------------------------------------------------------------------------------------------

    void JustSummoned(Creature* summon) override
    {
        _set.Add(summon);
        if (summon->GetEntry() != NPC_STONE_RUMBLER)
            return;
        _heroic = IsHeroicMap(me);
        _rumbler = summon->GetGUID();
        _resummonAt = 0;
        ++_rumblers;
        SetCreatureHealth(summon, Tune::kRumblerHealth(_heroic));
        if (_grown)
            if (npc_rfk_stone_rumbler_rework* ai = RumblerAI(summon))
                ai->SetGrown(_grown);
        if (me->IsEngaged() && summon->IsAIEnabled)
            if (Unit* victim = me->GetVictim())
                summon->AI()->AttackStart(victim);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        BossAI::SummonedCreatureDies(summon, killer);
        if (_ending)
            return;
        if (summon->GetEntry() == NPC_EARTHBIND_TOTEM)
            TotemGone(summon, true);
        else if (summon->GetEntry() == NPC_STONE_RUMBLER && summon->GetGUID() == _rumbler)
            RumblerDied();
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        _set.Remove(summon->GetGUID());
        if (!_ending && summon->GetEntry() == NPC_EARTHBIND_TOTEM)
            TotemGone(summon, false);
        BossAI::SummonedCreatureDespawn(summon);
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
        RazorfenKraulRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!me->IsInCombat())
            Watch(diff);
        if (auto r = _bars.Check(me))          // every tick, before the gate (rule 86)
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        _now += diff;
        DrainSlams();
        DriveBars();
        _slow.Update(me, diff, [this](Player* player, uint32 /*msInside*/) { Slow(player); });
        KeepRumbler(diff);
        if (_now >= _totemAt)
        {
            _totemAt = NextDue(_totemAt, _now, Tune::kTotemEveryMs);
            Volley();
        }
        if (!_bars.Busy(me) && _now >= _boltAt)
            StartBolt();
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Rumbler
    // ----------------------------------------------------------------------------------------------------------------

    Creature* Rumbler() const
    {
        if (_rumbler.IsEmpty())
            return nullptr;
        Creature* rumbler = ObjectAccessor::GetCreature(*me, _rumbler);
        return rumbler && rumbler->IsAlive() ? rumbler : nullptr;
    }

    static npc_rfk_stone_rumbler_rework* RumblerAI(Creature* rumbler)
    {
        if (!rumbler || !rumbler->IsAIEnabled)
            return nullptr;
        return dynamic_cast<npc_rfk_stone_rumbler_rework*>(rumbler->AI());
    }

    // Out of combat, as today (S:735): the watch keeps one Rumbler up beside him, unless he is rolled away.
    void Watch(uint32 diff)
    {
        if (!me->IsAlive() || !me->IsInWorld() || _ending)
            return;
        _watchMs += diff;
        if (_watchMs < Tune::kWatchMs)
            return;
        _watchMs = 0;
        if (Rumbler())
            return;
        if (instance && RareHidden(instance->GetData(RollDataOf(BOSS_HALMGAR)), SlotState(instance, BOSS_HALMGAR)))
            return;
        SummonRumbler("out of combat");
    }

    bool SummonRumbler(char const* why)
    {
        if (!me->IsAlive() || !me->IsInWorld())
            return false;
        _heroic = IsHeroicMap(me);
        Position const at = me->GetNearPosition(Tune::kSummonDistYd, frand(0.f, 2.f * float(M_PI)));
        Creature* rumbler = me->SummonCreature(NPC_STONE_RUMBLER, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!rumbler)
        {
            Log("rumbler-refused", why);
            return false;
        }
        me->CastSpell(me, SPELL_SUMMON_RUMBLER, true);
        Log("rumbler", Acore::StringFormat("why={} n={} health={} grown={}", why, _rumblers, rumbler->GetMaxHealth(),
            _grown));
        return true;
    }

    // In combat: the resummon is due, and a Rumbler that stands unengaged is pointed at his victim (once a second).
    void KeepRumbler(uint32 diff)
    {
        if (_resummonAt && _now >= _resummonAt && !Rumbler() && !SummonRumbler("resummon"))
            _resummonAt = _now + Tune::kWatchMs;     // refused: try again in a second
        _engageMs += diff;
        if (_engageMs < Tune::kWatchMs)
            return;
        _engageMs = 0;
        if (Creature* rumbler = Rumbler())
            if (!rumbler->IsInCombat() && rumbler->IsAIEnabled)
                if (Unit* victim = me->GetVictim())
                    rumbler->AI()->AttackStart(victim);
    }

    // Kill the Rumbler first and Halmgar calls another after 5 s (S:748). Its pending slams cannot land without it:
    // their circles, areas and totems lapse (designer question 1: the slams it had not yet struck are the kill's gain).
    // A kill also resets the heroic growth (user ruling R-1-B Q1 C): the next Rumbler starts at its base.
    void RumblerDied()
    {
        _rumbler.Clear();
        ++_rumblerDeaths;
        DrainSlams();
        uint32 const lapsed = CancelPending();
        if (me->IsInCombat())
            _resummonAt = ResummonDue(_now);
        uint32 const shed = _grown;
        _grown = GrownAfterRumblerDeath(_grown);
        Log("rumbler-died", Acore::StringFormat("slams-lapsed={} resummon-in={}s grown={} (reset from {})", lapsed,
            Tune::kResummonMs / 1000, _grown, shed));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The totems, the slow and the Ground Slam
    // ----------------------------------------------------------------------------------------------------------------

    // The volley: a totem under each picked player, a circle on it, the Rumbler's bar queued. Heroic: two totems under
    // two players, the slams 2 s apart. No Rumbler (it died, 5 s from its return): nothing to slam, so the volley is
    // skipped.
    void Volley()
    {
        ++_volleys;
        if (!Rumbler())
        {
            Log("volley-skipped", "no Rumbler stands (nothing to slam)");
            return;
        }
        std::vector<Player*> const picks = DungeonKit::PickPlayers(me, RandomPlayerRule(), Tune::kTotems(_heroic));
        if (picks.empty())
        {
            Log("volley-skipped", "nobody to put a totem under");
            return;
        }
        uint32 const count = TotemCount(_heroic, uint32(picks.size()));
        for (uint32 i = 0; i < count; ++i)
            PlaceTotem(picks[i], i);
        DriveBars();    // the first bar starts on the totems' own tick, so it ends on its slam (R-1-B m4)
    }

    void PlaceTotem(Player* under, uint32 index)
    {
        SlamStep const step = StepOf(_heroic, index);
        Position const spot = under->GetPosition();
        Creature* totem = me->SummonCreature(NPC_EARTHBIND_TOTEM, spot, TEMPSUMMON_MANUAL_DESPAWN);
        if (!totem)
        {
            Log("totem-refused", Acore::StringFormat("under={}", under->GetName()));
            return;
        }
        SetCreatureHealth(totem, Tune::kTotemHealth(_heroic));
        totem->CastSpell(totem, SPELL_TOTEM_LAND, true);

        DungeonKit::PuddleSpec area;
        area.radius = Tune::kSlowRadiusYd;
        area.armAfter = Ms(Tune::kSlowArmMs);
        area.life = Milliseconds(0);        // until killed or slammed
        area.merge = false;
        area.color = BossMechanics::Color::Yellow;      // V MARKER_LINGERING: a lingering, harmless zone
        area.fillTimer = false;
        area.tag = TAG_SLOW_AREA;

        TotemRec rec;
        rec.totem = totem->GetGUID();
        rec.puddle = _slow.Add(me, spot, area).id;
        rec.index = index;
        rec.spot = spot;
        rec.landedAt = _now;
        rec.barDue = _now + step.barStartMs;
        rec.slamAt = _now + step.warnMs;

        float const pct = Tune::kSlamPct(_heroic);
        ObjectGuid const guid = rec.totem;
        MechanicRef circle = Mechanic::Circle(me, spot, Tune::kSlamRadiusYd, Ms(step.warnMs));
        circle.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_GROUND_SLAM_HIT).Weakened()
            .Within(FloorBounds(BOSS_HALMGAR)).Tag(TAG_SLAM)
            .OnResolve(OnHalmgar([guid](boss_earthcaller_halmgar_rework& ai, BossMechanics::ResolveResult const& result)
            {
                ai.SlamResolved(guid, result);
            }));
        rec.circle = circle.Handle();
        _recs.push_back(rec);
        ++_totems;
        Log("totem", Acore::StringFormat("n={} index={} under={} tank={} spot=({:.1f}, {:.1f}, {:.1f}) slam-in={}ms "
            "pct={:.0f} circle={} area={} health={}", _totems, index, under->GetName(), IsTank(under) ? 1 : 0,
            spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), step.warnMs, pct, rec.circle ? 1 : 0,
            rec.puddle ? 1 : 0, totem->GetMaxHealth()));
    }

    bool IsTank(Player const* player) const
    {
        Unit const* top = me->GetThreatMgr().GetLastVictim();
        return top && top == player;
    }

    // The slow: a short rider, re-applied every tick to each player inside a totem's area (the PuddleField).
    void Slow(Player* player)
    {
        me->CastSpell(player, _heroic ? SPELL_SLOW_HEROIC : SPELL_SLOW, true);
    }

    // The Rumbler's bars, on the clock (a heroic second one starts when the first slam lands).
    void DriveBars()
    {
        for (TotemRec& rec : _recs)
        {
            if (rec.barStarted || rec.resolved || _now < rec.barDue)
                continue;
            npc_rfk_stone_rumbler_rework* ai = RumblerAI(Rumbler());
            if (!ai || _now >= rec.slamAt)
            {
                rec.barStarted = true;      // too late for a bar, or no Rumbler: the circle lands on its own
                continue;
            }
            DungeonKit::BarSpec const spec = SlamBar(_heroic, rec.index);
            Creature* totem = ObjectAccessor::GetCreature(*me, rec.totem);
            DungeonKit::BarStart const started = ai->StartWindup(totem, spec);
            if (started == DungeonKit::BarStart::Started)
                rec.barStarted = true;
            else if (started == DungeonKit::BarStart::Busy)
                rec.barDue = _now;      // the first bar's last moments: the second starts on the next tick (m4)
            else
                rec.barDue = _now + DungeonKit::BarLatch::RetryMs(spec);
        }
    }

    // The registry resolved the circle (its callback: queue, never register here, rule 11).
    void SlamResolved(ObjectGuid totem, BossMechanics::ResolveResult const& result)
    {
        for (TotemRec& rec : _recs)
            if (rec.totem == totem && !rec.resolved)
            {
                rec.resolved = true;
                rec.fizzled = result.fizzled;
                rec.hits = uint32(result.hits.size());
                rec.circle = MechanicHandle();
                return;
            }
    }

    void DrainSlams()
    {
        for (std::size_t i = 0; i < _recs.size();)
        {
            if (!_recs[i].resolved)
            {
                ++i;
                continue;
            }
            TotemRec const rec = _recs[i];
            _recs.erase(_recs.begin() + i);
            FinishSlam(rec);
        }
    }

    // The slam landed (or fizzled): the look, the growth on a living totem (heroic), the area and the totem gone.
    void FinishSlam(TotemRec const& rec)
    {
        Creature* totem = ObjectAccessor::GetCreature(*me, rec.totem);
        bool const living = !rec.killed && totem && totem->IsAlive();
        _slow.Remove(me, rec.puddle);
        if (rec.fizzled)
        {
            if (totem)
                totem->DespawnOrUnsummon();
            Log("slam-fizzled", Acore::StringFormat("index={}", rec.index));
            return;
        }
        if (living)
        {
            totem->CastSpell(totem, SPELL_SLAM_LOOK, true);
            totem->DespawnOrUnsummon(Ms(1500));
        }
        ++_slams;
        bool const grows = GrowsOnSlam(_heroic, living);
        if (grows)
            Grow();
        Log("slam", Acore::StringFormat("n={} index={} hits={} totem={} grows={} grown={}", _slams, rec.index, rec.hits,
            living ? "alive" : "killed", grows ? 1 : 0, _grown));
    }

    // Heroic: a slam on a living totem makes the Rumbler 15% stronger (S:752; no design cap, a kill resets it), held
    // at rule 48's technical ceiling (logged once a pull when reached).
    void Grow()
    {
        uint32 const before = _grown;
        _grown = GrownAfterSlam(_grown);
        if (_grown == before && !_ceilingLogged)
        {
            _ceilingLogged = true;
            Log("growth-ceiling", Acore::StringFormat("held at {} (the technical ceiling, x{:.0f})", _grown,
                GrowthMult(_grown)));
        }
        if (npc_rfk_stone_rumbler_rework* ai = RumblerAI(Rumbler()))
            ai->SetGrown(_grown);
    }

    // A totem died (killed: the players' reward, no growth under it) or went away.
    void TotemGone(Creature* summon, bool killed)
    {
        for (TotemRec& rec : _recs)
            if (rec.totem == summon->GetGUID() && !rec.killed)
            {
                rec.killed = true;
                _slow.Remove(me, rec.puddle);
                if (killed)
                {
                    ++_totemKills;
                    Log("totem-killed", Acore::StringFormat("index={} after={:.1f}s slam-in={}ms", rec.index,
                        float(_now - rec.landedAt) / 1000.f, rec.slamAt > _now ? rec.slamAt - _now : 0));
                    summon->DespawnOrUnsummon(Ms(2000));
                }
                return;
            }
    }

    // The Rumbler is gone: every slam it had not struck lapses (circle, area, totem).
    uint32 CancelPending()
    {
        uint32 lapsed = 0;
        for (TotemRec const& rec : _recs)
        {
            if (rec.circle)
                Mechanic::Cancel(me, rec.circle);
            _slow.Remove(me, rec.puddle);
            if (Creature* totem = ObjectAccessor::GetCreature(*me, rec.totem))
                totem->DespawnOrUnsummon();
            ++lapsed;
        }
        _recs.clear();
        return lapsed;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lightning Bolt
    // ----------------------------------------------------------------------------------------------------------------

    void StartBolt()
    {
        Unit* victim = me->GetVictim();
        if (!victim || !victim->IsPlayer())
        {
            _boltAt = _now + Tune::kRetryMs;
            return;
        }
        if (_bars.Start(me, victim, kBoltBar) == DungeonKit::BarStart::Started)
            _boltAt = _now + BoltDelayMs(frand(0.f, 1.f));
        else
            _boltAt = _now + DungeonKit::BarLatch::RetryMs(kBoltBar);
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag != BAR_BOLT)
            return;
        if (r.Landed())
        {
            BoltLanded(ObjectGuid(r.target));
            return;
        }
        if (r.retryMs)
            _boltAt = _now + r.retryMs;
    }

    void BoltLanded(ObjectGuid targetGuid)
    {
        Player* target = targetGuid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, targetGuid);
        if (!target || !target->IsAlive() || target->IsGameMaster())
            return;
        DungeonKit::RegistryHitSpec spec;
        spec.pct = Tune::kBoltPct(_heroic);
        spec.tankPct = Tune::kBoltPct(_heroic);
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_LIGHTNING_BOLT_HIT;
        spec.weakened = false;
        spec.tag = TAG_BOLT;
        DungeonKit::RegistryHit(me, GuidSet{ target->GetGUID() }, spec);
        ++_bolts;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots, the clock and the cleanup
    // ----------------------------------------------------------------------------------------------------------------

    // Boss data (Build spec): kill the totem (priority 5, optional on normal), then Halmgar; the Rumbler is never a
    // kill target. The totem is the ranged's (R-1-B m2, Uldaman's Magma Totem): it stands in the middle of the slam
    // circle and the slow area, both avoid shapes, so a melee bot sent at it stalls at the edge or eats the slam. No
    // interrupt, dispel or Soak list.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(uint32(NPC_EARTHBIND_TOTEM), int8(5), BossMechanics::Who::Ranged);
        d.ignores.emplace_back(uint32(NPC_STONE_RUMBLER));
        Mechanic::Describe(me, std::move(d));
    }

    // RB-1: every flag, shape, unit, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    // `keepRumbler`: the pull itself (the Rumbler that stood beside him stays).
    void Cleanup(bool keepRumbler)
    {
        for (TotemRec const& rec : _recs)
            if (rec.circle)
                Mechanic::Cancel(me, rec.circle);
        _recs.clear();
        _slow.Clear(me);
        _bars.Cancel(me);
        _bars.Reset();
        if (!keepRumbler)
        {
            if (me->IsInWorld())
                _set.DespawnAll(me);    // W15: the set is swapped out before the first despawn
            _set.Clear();
            _rumbler.Clear();
            _grown = 0;
            _ceilingLogged = false;
        }
        else if (me->IsInWorld())
            for (Creature* summon : _set.Alive(me))
                if (summon->GetEntry() == NPC_EARTHBIND_TOTEM)
                    summon->DespawnOrUnsummon();
        _resummonAt = 0;
        _now = 0;
        _watchMs = 0;
        _engageMs = 0;
        _totemAt = Tune::kFirstTotemMs;
        _boltAt = Tune::kFirstBoltMs;
        _volleys = 0;
        _totems = 0;
        _slams = 0;
        _totemKills = 0;
        _rumblers = keepRumbler ? _rumblers : 0;
        _rumblerDeaths = 0;
        _bolts = 0;
        _arena.Reset();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest kraul halmgar` entry points
    // ----------------------------------------------------------------------------------------------------------------

    std::string TestFire(TestMechanic mechanic)
    {
        switch (mechanic)
        {
            case TestMechanic::Totem:
                if (!me->IsEngaged())
                    return "Halmgar must be in combat (the picks read his threat list).";
                Volley();
                break;
            case TestMechanic::Rumbler:
                if (Creature* old = Rumbler())
                    old->DespawnOrUnsummon();
                _rumbler.Clear();
                if (!SummonRumbler("test"))
                    return "The Rumbler was refused.";
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} rumbler={} grown={} totems-up={} volleys={} totems={} "
            "slams={} totem-kills={} rumbler-deaths={} bolts={} next-volley={}s", _now / 1000, _heroic ? 1 : 0,
            me->GetHealthPct(), Rumbler() ? 1 : 0, _grown, _recs.size(), _volleys, _totems, _slams, _totemKills,
            _rumblerDeaths, _bolts, _totemAt > _now ? (_totemAt - _now) / 1000 : 0);
    }

private:
    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _now / 1000));
    }

    // Runs `fn(ai, result)` on this boss when the registry calls back, if he is still there. Captures the map and the
    // guid only (a lambda the registry keeps must not hold a Unit*).
    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnHalmgar(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            if (boss_earthcaller_halmgar_rework* ai = From(map, guid))
                fn(*ai, result);
        };
    }

    static boss_earthcaller_halmgar_rework* From(Map* map, ObjectGuid guid)
    {
        if (!map)
            return nullptr;
        Creature* boss = map->GetCreature(guid);
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_earthcaller_halmgar_rework*>(boss->AI());
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    DungeonKit::PuddleField _slow;
    RazorfenKraulKit::SummonSet _set;
    std::vector<TotemRec> _recs;
    ObjectGuid _rumbler;
    uint64 _now = 0;                // ms since the pull: every timer of the fight
    uint64 _totemAt = Tune::kFirstTotemMs;
    uint64 _boltAt = Tune::kFirstBoltMs;
    uint64 _resummonAt = 0;         // 0: none due
    uint32 _watchMs = 0;
    uint32 _engageMs = 0;
    uint32 _grown = 0;
    uint32 _volleys = 0;
    uint32 _totems = 0;
    uint32 _slams = 0;
    uint32 _totemKills = 0;
    uint32 _rumblers = 0;
    uint32 _rumblerDeaths = 0;
    uint32 _bolts = 0;
    bool _heroic = false;
    bool _ending = false;
    bool _ceilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul halmgar <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_earthcaller_halmgar_rework* FindHalmgarAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenKraulTest::FindBoss(handler, NPC_HALMGAR);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_earthcaller_halmgar_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Halmgar is not running boss_earthcaller_halmgar_rework (check the "
                "ScriptName, or `.dbtest kraul spawn halmgar`).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_earthcaller_halmgar_rework::TestMechanic mechanic, char const* what)
    {
        boss_earthcaller_halmgar_rework* ai = FindHalmgarAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Halmgar: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_HALMGAR, BOSS_HALMGAR);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_earthcaller_halmgar_rework* ai = FindHalmgarAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Halmgar: {}", ai->TestState());
        return true;
    }

    bool HandleTotem(ChatHandler* handler)
    {
        return Fire(handler, boss_earthcaller_halmgar_rework::TestMechanic::Totem,
            "a totem volley (an Earthbind Totem under a random player, the Rumbler's wind-up, the 8 yd slam)");
    }

    bool HandleRumbler(ChatHandler* handler)
    {
        return Fire(handler, boss_earthcaller_halmgar_rework::TestMechanic::Rumbler,
            "the Rumbler (the old one goes, a new one is called up beside him)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "totem",   HandleTotem,   SEC_GAMEMASTER, Console::No },
            { "rumbler", HandleRumbler, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_earthcaller_halmgar_rework()
{
    RegisterDungeonReworkCreatureAI(boss_earthcaller_halmgar_rework, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_stone_rumbler_rework, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_earthbind_totem_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("halmgar", TestCommands());
}
