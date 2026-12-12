/*
 * mod-dungeon-bosses, Blackfathom Deeps D5: Lorgus Jett (12902), "the counted shield". Build spec
 * docs/dungeons/blackfathom-deeps-rework.md "Lorgus Jett" (S:775-915, Build spec 877-915; rulings 31 to 35); handoff
 * section 3.5 D5 digest and the kick, dispel and immunity table, 3.6, 3.8, 3.9 row 7, section 7 #18, #25, #29 and
 * section 10. WP-S0's shell (the slot, the arena leash, the pull line, NoAssist, `.dbtest bfd lorgus info`) is kept;
 * bound by apps/dbc-tools source/npcs/blackfathom_deeps/lorgus_jett.py. Pure rules and numbers: LorgusJettLogic.h.
 *
 *   Lightning Shield  he starts shielded: 6 charges (heroic 8, 10, 12, 14 and on, +2 a cycle) shown as stacks on him.
 *                A direct hit (melee, ranged or spell, never periodic) spends one, at most one every 1.5 s for each
 *                attacker (its own gap, D5 Q1 B), and zaps the attacker (a pet's or totem's hit zaps its owner and
 *                shares the owner's gap): 8% of the reference row (the tank row on the tank), 50% more per Static
 *                stack it already carries (at most 3), heroic a flat 15% (T-1 Q1 C), then one more Static (10 s;
 *                normal at most 3, heroic no design cap: the count of the shield's spends). A Magic dispel on him
 *                strips every charge (heroic: half, rounded down). Heroic: the shield lasts 12 s; the charges still
 *                on him are thrown at random players, 50% each (spread round robin), and the shield bursts.
 *   Lightning Bolt  while shielded, a 3 s kickable bar at a random player, the tank included: 20% (heroic 40%) Nature
 *                on landing. Normal back to back (0.5 s apart), heroic every 10 s.
 *   Stormcall Totem  planted about 10 yd from him with every shield (heroic 1, 2, 3, 4 and on); while he is shielded
 *                each standing totem gives him back a charge every 4 s (never above that shield's charges).
 *   Overload     the last charge gone (or the heroic 12 s up): the boss emote, an 8 yd Circle on his spot after a 2 s
 *                warning, 35% (heroic 70%) and Weakened. Heroic: a Grounding Totem is planted with it.
 *   Grounded     after Overload, 8 s of +50% damage taken (none while a Grounding Totem stands) and no casts; then he
 *                recasts the shield (a 3 s kickable bar). A stopped recast gives 4 s more of Grounded, then he tries
 *                again.
 *
 * Boss data: kill order Grounding Totem (3), Stormcall Totem (2), then Lorgus; interrupts Lightning Bolt (2, heroic 3)
 * and the recast (2); purge his Lightning Shield (2); a bot at 2 Static (heroic 6), never the tank, holds every attack
 * on him while the shield is up (BM-B1's BotCondition, rule 104). Every timer runs on the AI's own clock (ms since the
 * pull); every firing logs one INFO line "blackfathom-deeps-build lorgus <mechanic> hp=<pct> t=<s> ...";
 * `.dbtest bfd lorgus info|state|burst|totem|static` fires one on demand.
 * Mirrored stock code (AGENTS.md credit rule): none; the rooted passive totems follow Razorfen Kraul's Earthbind Totem
 * (this repo).
 */

#include "ArenaGuard.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "DungeonKitFlex.h"
#include "LorgusJettLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using namespace LorgusJett;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    constexpr uint64 kNever = std::numeric_limits<uint64>::max();

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    // Rule 86: both bars use the kit's latch. Both are kickable (Nature; nothing of his must land).
    constexpr DungeonKit::BarSpec kBoltBar{ .spell = SPELL_LIGHTNING_BOLT, .tag = BAR_BOLT, .name = "lightning-bolt",
        .kickable = true, .retryMs = Tune::kRetryMs };
    constexpr DungeonKit::BarSpec kRecastBar{ .spell = SPELL_SHIELD_RECAST, .tag = BAR_RECAST, .name = "shield-recast",
        .kickable = true, .retryMs = Tune::kRetryMs };
}

// ---------------------------------------------------------------------------------------------------------------------
// The totems (301940 Stormcall, 301941 Grounding): rooted, passive, no melee. Lorgus sets their bodies and reads them;
// a Stormcall Totem only plays its pulse when he tells it to.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_bfd_lorgus_totem : public ScriptedAI
{
    explicit npc_bfd_lorgus_totem(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: every boss add, every tick
    }
};

struct npc_bfd_stormcall_totem_rework : public npc_bfd_lorgus_totem
{
    explicit npc_bfd_stormcall_totem_rework(Creature* creature) : npc_bfd_lorgus_totem(creature)
    {
    }
};

struct npc_bfd_grounding_totem_rework : public npc_bfd_lorgus_totem
{
    explicit npc_bfd_grounding_totem_rework(Creature* creature) : npc_bfd_lorgus_totem(creature)
    {
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// Lorgus Jett
// ---------------------------------------------------------------------------------------------------------------------
struct boss_lorgus_jett_rework : public BossAI
{
    enum class TestMechanic : uint8
    {
        Burst,
        Totem,
        Static,
    };

    explicit boss_lorgus_jett_rework(Creature* creature)
        : BossAI(creature, SLOT_LORGUS), _arena(ArenaFor(SLOT_LORGUS), LeashOptions(kKey)),
          _bars(kLogDungeon, kKey), _room(ArenaFor(SLOT_LORGUS))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        if (me->IsAlive())
        {
            me->SetFullHealth();    // rule 47 (RB-71)
            // He stands shielded before the pull (the stock out-of-combat buff, the spec's "he starts shielded").
            _heroic = IsHeroicMap(me);
            SetShieldStacks(ShieldCharges(_heroic, 0));
        }
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        _now = 0;
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_LORGUS;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Describe();
        OnBossPull(me, kKey);
        Talk(TEXT_AGGRO);
        _live = true;
        RaiseShield(0, "pull");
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
        Talk(TEXT_DEATH);
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("cycles={} spent={} zaps={} dispels={} "
            "bolts={} bolt-kicks={} recast-kicks={} overloads={} thrown={} totems={} totem-kills={} killer={}",
            _cycle + 1, _spent, _zaps, _dispels, _bolts, _boltKicks, _recastKicks, _overloads, _thrown, _totemsPlanted,
            _totemKills, killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    // A direct hit (melee, ranged or a spell's direct part; never periodic) spends a charge, at most one every 1.5 s
    // for each attacker (its own gap, D5 Q1 B); the zap is queued to the next tick (no registration inside the damage
    // path, rule 11). A pet's or a totem's hit spends it for its owner, on the owner's gap.
    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        if (!_live || _phase != Phase::Shielded || !_charges || !damage || !attacker || attacker == me)
            return;
        if (type != DIRECT_DAMAGE && type != SPELL_DIRECT_DAMAGE)
            return;
        Player* player = attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
        if (!player)
            return;
        auto const last = _lastSpendBy.find(player->GetGUID());
        if (!CanSpend(last != _lastSpendBy.end(), last != _lastSpendBy.end() ? last->second : 0, _now))
            return;
        _lastSpendBy[player->GetGUID()] = _now;
        --_charges;
        ++_spent;
        _zapQueue.push_back(player->GetGUID());
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Summons (one SummonSet per totem kind; BossAI's list is never used, so no totem is zoned into the fight)
    // ----------------------------------------------------------------------------------------------------------------
    void JustSummoned(Creature* summon) override
    {
        if (summon->GetEntry() == NPC_STORMCALL_TOTEM)
            _stormcalls.Add(summon);
        else if (summon->GetEntry() == NPC_GROUNDING_TOTEM)
            _groundings.Add(summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        BossAI::SummonedCreatureDies(summon, killer);
        uint32 const entry = summon->GetEntry();
        if (entry != NPC_STORMCALL_TOTEM && entry != NPC_GROUNDING_TOTEM)
            return;
        ++_totemKills;
        Log(entry == NPC_STORMCALL_TOTEM ? "stormcall-killed" : "grounding-killed", Acore::StringFormat(
            "stormcalls={} groundings={}", _stormcalls.CountAlive(me), _groundings.CountAlive(me)));
        summon->DespawnOrUnsummon(Ms(2000));
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        _stormcalls.Remove(summon->GetGUID());
        _groundings.Remove(summon->GetGUID());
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
        BlackfathomDeepsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))              // every tick, before any gate (rule 86)
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        _now += diff;

        switch (_phase)
        {
            case Phase::Shielded:
                UpdateShielded();
                break;
            case Phase::Bursting:
                UpdateBursting();
                break;
            case Phase::Grounded:
                if (_now >= _groundedEnd)
                    EndGrounded();
                break;
            case Phase::Recasting:
                UpdateRecasting();
                break;
        }
        if (_now >= _reassertAt)
        {
            _reassertAt = _now + Tune::kReassertMs;
            ReassertGrounded();     // rule 25: the script's amount, every second and on every change
        }
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lightning Shield
    // ----------------------------------------------------------------------------------------------------------------

    // Cycle `cycle`'s shield (0: the pull's): its charges, its totems, the clocks.
    void RaiseShield(uint32 cycle, char const* why)
    {
        _cycle = cycle;
        _maxCharges = ShieldCharges(_heroic, cycle);
        _charges = _maxCharges;
        if (ChargesAtCeiling(_heroic, cycle) && !_chargeCeilingLogged)
        {
            _chargeCeilingLogged = true;
            Log("charge-ceiling", Acore::StringFormat("held at {} (rule 48)", _maxCharges));
        }
        me->RemoveAurasDueToSpell(SPELL_GROUNDED);
        _shieldRaisedAt = _now;
        _lastSpendBy.clear();
        _regenAt = _now + Tune::kRegenEveryMs;
        _boltAt = _now + Tune::kFirstBoltMs;
        _zapQueue.clear();
        _phase = Phase::Shielded;
        SetShieldStacks(_charges);
        TimeShield();
        uint32 const planted = PlantTotems(NPC_STORMCALL_TOTEM, StormcallTotems(_heroic, cycle));
        Log("shield", Acore::StringFormat("why={} cycle={} charges={} life={}s stormcalls={} standing={}", why,
            cycle + 1, _charges, Tune::kShieldLifeMs(_heroic) / 1000, planted, _stormcalls.CountAlive(me)));
    }

    void UpdateShielded()
    {
        DrainZaps();
        PollDispel();
        if (!_charges)
        {
            EndShield(_lastEnd == EndReason::Dispel ? "dispel" : "spent");
            return;
        }
        if (ShieldTimedOut(_heroic, _shieldRaisedAt, _now))
        {
            EndShield("timeout");
            return;
        }
        Regen();
        SetShieldStacks(_charges);
        if (!_bars.Busy(me) && _now >= _boltAt)
            StartBolt();
    }

    // The aura's stacks follow the script's count (rule 25: every tick); 0 removes it.
    void SetShieldStacks(uint32 charges)
    {
        Aura* aura = me->GetAura(SPELL_LIGHTNING_SHIELD);
        if (!charges)
        {
            if (aura)
                me->RemoveAura(aura);
            _shown = 0;
            return;
        }
        if (!aura)
        {
            aura = me->AddAura(SPELL_LIGHTNING_SHIELD, me);
            if (!aura)
            {
                _shown = 0;
                return;
            }
            if (_live)
                TimeShield();
        }
        uint8 const want = uint8(std::min<uint32>(charges, 255));
        if (aura->GetStackAmount() != want)
            aura->SetStackAmount(want);
        _shown = charges;
    }

    // Heroic: the aura shows the shield's clock (it runs kShieldAuraSlackMs past the script's end, so the script ends
    // the shield first). Normal: it lasts until spent.
    void TimeShield()
    {
        uint32 const life = Tune::kShieldLifeMs(_heroic);
        Aura* aura = me->GetAura(SPELL_LIGHTNING_SHIELD);
        if (!aura || !life)
            return;
        uint64 const end = _shieldRaisedAt + life + Tune::kShieldAuraSlackMs;
        int32 const left = end > _now ? int32(end - _now) : 0;
        aura->SetMaxDuration(int32(life + Tune::kShieldAuraSlackMs));
        aura->SetDuration(left);
    }

    // A Magic dispel took stacks the script did not: normal strips every charge, heroic half of what is left (rounded
    // down), on every dispel (section 10, R-1 Q4 B: repeated purges halve again; the floor is one charge).
    void PollDispel()
    {
        uint32 const have = DungeonKit::Stacks(me, SPELL_LIGHTNING_SHIELD);
        if (have >= _shown)
            return;
        uint32 const before = _charges;
        _charges = ChargesAfterDispel(_heroic, _charges);
        ++_dispels;
        if (!_charges)
            _lastEnd = EndReason::Dispel;
        Log("dispel", Acore::StringFormat("charges={} -> {} (aura {} of {})", before, _charges, have, _shown));
        _shown = have;      // SetShieldStacks writes the new count (and the clock) back
    }

    // The queued zaps, in the order the charges were spent.
    void DrainZaps()
    {
        std::vector<ObjectGuid> const queue = std::move(_zapQueue);
        _zapQueue.clear();
        for (ObjectGuid const& guid : queue)
            Zap(guid);
    }

    void Zap(ObjectGuid guid)
    {
        Player* player = ObjectAccessor::GetPlayer(*me, guid);
        if (!player || !player->IsAlive() || player->IsGameMaster() || player->GetMap() != me->GetMap())
            return;
        uint32 const stacks = DungeonKit::Stacks(player, SPELL_STATIC);
        float const pct = ZapPct(_heroic, stacks);
        uint32 const after = StaticAfterZap(_heroic, stacks);
        if (_heroic && after >= Tune::kStaticCeiling && !_staticCeilingLogged)
        {
            _staticCeilingLogged = true;
            Log("static-ceiling", Acore::StringFormat("{} held at {} (rule 48)", player->GetName(), after));
        }
        DungeonKit::AddStacks(player, SPELL_STATIC, int32(after) - int32(stacks), me, StaticCap(_heroic));
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_ZAP;
        spec.weakened = false;
        spec.tag = TAG_ZAP;
        DungeonKit::RegistryHit(me, GuidSet{ guid }, spec);
        ++_zaps;
        Log("zap", Acore::StringFormat("on={} bot={} static={}->{} pct={:.1f} charges={}", player->GetName(),
            IsBotPlayer(player) ? 1 : 0, stacks, after, pct, _charges));
    }

    // Each standing Stormcall Totem gives him back a charge every 4 s while he is shielded (up to this shield's
    // charges); each one that gave a charge plays its pulse.
    void Regen()
    {
        if (_now < _regenAt)
            return;
        _regenAt = NextDue(_regenAt, _now, Tune::kRegenEveryMs);     // rule 11: no starved beat
        std::vector<Creature*> const totems = _stormcalls.Alive(me);
        if (totems.empty())
            return;
        uint32 const before = _charges;
        _charges = ChargesAfterRegen(_charges, uint32(totems.size()), _maxCharges);
        if (_charges == before)
            return;
        for (uint32 i = 0; i < _charges - before && i < totems.size(); ++i)
            totems[i]->CastSpell(totems[i], SPELL_STORMCALL_PULSE, true);
        ++_regens;
        Log("regen", Acore::StringFormat("totems={} charges={} -> {} max={}", totems.size(), before, _charges,
            _maxCharges));
    }

    // The shield is gone: the bolt stops, heroic throws what is left, Overload.
    void EndShield(char const* why)
    {
        if (_bars.Tag() == BAR_BOLT)
            _bars.Cancel(me);   // only while shielded: the boss's own interrupt, never a kick
        uint32 const left = _charges;
        _charges = 0;
        _lastEnd = EndReason::None;
        SetShieldStacks(0);
        Talk(TEXT_OVERLOAD);
        if (_heroic && left)
            ThrowCharges(left);
        StartOverload(why, left);
    }

    // Heroic: every charge still on him at 12 s is a 50% bolt at a random player (the tank included), spread round
    // robin over the picked players.
    void ThrowCharges(uint32 charges)
    {
        std::vector<Player*> const picks = DungeonKit::PickPlayers(me, RandomPlayerRule(), 5);
        std::vector<uint32> const shares = SpreadCharges(charges, uint32(picks.size()));
        std::string who;
        for (std::size_t i = 0; i < shares.size(); ++i)
        {
            if (!shares[i])
                continue;
            float const pct = Tune::kChargeBoltPct * float(shares[i]);
            DungeonKit::RegistryHitSpec spec;
            spec.pct = pct;
            spec.tankPct = pct;
            spec.school = SPELL_SCHOOL_NATURE;
            spec.spellId = SPELL_CHARGE_BOLT;
            spec.weakened = false;
            spec.tag = TAG_CHARGE_BOLT;
            DungeonKit::RegistryHit(me, GuidSet{ picks[i]->GetGUID() }, spec);
            who += Acore::StringFormat("{}{}x{}", who.empty() ? "" : ",", picks[i]->GetName(), shares[i]);
        }
        _thrown += charges;
        Log("charges-thrown", Acore::StringFormat("charges={} players={} pct-each={:.0f} on={}", charges, picks.size(),
            Tune::kChargeBoltPct, who.empty() ? "nobody" : who));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Overload and Grounded
    // ----------------------------------------------------------------------------------------------------------------

    void StartOverload(char const* why, uint32 left)
    {
        _phase = Phase::Bursting;
        _burstAt = _now;
        _overloadResolved = false;
        _overloadHits = 0;
        ++_overloads;
        float const pct = Tune::kOverloadPct(_heroic);
        MechanicRef circle = Mechanic::Circle(me, me->GetPosition(), Tune::kOverloadRadiusYd,
            Ms(Tune::kOverloadWarnMs));
        circle.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_OVERLOAD_HIT).Weakened()
            .Within(FloorBounds(SLOT_LORGUS)).Tag(TAG_OVERLOAD)
            .OnResolve(OnLorgus([](boss_lorgus_jett_rework& ai, BossMechanics::ResolveResult const& result)
            {
                ai._overloadResolved = true;    // queued: Grounded starts on the next tick (rule 11)
                ai._overloadHits = uint32(result.hits.size());
            }));
        _overload = circle.Handle();
        if (!_overload)
            _overloadResolved = true;           // refused: the window opens anyway (logged)
        uint32 const grounding = _heroic ? PlantTotems(NPC_GROUNDING_TOTEM, 1) : 0;
        Log("overload", Acore::StringFormat("why={} cycle={} left={} pct={:.0f} warn={}ms circle={} grounding={}", why,
            _cycle + 1, left, pct, Tune::kOverloadWarnMs, _overload ? 1 : 0, grounding));
    }

    void UpdateBursting()
    {
        // The registry's resolve normally ends it; a lost callback never holds the fight (a second past the warning).
        bool const late = _now >= _burstAt + Tune::kOverloadWarnMs + 1000;
        if (!_overloadResolved && !late)
            return;
        if (!_overloadResolved && _overload)
            Mechanic::Cancel(me, _overload);
        _overload = MechanicHandle();
        me->CastSpell(me, SPELL_OVERLOAD_LOOK, true);
        Log("overload-landed", Acore::StringFormat("hits={} late={}", _overloadHits, late && !_overloadResolved));
        StartGrounded(Tune::kGroundedMs, "overload");
    }

    void StartGrounded(uint32 ms, char const* why)
    {
        _phase = Phase::Grounded;
        _groundedEnd = _now + ms;
        Aura* aura = me->GetAura(SPELL_GROUNDED);
        if (!aura)
            aura = me->AddAura(SPELL_GROUNDED, me);
        if (aura)
        {
            aura->SetMaxDuration(int32(ms));
            aura->SetDuration(int32(ms));
        }
        ReassertGrounded();
        Log("grounded", Acore::StringFormat("why={} for={}ms bonus={}% groundings={}", why, ms,
            GroundedBonusPct(GroundingStanding()), _groundings.CountAlive(me)));
    }

    bool GroundingStanding() const
    {
        return _groundings.CountAlive(me) > 0;
    }

    // Grounded's amount: +50% damage taken, none while a Grounding Totem stands (heroic).
    void ReassertGrounded()
    {
        AuraEffect* effect = me->GetAuraEffect(SPELL_GROUNDED, EFFECT_0);
        if (!effect)
            return;
        int32 const want = GroundedBonusPct(GroundingStanding());
        if (effect->GetAmount() != want)
            effect->ChangeAmount(want);
    }

    void EndGrounded()
    {
        me->RemoveAurasDueToSpell(SPELL_GROUNDED);
        _phase = Phase::Recasting;
        _recastAt = _now;
    }

    void UpdateRecasting()
    {
        if (_bars.Busy(me) || _now < _recastAt)
            return;
        DungeonKit::BarStart const started = _bars.Start(me, me, kRecastBar);
        if (started == DungeonKit::BarStart::Started)
            Log("recast", Acore::StringFormat("cycle={}", _cycle + 2));
        else
            _recastAt = _now + DungeonKit::BarLatch::RetryMs(kRecastBar);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lightning Bolt and the bars
    // ----------------------------------------------------------------------------------------------------------------

    void StartBolt()
    {
        Player* target = RandomPlayer(me, Tune::kBoltRangeYd);
        if (!target)
        {
            _boltAt = _now + Tune::kRetryMs;
            return;
        }
        if (_bars.Start(me, target, kBoltBar) == DungeonKit::BarStart::Started)
        {
            _boltStartedAt = _now;
            _boltAt = _heroic ? NextBoltAt(true, _now, _now) : kNever;     // normal: set when it ends
        }
        else
            _boltAt = _now + DungeonKit::BarLatch::RetryMs(kBoltBar);
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag == BAR_BOLT)
        {
            if (r.Landed())
                BoltLanded(ObjectGuid(r.target));
            else if (r.CountsAsKick())
            {
                ++_boltKicks;
                Log("bolt-kicked", Acore::StringFormat("n={}", _boltKicks));
            }
            if (r.retryMs)
                _boltAt = _now + r.retryMs;
            else if (!_heroic)
                _boltAt = NextBoltAt(false, _boltStartedAt, _now);
            return;
        }
        if (r.tag != BAR_RECAST)
            return;
        if (r.Landed())
        {
            Talk(TEXT_RECAST);
            RaiseShield(_cycle + 1, "recast");
            return;
        }
        if (r.CountsAsKick())
        {
            ++_recastKicks;
            StartGrounded(Tune::kRecastStopMs, "recast-kicked");
            return;
        }
        if (r.retryMs)
            _recastAt = _now + r.retryMs;
    }

    void BoltLanded(ObjectGuid targetGuid)
    {
        Player* target = targetGuid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, targetGuid);
        if (!target || !target->IsAlive() || target->IsGameMaster())
            return;
        float const pct = Tune::kBoltPct(_heroic);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_LIGHTNING_BOLT_HIT;
        spec.weakened = false;
        spec.tag = TAG_BOLT;
        DungeonKit::RegistryHit(me, GuidSet{ target->GetGUID() }, spec);
        ++_bolts;
        Log("bolt", Acore::StringFormat("on={} pct={:.0f} n={}", target->GetName(), pct, _bolts));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Totems
    // ----------------------------------------------------------------------------------------------------------------

    // Plants up to `want` totems of `entry` about 10 yd from him on the floor (rule 82), apart from the standing ones
    // (RB-57: never past kTotemsAliveCeiling standing). Returns how many stand up.
    uint32 PlantTotems(uint32 entry, uint32 want)
    {
        uint32 const standing = _stormcalls.CountAlive(me) + _groundings.CountAlive(me);
        uint32 const count = TotemsToPlant(want, standing);
        if (count < want && !_totemCeilingLogged)
        {
            _totemCeilingLogged = true;
            Log("totem-ceiling", Acore::StringFormat("standing={} wanted={} planted={} (RB-57)", standing, want,
                count));
        }
        std::vector<DungeonKit::Vec2> taken;
        for (Creature* totem : _stormcalls.Alive(me))
            taken.push_back(DungeonKit::Vec2{ totem->GetPositionX(), totem->GetPositionY() });
        for (Creature* totem : _groundings.Alive(me))
            taken.push_back(DungeonKit::Vec2{ totem->GetPositionX(), totem->GetPositionY() });
        uint32 planted = 0;
        for (uint32 i = 0; i < count; ++i)
        {
            std::optional<Position> const spot = PickTotemSpot(taken);
            if (!spot)
            {
                Log("totem-refused", Acore::StringFormat("entry={} no floor spot", entry));
                continue;
            }
            Creature* totem = me->SummonCreature(entry, *spot, TEMPSUMMON_MANUAL_DESPAWN);
            if (!totem)
            {
                Log("totem-refused", Acore::StringFormat("entry={} summon refused", entry));
                continue;
            }
            uint32 const health = entry == NPC_GROUNDING_TOTEM ? Tune::kGroundingHealth
                : Tune::kStormcallHealth(_heroic);
            DungeonKit::Flex::SetHealth(totem, health, true);
            taken.push_back(DungeonKit::Vec2{ spot->GetPositionX(), spot->GetPositionY() });
            ++planted;
            ++_totemsPlanted;
            Log(entry == NPC_GROUNDING_TOTEM ? "grounding-totem" : "stormcall-totem", Acore::StringFormat(
                "at=({:.1f}, {:.1f}, {:.1f}) from-boss={:.1f} health={}", spot->GetPositionX(), spot->GetPositionY(),
                spot->GetPositionZ(), me->GetExactDist2d(spot->GetPositionX(), spot->GetPositionY()),
                totem->GetMaxHealth()));
        }
        return planted;
    }

    std::optional<Position> PickTotemSpot(std::vector<DungeonKit::Vec2> const& taken) const
    {
        DungeonKit::FloorSpotRules rules;
        rules.near = DungeonKit::Vec2{ me->GetPositionX(), me->GetPositionY() };
        rules.minRange = Tune::kTotemMinYd;
        rules.maxRange = Tune::kTotemMaxYd;
        rules.awayFrom = taken;
        rules.minFromAway = Tune::kTotemApartYd;
        DungeonKit::FloorProbe probe;
        probe.z = me->GetPositionZ();
        probe.reachable = true;     // the melee must reach it
        return DungeonKit::PickFloorSpot(me, &_room, rules, probe);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots and the cleanup
    // ----------------------------------------------------------------------------------------------------------------

    // Boss data (Build spec "Boss data", the kick table, rule 104): the totems first (Grounding, then Stormcall),
    // then Lorgus; kick the bolt (expected on heroic) and the recast; purge the shield; a bot at 2 Static, heroic 6
    // (DPS and healer, never the tank: it keeps threat with white swings) holds every attack on him while the shield
    // is up.
    // Heroic 6: six flat 15% zaps are 90% of the row, and 4 spenders x 6 spend every shield of the kill (Rule20).
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(uint32(NPC_GROUNDING_TOTEM), Tune::kGroundingPriority);
        d.targets.emplace_back(uint32(NPC_STORMCALL_TOTEM), Tune::kStormcallPriority);
        d.interrupts.emplace_back(uint32(NPC_LORGUS), uint32(SPELL_LIGHTNING_BOLT), Tune::kBoltKickPriority(_heroic));
        d.interrupts.emplace_back(uint32(NPC_LORGUS), uint32(SPELL_SHIELD_RECAST), Tune::kRecastKickPriority);
        d.purges.emplace_back(uint32(NPC_LORGUS), uint32(SPELL_LIGHTNING_SHIELD), Tune::kPurgePriority);
        BossMechanics::BotCondition const held = BossMechanics::BotCondition::Stacks(SPELL_STATIC,
            Tune::kHoldAtStatic(_heroic)).Tank(0);
        d.holds.push_back(BossMechanics::HoldEntry::Attacks(NPC_LORGUS, SPELL_LIGHTNING_SHIELD).ForBotsAt(held));
        Mechanic::Describe(me, std::move(d));
    }

    // RB-1: every flag, shape, unit, latch, aura and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        _live = false;
        if (_overload)
            Mechanic::Cancel(me, _overload);
        _overload = MechanicHandle();
        _bars.Cancel(me);
        _bars.Reset();
        if (me->IsInWorld())
        {
            _stormcalls.DespawnAll(me);     // W15: the set is swapped out before the first despawn
            _groundings.DespawnAll(me);
            for (MapReference const& ref : me->GetMap()->GetPlayers())
                if (Player* player = ref.GetSource())
                    player->RemoveAurasDueToSpell(SPELL_STATIC);
        }
        _stormcalls.Clear();
        _groundings.Clear();
        me->RemoveAurasDueToSpell(SPELL_GROUNDED);
        SetShieldStacks(0);
        _zapQueue.clear();
        _phase = Phase::Shielded;
        _lastEnd = EndReason::None;
        _now = 0;
        _cycle = 0;
        _charges = 0;
        _maxCharges = 0;
        _lastSpendBy.clear();
        _shieldRaisedAt = 0;
        _regenAt = 0;
        _boltAt = 0;
        _boltStartedAt = 0;
        _burstAt = 0;
        _groundedEnd = 0;
        _recastAt = 0;
        _reassertAt = 0;
        _overloadResolved = false;
        _overloadHits = 0;
        _chargeCeilingLogged = false;
        _staticCeilingLogged = false;
        _totemCeilingLogged = false;
        _spent = _zaps = _dispels = _bolts = _boltKicks = _recastKicks = _overloads = _thrown = 0;
        _totemsPlanted = _totemKills = _regens = 0;
        _arena.Reset();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest bfd lorgus` entry points
    // ----------------------------------------------------------------------------------------------------------------

    std::string TestFire(TestMechanic mechanic, Player* gm)
    {
        if (!me->IsEngaged() || !_live)
            return "Lorgus Jett must be in combat (the fight's clock and his threat list drive every firing).";
        switch (mechanic)
        {
            case TestMechanic::Burst:
                if (_phase != Phase::Shielded)
                    return "His shield is already down.";
                _charges = 0;       // the next tick bursts it (Overload, then Grounded)
                break;
            case TestMechanic::Totem:
                if (!PlantTotems(NPC_STORMCALL_TOTEM, 1))
                    return "No totem stood up (no floor spot, or the standing ceiling).";
                break;
            case TestMechanic::Static:
            {
                Unit* selected = gm ? gm->GetSelectedUnit() : nullptr;
                Player* target = selected && selected->IsPlayer() ? selected->ToPlayer() : gm;
                if (!target)
                    return "Select a player.";
                // The hold count, not on top of what the player carries (R-1-B n1).
                if (uint32 const add = StaticToHold(_heroic, DungeonKit::Stacks(target, SPELL_STATIC)))
                    DungeonKit::AddStacks(target, SPELL_STATIC, int32(add), me, StaticCap(_heroic));
                break;
            }
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        char const* phase = _phase == Phase::Shielded ? "shielded" : _phase == Phase::Bursting ? "bursting"
            : _phase == Phase::Grounded ? "grounded" : "recasting";
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} phase={} cycle={} charges={}/{} aura={} stormcalls={} "
            "groundings={} spent={} zaps={} dispels={} bolts={} bolt-kicks={} recast-kicks={} overloads={} thrown={} "
            "bar={}", _now / 1000, _heroic ? 1 : 0, me->GetHealthPct(), phase, _cycle + 1, _charges, _maxCharges,
            DungeonKit::Stacks(me, SPELL_LIGHTNING_SHIELD), _stormcalls.CountAlive(me), _groundings.CountAlive(me),
            _spent, _zaps, _dispels, _bolts, _boltKicks, _recastKicks, _overloads, _thrown, _bars.Name());
    }

private:
    enum class EndReason : uint8
    {
        None,
        Dispel
    };

    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_now), detail);
    }

    // Runs `fn(ai, result)` on this boss when the registry calls back, if he is still there. Captures the map and the
    // guid only (a lambda the registry keeps must not hold a Unit*).
    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnLorgus(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            if (boss_lorgus_jett_rework* ai = From(map, guid))
                fn(*ai, result);
        };
    }

    static boss_lorgus_jett_rework* From(Map* map, ObjectGuid guid)
    {
        if (!map)
            return nullptr;
        Creature* boss = map->GetCreature(guid);
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_lorgus_jett_rework*>(boss->AI());
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    DungeonKit::Arena const _room;
    BlackfathomDeepsShared::SummonSet _stormcalls;
    BlackfathomDeepsShared::SummonSet _groundings;
    std::vector<ObjectGuid> _zapQueue;      // the attackers who spent a charge since the last tick
    std::map<ObjectGuid, uint64> _lastSpendBy;  // this shield: each attacker's last spend (its own 1.5 s gap)
    MechanicHandle _overload;
    Phase _phase = Phase::Shielded;
    EndReason _lastEnd = EndReason::None;
    uint64 _fightMs = 0;                    // ms since the pull, for the death line
    uint64 _now = 0;                        // ms since the pull: every timer of the fight
    uint64 _shieldRaisedAt = 0;
    uint64 _regenAt = 0;
    uint64 _boltAt = 0;
    uint64 _boltStartedAt = 0;
    uint64 _burstAt = 0;
    uint64 _groundedEnd = 0;
    uint64 _recastAt = 0;
    uint64 _reassertAt = 0;
    uint32 _cycle = 0;                      // 0: the pull's shield
    uint32 _charges = 0;                    // the script's count (the aura follows it)
    uint32 _maxCharges = 0;                 // this shield's starting charges (the recharge's top)
    uint32 _shown = 0;                      // the stacks the script last wrote (a lower aura count is a dispel)
    uint32 _overloadHits = 0;
    uint32 _spent = 0;
    uint32 _zaps = 0;
    uint32 _dispels = 0;
    uint32 _bolts = 0;
    uint32 _boltKicks = 0;
    uint32 _recastKicks = 0;
    uint32 _overloads = 0;
    uint32 _thrown = 0;
    uint32 _totemsPlanted = 0;
    uint32 _totemKills = 0;
    uint32 _regens = 0;
    bool _heroic = false;
    bool _live = false;                     // the pull's shield is up and the fight runs
    bool _overloadResolved = false;
    bool _chargeCeilingLogged = false;
    bool _staticCeilingLogged = false;
    bool _totemCeilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest bfd lorgus <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_lorgus_jett_rework* FindLorgusAI(ChatHandler* handler)
    {
        Creature* boss = BlackfathomDeepsTest::FindBoss(handler, NPC_LORGUS);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_lorgus_jett_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Lorgus Jett is not running boss_lorgus_jett_rework (check the "
                "ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_lorgus_jett_rework::TestMechanic mechanic, char const* what)
    {
        boss_lorgus_jett_rework* ai = FindLorgusAI(handler);
        if (!ai)
            return false;
        Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        std::string const error = ai->TestFire(mechanic, gm);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Lorgus Jett: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_LORGUS, SLOT_LORGUS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_lorgus_jett_rework* ai = FindLorgusAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Lorgus Jett: {}", ai->TestState());
        return true;
    }

    bool HandleBurst(ChatHandler* handler)
    {
        return Fire(handler, boss_lorgus_jett_rework::TestMechanic::Burst,
            "the shield's last charge (Overload's 2 s warning, then Grounded)");
    }

    bool HandleTotem(ChatHandler* handler)
    {
        return Fire(handler, boss_lorgus_jett_rework::TestMechanic::Totem,
            "a Stormcall Totem about 10 yd from him");
    }

    bool HandleStatic(ChatHandler* handler)
    {
        return Fire(handler, boss_lorgus_jett_rework::TestMechanic::Static,
            "the bot hold's Static count (2, heroic 6) on the selected player");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "burst",  HandleBurst,  SEC_GAMEMASTER, Console::No },
            { "totem",  HandleTotem,  SEC_GAMEMASTER, Console::No },
            { "static", HandleStatic, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_lorgus_jett_rework()
{
    RegisterDungeonReworkCreatureAI(boss_lorgus_jett_rework, BlackfathomDeepsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_bfd_stormcall_totem_rework, BlackfathomDeepsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_bfd_grounding_totem_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}
