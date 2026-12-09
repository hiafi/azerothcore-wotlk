/*
 * mod-dungeon-bosses, Wailing Caverns: the list item effects of the Wailing Caverns gear stage (WCG-FX; designer text:
 * docs/dungeons/wailing-caverns-rework.md ## Loot). The spells are
 * apps/dbc-tools/source/items/wailing_caverns_effects.py; every damage and heal number is potency, so nothing here
 * sizes a hit. A scaled effect casts its tier's copy (ItemSpellCopies::Resolve, the generated ItemSpellCopies.h). Ids
 * are mirrored in WailingCavernsItemsLogic.h.
 *
 *   spell_wc_item_pythass_lightning_rod  218560 Pythas's Lightning Rod (Equip, PROC_TRIGGER_SPELL). One roll per cast
 *                                        of the wearer's own damaging spell on an enemy in combat; the data triggers
 *                                        the tier's 218561 on it.
 *   spell_wc_item_stinging_viper         218562 Stinging Viper (Equip, PROC_TRIGGER_SPELL). One roll per cast of the
 *                                        wearer's landed melee hit on an enemy in combat; the data triggers 218563.
 *   spell_wc_item_venomstrike            218567 Venomstrike (Equip, PROC_TRIGGER_SPELL). The same for landed ranged
 *                                        hits; the data triggers 218568.
 *   spell_wc_item_naralexs_dreamcatcher  218569 Naralex's Dreamcatcher (Equip, PROC_TRIGGER_SPELL). One roll per cast
 *                                        of the wearer's own heal, on the unit it landed on; the data triggers 218570.
 *   spell_wc_item_ripclaws_collar        218565 Call Ripclaw (the Collar's Use). Refused on a target a payout may not
 *                                        reach; Ripclaw (301360) leaps at the target and the wearer strikes with the
 *                                        tier's 218566 when it lands (at most 1 sec later); Ripclaw leaves 2 sec after.
 * Thunderous Bellow (218564, Thunder Lizard's Horn) is pure data.
 *
 * Nothing is cast or destroyed inside an aura removal (build LESSONS K1): the pounce waits for the wearer's event
 * queue, Ripclaw's despawn is its own timer or the engine's deferred DespawnOrUnsummon. Every payout logs one DEBUG
 * line, "wc-items <effect> ...", in module.dungeonbosses.
 */

#include "Creature.h"
#include "GameTime.h"
#include "ItemSpellCopies.h"
#include "Log.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include "WailingCavernsItemsLogic.h"
#include <list>

using namespace WailingCavernsItems;

static constexpr char const* kLog = "module.dungeonbosses";
// How far around the wearer an older Ripclaw of its own is looked for (it lives 3 sec at most).
static constexpr float kRipclawSearchRange = 100.0f;

// The spell `baseId` for the tier of the spell or aura `spellInfo` (itself a declared spell or a copy).
static uint32 TierSpell(SpellInfo const* spellInfo, uint32 baseId)
{
    return ItemSpellCopies::Resolve(spellInfo->Id, baseId);
}

// True the first time a cast reaches the proc check, false for its later targets (an event without a spell is always a
// first time). Called from DoCheckProc, before the engine's roll.
static bool FirstRollOfCast(CastStamp& rolled, Spell const* spell)
{
    if (!spell)
        return true;

    CastStamp const now{ spell, spell->GetSpellInfo()->Id, spell->m_cast_count,
        CastMoment(spell->GetDelayStart(), static_cast<uint64>(GameTime::GetGameTimeMS().count())) };
    if (SameCast(rolled, now))
        return false;

    rolled = now;
    return true;
}

// A player, or any unit a player controls (a pet, a guardian, a charmed unit).
static bool PlayerSide(Unit const* unit)
{
    return unit->IsPlayer() || unit->IsControlledByPlayer();
}

static PayoutTarget StateOf(Unit* wearer, Unit* victim)
{
    PayoutTarget state;
    if (!victim || !victim->IsInWorld() || victim->GetMap() != wearer->GetMap() || victim == wearer)
        return state;

    state.exists = true;
    state.alive = victim->IsAlive();
    state.attackable = wearer->IsValidAttackTarget(victim);
    state.inCombat = victim->IsInCombat();
    state.breakableCrowdControl = victim->HasBreakableByDamageCrowdControlAura(wearer);
    state.playerSide = PlayerSide(victim);
    return state;
}

static CastEffects EffectsOf(SpellInfo const* spellInfo)
{
    CastEffects effects;
    effects.directDamage = spellInfo->HasEffect(SPELL_EFFECT_SCHOOL_DAMAGE)
        || spellInfo->HasEffect(SPELL_EFFECT_HEALTH_LEECH);
    effects.periodicDamage = spellInfo->HasAura(SPELL_AURA_PERIODIC_DAMAGE)
        || spellInfo->HasAura(SPELL_AURA_PERIODIC_LEECH) || spellInfo->HasAura(SPELL_AURA_PERIODIC_DAMAGE_PERCENT)
        || spellInfo->HasAura(SPELL_AURA_PERIODIC_TRIGGER_SPELL);
    effects.directHeal = spellInfo->HasEffect(SPELL_EFFECT_HEAL) || spellInfo->HasEffect(SPELL_EFFECT_HEAL_PCT);
    effects.periodicHeal = spellInfo->HasAura(SPELL_AURA_PERIODIC_HEAL);
    return effects;
}

static ProcCast CastOf(Unit* wearer, ProcEventInfo& eventInfo)
{
    Spell const* spell = eventInfo.GetProcSpell();
    ProcCast cast;
    cast.actorIsWearer = eventInfo.GetActor() == wearer;
    cast.wearerAlive = wearer->IsAlive();
    cast.fromItem = spell && spell->m_CastItem;
    return cast;
}

// Sends away an older Ripclaw of this wearer's (one per wearer; a second tier's Use within 3 sec).
static void DismissRipclaw(Unit* wearer)
{
    std::list<Creature*> ripclaws;
    wearer->GetCreatureListWithEntryInGrid(ripclaws, NPC_RIPCLAW, kRipclawSearchRange);
    for (Creature* ripclaw : ripclaws)
        if (TempSummon* summon = ripclaw->ToTempSummon())
            if (summon->GetSummonerGUID() == wearer->GetGUID())
                summon->DespawnOrUnsummon();   // deferred: the engine removes it on its next update
}

// Ripclaw appears beside the wearer and leaps at the target; the wearer's pounce lands when it does (at most 1 sec
// later), from the wearer's event queue. No Ripclaw (no room, a summon refused): the pounce still lands.
static void SendRipclaw(Unit* wearer, Unit* target, uint32 pounce)
{
    DismissRipclaw(wearer);

    Position const beside = wearer->GetFirstCollisionPosition(kRipclawSpawnDistance, kRipclawSpawnAngle);
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    target->GetContactPoint(wearer, x, y, z);
    Position const landing(x, y, z);
    uint32 const strikeMs = RipclawStrikeMs(RipclawLeapMs(beside.GetExactDist2d(landing)));

    ObjectGuid ripclawGuid;
    if (TempSummon* ripclaw = wearer->SummonCreature(NPC_RIPCLAW, beside, TEMPSUMMON_TIMED_DESPAWN,
        RipclawStayMs(strikeMs)))
    {
        ripclaw->SetReactState(REACT_PASSIVE);
        ripclaw->AttackStop();
        ripclaw->SetFacingToObject(target);
        ripclaw->GetMotionMaster()->MoveJump(landing, kRipclawLeapSpeedXY, kRipclawLeapSpeedZ);
        ripclawGuid = ripclaw->GetGUID();
    }

    ObjectGuid const targetGuid = target->GetGUID();
    uint32 const mapId = wearer->GetMapId();
    uint32 const instanceId = wearer->GetInstanceId();
    wearer->m_Events.AddEventAtOffset([wearer, targetGuid, ripclawGuid, pounce, mapId, instanceId]()
    {
        if (!wearer->IsInWorld() || wearer->GetMapId() != mapId || wearer->GetInstanceId() != instanceId)
            return;

        Creature* ripclaw = ripclawGuid ? ObjectAccessor::GetCreature(*wearer, ripclawGuid) : nullptr;
        Unit* victim = ObjectAccessor::GetUnit(*wearer, targetGuid);
        bool const inSight = victim
            && (ripclaw ? ripclaw->IsWithinLOSInMap(victim) : wearer->IsWithinLOSInMap(victim));
        if (!RipclawStrikes(wearer->IsAlive(), StateOf(wearer, victim), inSight))
        {
            if (ripclaw)
                ripclaw->DespawnOrUnsummon();

            return;
        }

        if (ripclaw)
            ripclaw->SetFacingToObject(victim);

        wearer->CastSpell(victim, pounce, true);
        LOG_DEBUG(kLog, "wc-items ripclaw {} pounced {}", wearer->GetGUID().ToString(), victim->GetGUID().ToString());
    }, Milliseconds(strikeMs));
}

// =====================================================================================================================
// Lord Pythas

// 218560 Pythas's Lightning Rod (and its tier copies): the wearer's own landed damaging spell (a direct hit or a damage
// over time's application) may call the strike on the enemy hit. One roll per cast; only an enemy in combat, not under
// a breakable crowd control and not on a player's side. The data rolls the chance and the internal cooldown and
// triggers the tier's 218561.
class spell_wc_item_pythass_lightning_rod : public AuraScript
{
    PrepareAuraScript(spell_wc_item_pythass_lightning_rod);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo)
            return false;

        if (!LightningRodCounts(CastOf(wearer, eventInfo), EffectsOf(spellInfo),
            StateOf(wearer, eventInfo.GetActionTarget())))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_wc_item_pythass_lightning_rod::CheckProc);
    }

    CastStamp _rolled;
};

// 218562 Stinging Viper (and its tier copies): the wearer's landed melee hit or ability may poison the enemy hit. One
// roll per cast (a cleave poisons one enemy); the payout rule. The data triggers the tier's 218563.
class spell_wc_item_stinging_viper : public AuraScript
{
    PrepareAuraScript(spell_wc_item_stinging_viper);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        if (!WeaponProcCounts(CastOf(wearer, eventInfo), StateOf(wearer, eventInfo.GetActionTarget())))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_wc_item_stinging_viper::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Lord Serpentis

// 218565 Call Ripclaw (Ripclaw's Collar's Use, and its tier copies): refused on a target a payout may not reach (not
// in combat, under a breakable crowd control, on a player's side); on the hit Ripclaw leaps and the wearer pounces.
class spell_wc_item_ripclaws_collar : public SpellScript
{
    PrepareSpellScript(spell_wc_item_ripclaws_collar);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_RIPCLAWS_POUNCE) });
    }

    SpellCastResult CheckTarget()
    {
        Unit* wearer = GetCaster();
        Unit* target = GetExplTargetUnit();
        if (!wearer || !CollarAccepts(StateOf(wearer, target)))
            return SPELL_FAILED_BAD_TARGETS;

        return SPELL_CAST_OK;
    }

    void HandleHit(SpellEffIndex /*effIndex*/)
    {
        Unit* wearer = GetCaster();
        Unit* target = GetHitUnit();
        if (!wearer || !target)
            return;

        SendRipclaw(wearer, target, TierSpell(GetSpellInfo(), SPELL_RIPCLAWS_POUNCE));
        LOG_DEBUG(kLog, "wc-items ripclaw {} called at {}", wearer->GetGUID().ToString(), target->GetGUID().ToString());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_wc_item_ripclaws_collar::CheckTarget);
        OnEffectHitTarget += SpellEffectFn(spell_wc_item_ripclaws_collar::HandleHit, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 218567 Venomstrike (and its tier copies): the wearer's landed ranged auto shot or ranged ability may fire a Venom
// Shot at the enemy hit. One roll per cast (a Multi-Shot rolls for its first target); the payout rule. The data
// triggers the tier's 218568.
class spell_wc_item_venomstrike : public AuraScript
{
    PrepareAuraScript(spell_wc_item_venomstrike);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        if (!WeaponProcCounts(CastOf(wearer, eventInfo), StateOf(wearer, eventInfo.GetActionTarget())))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_wc_item_venomstrike::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Mutanus the Devourer

// 218569 Naralex's Dreamcatcher (and its tier copies): the wearer's own heal (a direct heal or a heal over time's
// application; ticks raise no event) may leave a Pleasant Dream on the unit it landed on, the wearer included. One roll
// per cast (a Chain Heal rolls for its first target). The data triggers the tier's 218570 on that unit.
class spell_wc_item_naralexs_dreamcatcher : public AuraScript
{
    PrepareAuraScript(spell_wc_item_naralexs_dreamcatcher);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Unit* healed = eventInfo.GetActionTarget();
        if (!spellInfo || !healed)
            return false;

        if (!DreamcatcherCounts(CastOf(wearer, eventInfo), EffectsOf(spellInfo), healed->IsAlive()))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_wc_item_naralexs_dreamcatcher::CheckProc);
    }

    CastStamp _rolled;
};

void AddSC_wailing_caverns_items()
{
    RegisterSpellScript(spell_wc_item_pythass_lightning_rod);
    RegisterSpellScript(spell_wc_item_stinging_viper);
    RegisterSpellScript(spell_wc_item_ripclaws_collar);
    RegisterSpellScript(spell_wc_item_venomstrike);
    RegisterSpellScript(spell_wc_item_naralexs_dreamcatcher);
}
