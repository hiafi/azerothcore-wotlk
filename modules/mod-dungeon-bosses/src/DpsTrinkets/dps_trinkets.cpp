/*
 * mod-dungeon-bosses: the caster and melee trinket effects (dps trinket effects stage 1, 2026-12-10; user pick A for
 * all thirteen). The spells are the dungeons' effects files in apps/dbc-tools/source/items/ (dps_trinket_kit.py has the
 * shared rules); every damage number but the Backup Drive's replay is potency, so nothing else here sizes a hit. A
 * scaled effect casts its tier's copy (ItemSpellCopies::Resolve, the generated ItemSpellCopies.h). Ids are mirrored in
 * DpsTrinketsLogic.h.
 *
 *   spell_gnomer_item_backup_drive          214251 Backup Drive (Use, a spell and aura script pair). Locks the
 *                                           wearer's target at the start and records the wearer's spell damage to it
 *                                           alone for 10 sec; when it runs out the wearer replays the share (effect
 *                                           1's amount) as 214252 at that target.
 *   spell_gnomer_item_6000_volt_capacitor   214253 (Equip). One roll per cast of the wearer's landed melee hit on an
 *                                           enemy a payout may reach; the data triggers the tier's 214254.
 *   spell_gnomer_item_volt_discharge        214254 Volt Discharge. Drops the chain's jumps a payout may not reach.
 *   spell_rfc_item_searing_blade_talisman   213510 (Equip). One roll per cast of the wearer's own damaging spell; the
 *                                           data keeps critical strikes and triggers the tier's 213511.
 *   spell_rfc_item_eye_of_the_earthborer    213512 (Equip). As the Capacitor, weapon critical strikes; triggers 213513.
 *   spell_sm_item_burning_page              212028 (Equip). A line (212029) per damaging cast; the line that reaches
 *                                           the threshold clears them and casts the tier's 212030 at the target.
 *   spell_sm_item_medal_of_the_proving_ground  212031 (Use). One stack of the tier's 212032 per melee ability cast;
 *                                           the stacks go when the Use ends.
 *   spell_zf_item_vessel_soulmark           213811 Soulmark. A marked enemy's death worth a soul gives the wearer a
 *                                           Lost Soul (213812).
 *   spell_zf_item_vessel_of_lost_souls      213813 Release Souls (Use). Refused on a target a payout may not reach;
 *                                           spends the souls, one tier's 213814 a soul.
 *   spell_zf_item_ill_gotten_coin           213815 Heads (Use). Half the time tails: the tier's 213816 instead.
 *   spell_uldaman_item_directive_core       214687 (Use). As the Capacitor, melee abilities; triggers 214688.
 *   spell_brs_item_heart_of_wyrmthalak      206814 (Equip). As the Capacitor; triggers 206815.
 *   spell_brs_item_smolderwebs_eye          206816 (Use). Refused on a target a payout may not reach.
 *   spell_strat_item_ramsteins_lightning_bolts  205674 the pulse. Keeps only enemies a payout may reach.
 *   spell_strat_item_cannonball_runner      205675 (Use). The Crimson Cannon (300470) beside the wearer fires at its
 *                                           target every 2 sec: the look 205676 from the cannon, the tier's 205677
 *                                           from the wearer.
 *
 * Nothing is cast inside the Backup Drive's own removal (build LESSONS K1): the replay waits for the wearer's event
 * queue. Every payout logs one DEBUG line, "dps-trinkets <effect> ...", in module.dungeonbosses.
 */

#include "Creature.h"
#include "DpsTrinketsLogic.h"
#include "GameTime.h"
#include "ItemSpellCopies.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include <algorithm>
#include <list>

using namespace DpsTrinkets;

static constexpr char const* kLog = "module.dungeonbosses";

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

// The wearer's selected unit, else its melee victim: the target a Use without an explicit target aims at.
static Unit* WearersTarget(Unit* wearer)
{
    if (ObjectGuid const selected = wearer->GetTarget())
        if (Unit* unit = ObjectAccessor::GetUnit(*wearer, selected))
            return unit;

    return wearer->GetVictim();
}

// =====================================================================================================================
// The weapon procs: 6000 Volt Capacitor, Eye of the Earthborer, Directive Core, Heart of Wyrmthalak

// A landed weapon hit or ability of the wearer's (the data keeps the hit kinds, the chance and the internal cooldown)
// on an enemy a payout may reach, one roll per cast (a cleave rolls once). The data triggers the tier's payout at the
// enemy hit. One class, four script names.
class spell_dps_trinket_weapon_proc : public AuraScript
{
    PrepareAuraScript(spell_dps_trinket_weapon_proc);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        if (!WeaponProcCounts(CastOf(wearer, eventInfo), StateOf(wearer, eventInfo.GetActionTarget())))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dps_trinket_weapon_proc::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Gnomeregan: Backup Drive

// The Backup Drive's replay target (user ruling M1 = A, 2026-12-10): the wearer's target when the backup starts, an
// enemy a payout may reach (its selection, else its victim). Locked at the start: only damage to it is recorded, and
// the replay lands on it alone.
static Unit* BackupTarget(Unit* wearer)
{
    Unit* target = WearersTarget(wearer);
    if (!target || !PayoutReaches(StateOf(wearer, target)))
        target = wearer->GetVictim();

    return target && PayoutReaches(StateOf(wearer, target)) ? target : nullptr;
}

// 214251 Backup Drive (and its tier copies), the Use: refused without a target a payout may reach (the cooldown is not
// spent), since the backup records only damage to that target.
class spell_gnomer_item_backup_drive : public SpellScript
{
    PrepareSpellScript(spell_gnomer_item_backup_drive);

    SpellCastResult CheckTarget()
    {
        Unit* wearer = GetCaster();
        if (!wearer || !BackupTarget(wearer))
            return SPELL_FAILED_BAD_TARGETS;

        return SPELL_CAST_OK;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_gnomer_item_backup_drive::CheckTarget);
    }
};

// 214251 Backup Drive (and its tier copies), on the wearer for 10 sec: on apply it locks the replay target
// (BackupTarget). Every landed hit or tick of the wearer's own magic or none class spells (not an item's, not the
// replay) on that target adds its damage (after absorbs and resists) to the record; damage to any other unit never
// counts. When the 10 sec run out, the wearer replays effect 1's share of the record as 214252 (custom base points,
// no caster modifiers: the record already carried them) at the locked target; out of range, out of sight or no
// longer one a payout may reach, it gets nothing. A buff restored at login (not in the world yet) locks nothing and
// replays nothing.
class spell_gnomer_item_backup_drive_aura : public AuraScript
{
    PrepareAuraScript(spell_gnomer_item_backup_drive_aura);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_BACKUP_REPLAY });
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        Unit* target = wearer->IsInWorld() ? BackupTarget(wearer) : nullptr;
        _target = target ? target->GetGUID() : ObjectGuid::Empty;
        _recorded = 0;
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        DamageInfo const* damage = eventInfo.GetDamageInfo();
        SpellInfo const* spellInfo = damage ? damage->GetSpellInfo() : nullptr;
        Unit* victim = eventInfo.GetActionTarget();
        if (!spellInfo || !victim)
            return false;

        Spell const* spell = eventInfo.GetProcSpell();
        BackupHit hit;
        hit.actorIsWearer = eventInfo.GetActor() == GetTarget();
        hit.fromItem = spell && spell->m_CastItem;
        hit.suppressCasterProcs = spellInfo->HasAttribute(SPELL_ATTR3_SUPPRESS_CASTER_PROCS);
        hit.magicOrNoneClass = spellInfo->DmgClass == SPELL_DAMAGE_CLASS_MAGIC
            || spellInfo->DmgClass == SPELL_DAMAGE_CLASS_NONE;
        hit.isReplay = spellInfo->Id == SPELL_BACKUP_REPLAY;
        hit.victimIsWearer = victim == GetTarget();
        hit.victimPlayerSide = PlayerSide(victim);
        hit.victimIsReplayTarget = !_target.IsEmpty() && victim->GetGUID() == _target;
        hit.damage = damage->GetDamage();
        return BackupRecords(hit);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        if (DamageInfo const* damage = eventInfo.GetDamageInfo())
            _recorded += damage->GetDamage();
    }

    void HandleRemove(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        AuraApplication const* application = GetTargetApplication();
        bool const expired = application && application->GetRemoveMode() == AURA_REMOVE_BY_EXPIRE;
        int32 const amount = BackupReplayAmount(_recorded, aurEff->GetAmount());
        ObjectGuid const replayTarget = _target;
        _recorded = 0;
        _target.Clear();
        if (!BackupReplays(expired, wearer->IsAlive(), amount) || replayTarget.IsEmpty() || !wearer->IsInWorld())
            return;

        uint32 const mapId = wearer->GetMapId();
        uint32 const instanceId = wearer->GetInstanceId();
        wearer->m_Events.AddEventAtOffset([wearer, replayTarget, amount, mapId, instanceId]()
        {
            if (!wearer->IsInWorld() || !wearer->IsAlive() || wearer->GetMapId() != mapId
                || wearer->GetInstanceId() != instanceId)
                return;

            SpellInfo const* replay = sSpellMgr->GetSpellInfo(SPELL_BACKUP_REPLAY);
            float const range = replay ? replay->GetMaxRange(false) : 0.0f;
            Unit* target = ObjectAccessor::GetUnit(*wearer, replayTarget);
            if (!target || !PayoutReaches(StateOf(wearer, target)) || !wearer->IsWithinDistInMap(target, range)
                || !wearer->IsWithinLOSInMap(target))
                return;

            wearer->CastCustomSpell(target, SPELL_BACKUP_REPLAY, &amount, nullptr, nullptr, true);
            LOG_DEBUG(kLog, "dps-trinkets backup drive {} replayed {} on {}", wearer->GetGUID().ToString(), amount,
                target->GetGUID().ToString());
        }, Milliseconds(0));
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_gnomer_item_backup_drive_aura::HandleApply, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
        DoCheckProc += AuraCheckProcFn(spell_gnomer_item_backup_drive_aura::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_gnomer_item_backup_drive_aura::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_gnomer_item_backup_drive_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }

    uint64 _recorded = 0;
    ObjectGuid _target;
};

// =====================================================================================================================
// Gnomeregan: 6000 Volt Capacitor's discharge

// 214254 Volt Discharge (and its tier copies): the engine picks the chain's jumps first, then this drops every jump a
// payout may not reach (out of combat, under a breakable crowd control, on a player's side). A dropped jump is lost,
// not replaced: the chain may end short.
class spell_gnomer_item_volt_discharge : public SpellScript
{
    PrepareSpellScript(spell_gnomer_item_volt_discharge);

    void FilterJumps(std::list<WorldObject*>& targets)
    {
        Unit* wearer = GetCaster();
        if (!wearer)
            return;

        Unit* first = GetExplTargetUnit();
        targets.remove_if([wearer, first](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return unit != first && (!unit || !PayoutReaches(StateOf(wearer, unit)));
        });
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_gnomer_item_volt_discharge::FilterJumps,
            EFFECT_0, TARGET_UNIT_TARGET_ENEMY);
    }
};

// =====================================================================================================================
// Ragefire Chasm: Searing Blade Talisman

// 213510 (and its tier copies): the wearer's own damaging spell (the data keeps critical strikes) on an enemy a payout
// may reach, one roll per cast. The data triggers the tier's 213511 at the enemy hit.
class spell_rfc_item_searing_blade_talisman : public AuraScript
{
    PrepareAuraScript(spell_rfc_item_searing_blade_talisman);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo)
            return false;

        if (!SpellProcCounts(CastOf(wearer, eventInfo), EffectsOf(spellInfo),
            StateOf(wearer, eventInfo.GetActionTarget())))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_rfc_item_searing_blade_talisman::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Scarlet Monastery: Burning Page, Medal of the Proving Ground

// 212028 Burning Page (and its tier copies): each damaging cast of the wearer's own on an enemy a payout may reach
// writes one line (212029, a stack on the wearer); the line that reaches the threshold (effect 1's amount) clears them
// and casts the tier's firebolt (212030) at that enemy.
class spell_sm_item_burning_page : public AuraScript
{
    PrepareAuraScript(spell_sm_item_burning_page);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ SPELL_WRITTEN_LINE, TierSpell(spellInfo, SPELL_PAGE_FIRE) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo)
            return false;

        if (!SpellProcCounts(CastOf(wearer, eventInfo), EffectsOf(spellInfo),
            StateOf(wearer, eventInfo.GetActionTarget())))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;

        Aura const* lines = wearer->GetAura(SPELL_WRITTEN_LINE, wearer->GetGUID());
        uint32 const written = lines ? lines->GetStackAmount() : 0;
        if (!PageBurns(written, aurEff->GetAmount()))
        {
            wearer->CastSpell(wearer, SPELL_WRITTEN_LINE, true, nullptr, aurEff);
            return;
        }

        wearer->RemoveAurasDueToSpell(SPELL_WRITTEN_LINE, wearer->GetGUID());
        wearer->CastSpell(victim, TierSpell(GetSpellInfo(), SPELL_PAGE_FIRE), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dps-trinkets burning page {} burned at {}", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_sm_item_burning_page::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_sm_item_burning_page::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 212031 Medal of the Proving Ground (and its tier copies), on the wearer for 15 sec: each melee ability cast of the
// wearer's own (not an item's) gives one stack of the tier's Proven (the data triggers it); when the 15 sec end, or the
// Use goes any other way, the Proven goes too.
class spell_sm_item_medal_of_the_proving_ground : public AuraScript
{
    PrepareAuraScript(spell_sm_item_medal_of_the_proving_ground);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_PROVEN) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        if (!WearersOwnCast(CastOf(GetTarget(), eventInfo)))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        wearer->RemoveAurasDueToSpell(TierSpell(GetSpellInfo(), SPELL_PROVEN), wearer->GetGUID());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_sm_item_medal_of_the_proving_ground::CheckProc);
        AfterEffectRemove += AuraEffectRemoveFn(spell_sm_item_medal_of_the_proving_ground::HandleRemove, EFFECT_0,
            SPELL_AURA_PROC_TRIGGER_SPELL, AURA_EFFECT_HANDLE_REAL);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Zul'Farrak: Vessel of Lost Souls, Ill-gotten Coin

static SoulVictim SoulVictimOf(Player* wearer, Unit* victim)
{
    SoulVictim soul;
    soul.isPlayer = victim->IsPlayer();
    soul.honorTarget = soul.isPlayer && wearer->isHonorOrXPTarget(victim);
    soul.isCreature = victim->IsCreature();
    soul.critter = victim->IsCritter();
    soul.totem = victim->IsTotem();
    soul.playerControlled = victim->IsControlledByPlayer();
    return soul;
}

// 213810 Vessel of Lost Souls, the Equip: its damage procs trigger the Soulmark by the data. A kill proc (the killing
// blow, the kill of the wearer's pet or totem, a KillCredit assist; Unit::Kill raises it before the death removes the
// victim's auras) takes the soul at once when the enemy carries no Soulmark of the wearer's, since the killing hit's
// own mark is cast at a dead enemy and fails (review L4).
class spell_zf_item_vessel_of_lost_souls_equip : public AuraScript
{
    PrepareAuraScript(spell_zf_item_vessel_of_lost_souls_equip);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_LOST_SOUL, SPELL_SOULMARK });
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        if (!(eventInfo.GetTypeMask() & PROC_FLAG_KILL))
            return;   // a damage proc: the data marks the enemy hit

        PreventDefaultAction();
        Player* wearer = GetTarget()->ToPlayer();
        Unit* victim = eventInfo.GetActionTarget();
        if (!wearer || !victim || !wearer->IsInWorld())
            return;

        bool const marked = victim->HasAura(SPELL_SOULMARK, wearer->GetGUID());
        if (!KillTakesSoul(marked, wearer->IsAlive(), SoulVictimOf(wearer, victim)))
            return;

        wearer->CastSpell(wearer, SPELL_LOST_SOUL, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dps-trinkets vessel {} took a soul: killed {} unmarked", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString());
    }

    void Register() override
    {
        OnEffectProc += AuraEffectProcFn(spell_zf_item_vessel_of_lost_souls_equip::HandleProc, EFFECT_0,
            SPELL_AURA_PROC_TRIGGER_SPELL);
    }
};

// 213811 Soulmark, on an enemy the wearer damaged: ending by that enemy's death gives the wearer, alive and still
// wearing the vessel, one Lost Soul when the death was worth one.
class spell_zf_item_vessel_soulmark : public AuraScript
{
    PrepareAuraScript(spell_zf_item_vessel_soulmark);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_LOST_SOUL, SPELL_VESSEL_OF_LOST_SOULS });
    }

    void HandleRemove(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        AuraApplication const* application = GetTargetApplication();
        bool const byDeath = application && application->GetRemoveMode() == AURA_REMOVE_BY_DEATH;
        if (!byDeath)
            return;

        Unit* caster = GetCaster();
        Player* wearer = caster ? caster->ToPlayer() : nullptr;
        Unit* victim = GetTarget();
        if (!wearer || !wearer->IsInWorld())
            return;

        if (!SoulTaken(byDeath, wearer->IsAlive(), wearer->HasAura(SPELL_VESSEL_OF_LOST_SOULS),
            SoulVictimOf(wearer, victim)))
            return;

        // One more soul (the spell data caps it at 5) and a fresh 2 min.
        wearer->CastSpell(wearer, SPELL_LOST_SOUL, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dps-trinkets vessel {} took a soul: {} died", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_zf_item_vessel_soulmark::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 213813 Release Souls (the Vessel's Use, and its tier copies): refused on a target a payout may not reach (the
// cooldown is not spent); on the hit every soul held goes, one tier's Soul Bolt (213814) a soul.
class spell_zf_item_vessel_of_lost_souls : public SpellScript
{
    PrepareSpellScript(spell_zf_item_vessel_of_lost_souls);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ SPELL_LOST_SOUL, TierSpell(spellInfo, SPELL_SOUL_BOLT) });
    }

    SpellCastResult CheckTarget()
    {
        Unit* wearer = GetCaster();
        if (!wearer || !PayoutReaches(StateOf(wearer, GetExplTargetUnit())))
            return SPELL_FAILED_BAD_TARGETS;

        return SPELL_CAST_OK;
    }

    void HandleHit(SpellEffIndex /*effIndex*/)
    {
        Unit* wearer = GetCaster();
        Unit* target = GetHitUnit();
        if (!wearer || !target)
            return;

        Aura const* souls = wearer->GetAura(SPELL_LOST_SOUL, wearer->GetGUID());
        uint32 const count = ReleaseCount(souls ? souls->GetStackAmount() : 0);
        wearer->RemoveAurasDueToSpell(SPELL_LOST_SOUL, wearer->GetGUID());
        uint32 const bolt = TierSpell(GetSpellInfo(), SPELL_SOUL_BOLT);
        for (uint32 i = 0; i < count; ++i)
            wearer->CastSpell(target, bolt, true);

        LOG_DEBUG(kLog, "dps-trinkets vessel {} released {} soul(s) at {}", wearer->GetGUID().ToString(), count,
            target->GetGUID().ToString());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_zf_item_vessel_of_lost_souls::CheckTarget);
        OnEffectHitTarget += SpellEffectFn(spell_zf_item_vessel_of_lost_souls::HandleHit, EFFECT_0,
            SPELL_EFFECT_DUMMY);
    }
};

// 213815 Heads (the Coin's Use, and its tier copies): half the time the coin lands tails, so heads' aura is not applied
// and the wearer gets the tier's Tails (213816) instead.
class spell_zf_item_ill_gotten_coin : public SpellScript
{
    PrepareSpellScript(spell_zf_item_ill_gotten_coin);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_TAILS) });
    }

    void HandleFlip(SpellEffIndex /*effIndex*/)
    {
        Unit* wearer = GetCaster();
        if (!wearer || !CoinLandsTails(urand(0, 99)))
            return;

        PreventHitAura();
        wearer->CastSpell(wearer, TierSpell(GetSpellInfo(), SPELL_TAILS), true);
        LOG_DEBUG(kLog, "dps-trinkets coin {} landed tails", wearer->GetGUID().ToString());
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_zf_item_ill_gotten_coin::HandleFlip, EFFECT_0,
            SPELL_EFFECT_APPLY_AURA);
    }
};

// =====================================================================================================================
// Blackrock Spire: Smolderweb's Eye

// 206816 Smolderweb's Eye (and its tier copies): refused on a target a payout may not reach (the cooldown is not
// spent), so the poison never pulls.
class spell_brs_item_smolderwebs_eye : public SpellScript
{
    PrepareSpellScript(spell_brs_item_smolderwebs_eye);

    SpellCastResult CheckTarget()
    {
        Unit* wearer = GetCaster();
        if (!wearer || !PayoutReaches(StateOf(wearer, GetExplTargetUnit())))
            return SPELL_FAILED_BAD_TARGETS;

        return SPELL_CAST_OK;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_brs_item_smolderwebs_eye::CheckTarget);
    }
};

// =====================================================================================================================
// Stratholme: Ramstein's Lightning Bolts, Cannonball Runner

// 205674 the pulse (and its tier copies): the area keeps only enemies a payout may reach.
class spell_strat_item_ramsteins_lightning_bolts : public SpellScript
{
    PrepareSpellScript(spell_strat_item_ramsteins_lightning_bolts);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* wearer = GetCaster();
        if (!wearer)
        {
            targets.clear();
            return;
        }

        targets.remove_if([wearer](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return !unit || !PayoutReaches(StateOf(wearer, unit));
        });
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(
            spell_strat_item_ramsteins_lightning_bolts::FilterTargets, EFFECT_0, TARGET_UNIT_SRC_AREA_ENEMY);
    }
};

// 205675 Cannonball Runner (and its tier copies), on the wearer for 10 sec: the look-only Crimson Cannon stands beside
// the wearer; every 2 sec it fires at the wearer's target (its selection, else its victim) when a payout may reach it
// within 40 yd of the cannon and in the cannon's sight; a selection a payout may not reach (dead, friendly) yields to
// the victim. The shot is the cannon's look (205676) and the wearer's tier Cannonball (205677). The cannon goes with
// the Use (or its own timer, 1 sec after).
class spell_strat_item_cannonball_runner : public AuraScript
{
    PrepareAuraScript(spell_strat_item_cannonball_runner);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ SPELL_CANNON_FIRE, TierSpell(spellInfo, SPELL_CANNONBALL) });
    }

    Creature* Cannon() const
    {
        return _cannon ? ObjectAccessor::GetCreature(*GetTarget(), _cannon) : nullptr;
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        // A buff restored at login applies before the player is in the world (Player::_LoadAuras): no cannon then.
        // The shots fall back to firing from the wearer (review L3).
        Unit* wearer = GetTarget();
        if (!wearer->IsInWorld())
            return;

        if (Creature* old = Cannon())
            old->DespawnOrUnsummon();

        _cannon.Clear();
        Position const beside = wearer->GetFirstCollisionPosition(kCannonSpawnDistance, kCannonSpawnAngle);
        uint32 const stayMs = uint32(std::max(GetMaxDuration(), 0)) + kCannonLingerMs;
        if (TempSummon* cannon = wearer->SummonCreature(NPC_CRIMSON_CANNON, beside, TEMPSUMMON_TIMED_DESPAWN, stayMs))
        {
            cannon->SetReactState(REACT_PASSIVE);
            cannon->AttackStop();
            cannon->SetFacingTo(wearer->GetOrientation());
            _cannon = cannon->GetGUID();
        }
    }

    void HandleTick(AuraEffect const* aurEff)
    {
        Unit* wearer = GetTarget();
        Creature* cannon = Cannon();
        Unit* target = WearersTarget(wearer);
        // A dead or friendly selection while the wearer still fights: its victim (review L5).
        if (!PayoutReaches(StateOf(wearer, target)))
            target = wearer->GetVictim();

        WorldObject const* from = cannon ? static_cast<WorldObject const*>(cannon) : wearer;
        bool const inRange = target && from->IsWithinDistInMap(target, kCannonRange);
        bool const inSight = target && from->IsWithinLOSInMap(target);
        if (!CannonFires(wearer->IsAlive(), StateOf(wearer, target), inRange, inSight))
            return;

        if (cannon)
        {
            cannon->SetFacingToObject(target);
            cannon->CastSpell(target, SPELL_CANNON_FIRE, true);
        }

        wearer->CastSpell(target, TierSpell(GetSpellInfo(), SPELL_CANNONBALL), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dps-trinkets cannon {} fired at {}", wearer->GetGUID().ToString(),
            target->GetGUID().ToString());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Creature* cannon = Cannon())
            cannon->DespawnOrUnsummon();   // deferred: the engine removes it on its next update

        _cannon.Clear();
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_strat_item_cannonball_runner::HandleApply, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_strat_item_cannonball_runner::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_strat_item_cannonball_runner::HandleRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }

    ObjectGuid _cannon;
};

void AddSC_dps_trinkets()
{
    RegisterSpellScriptWithArgs(spell_dps_trinket_weapon_proc, "spell_gnomer_item_6000_volt_capacitor");
    RegisterSpellScriptWithArgs(spell_dps_trinket_weapon_proc, "spell_rfc_item_eye_of_the_earthborer");
    RegisterSpellScriptWithArgs(spell_dps_trinket_weapon_proc, "spell_uldaman_item_directive_core");
    RegisterSpellScriptWithArgs(spell_dps_trinket_weapon_proc, "spell_brs_item_heart_of_wyrmthalak");
    RegisterSpellAndAuraScriptPair(spell_gnomer_item_backup_drive, spell_gnomer_item_backup_drive_aura);
    RegisterSpellScript(spell_gnomer_item_volt_discharge);
    RegisterSpellScript(spell_rfc_item_searing_blade_talisman);
    RegisterSpellScript(spell_sm_item_burning_page);
    RegisterSpellScript(spell_sm_item_medal_of_the_proving_ground);
    RegisterSpellScript(spell_zf_item_vessel_of_lost_souls_equip);
    RegisterSpellScript(spell_zf_item_vessel_soulmark);
    RegisterSpellScript(spell_zf_item_vessel_of_lost_souls);
    RegisterSpellScript(spell_zf_item_ill_gotten_coin);
    RegisterSpellScript(spell_brs_item_smolderwebs_eye);
    RegisterSpellScript(spell_strat_item_ramsteins_lightning_bolts);
    RegisterSpellScript(spell_strat_item_cannonball_runner);
}
