/*
 * mod-dungeon-bosses, Molten Core: the hard mode item effect scripts of the Molten Core gear stage (HM, HANDOFF
 * sections 20 and 22; designer text: docs/dungeons/molten-core-rework.md ## Loot). The spells are
 * apps/dbc-tools/source/items/molten_core_hard_mode_effects.py; every number is spell data (potency, ratings, stats,
 * stacks, chances, cooldowns, charges, radii, target caps, thresholds), so nothing here sizes an effect. Every hard
 * mode item has one tier (81 Epic): no tier copies, the scripts cast the declared ids. Ids are mirrored in
 * MoltenCoreHardModeItemsLogic.h; the shared rules are MoltenCoreItemsCommon.h and the engine glue
 * MoltenCoreItemsEngine.h (both FX's, shared with list_items.cpp).
 *
 *   spell_mc_item_hm_enemy_hit                 224680 Splitting Blow, 224682 Living Meteor, 224709 Wrath of the
 *                                              Firelord (Equip): the wearer's own hit on an enemy a payout may reach,
 *                                              one roll per cast; the data casts the payout at the enemy hit.
 *   spell_mc_item_hm_area_payout               224681, 224683, 224710 (the payouts): the area keeps the enemy hit,
 *                                              then the nearest enemies a payout may reach that it sees, MaxTargets.
 *   spell_mc_item_brand_of_the_seven_runes     224684 (Use aura): each own cast, once, adds a rune 224685 whose time
 *                                              is pinned to the Use's.
 *   spell_mc_item_heart_of_the_living_flame    224686 (Use aura): the heal rules, once per cast; the data casts the
 *                                              flame 224687 on the healed ally.
 *   spell_mc_item_purging_flame_signet         224693 (Equip): an own cast of a spell with a base cooldown of the
 *                                              aura's amount in sec or more, once per cast: 224694 on the wearer.
 *   spell_mc_item_mantle_of_the_rising_tide    224702 (Equip): the heal rules, once per cast; after the data's heal,
 *                                              224703 on the lowest injured group member within 10 yd of the healed.
 *   spell_mc_item_bracers_of_the_seven_embers  224706 (Equip): a hit that leaves the wearer alive below 35% while
 *                                              224708 is not up: 224708, then 224707.
 *   spell_mc_item_cauterizing_ember            224711 (Equip): the heal rules and the ally below 35% before the heal,
 *                                              once per cast; the data casts the shield 224712 on the healed ally.
 *   spell_mc_item_one_hit_shield               224705 the Pearl's Fire shield and
 *   spell_mc_item_cauterize                    224712 the Ember's shield (one class, the spell power part an
 *                                              argument): the first hit it soaks ends it.
 * The Cooled Magma Heart, the Mantle of the Seven Brands, Tidecarver, Frozen Ember, the Waterlord's Scepter, the
 * Pearl's proc and every other payout are pure data.
 *
 * Nothing is cast inside a damage calculation or an absorb: the casts run from proc handlers (as the engine's own
 * PROC_TRIGGER_SPELL does). One DEBUG line in module.dungeonbosses per Signet raise and per Bracers raise,
 * "mc-hm-items ..."; the rest log nothing.
 */

#include "Group.h"
#include "Log.h"
#include "MoltenCoreHardModeItemsLogic.h"
#include "MoltenCoreItemsEngine.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <list>
#include <vector>

using namespace MoltenCoreHardModeItems;
using namespace MoltenCoreItemsEngine;

static constexpr char const* kLog = "module.dungeonbosses";

// The tide's second ally: the wearer and its group or raid members (players only; AllyOf fills the rest of the rule).
static std::vector<Unit*> TideCandidatesOf(Unit* wearer)
{
    std::vector<Unit*> units;
    units.push_back(wearer);
    Player* player = wearer->ToPlayer();
    Group* group = player ? player->GetGroup() : nullptr;
    if (!group)
        return units;

    for (GroupReference* itr = group->GetFirstMember(); itr; itr = itr->next())
        if (Player* member = itr->GetSource())
            if (member != wearer)
                units.push_back(member);

    return units;
}

// =====================================================================================================================
// Ragnaros (hard mode): Splitting Blow, Living Meteor; Hydraxian Waterlords (hard mode): Wrath of the Firelord

// 224680, 224682 and 224709 (Equip): the wearer's own hit (never an item's spell) on an enemy a payout may reach, then
// the cast's one roll (EnemyHitRolls). The data's PROC_TRIGGER_SPELL casts the payout at the enemy hit.
class spell_mc_item_hm_enemy_hit : public AuraScript
{
    PrepareAuraScript(spell_mc_item_hm_enemy_hit);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return EnemyHitRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mc_item_hm_enemy_hit::CheckProc);
    }

    CastStamp _rolled;
};

// 224681, 224683 and 224710 (the payouts): cast at the enemy hit's spot (TARGET_DEST_TARGET_ENEMY), the area
// (TARGET_UNIT_DEST_AREA_ENEMY) keeps the enemy hit first, then the nearest enemies a payout may reach that the enemy
// hit can see, MaxTargets in all (FilterArea; the spell ignores line of sight from the wearer). No enemy hit (it died
// before the cast): nothing.
class spell_mc_item_hm_area_payout : public SpellScript
{
    PrepareSpellScript(spell_mc_item_hm_area_payout);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* wearer = GetCaster();
        Unit* enemyHit = GetExplTargetUnit();
        if (!wearer || !enemyHit)
        {
            targets.clear();
            return;
        }

        FilterArea(wearer, enemyHit, targets, enemyHit, GetSpellInfo()->MaxAffectedTargets);
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mc_item_hm_area_payout::FilterTargets, EFFECT_0,
            TARGET_UNIT_DEST_AREA_ENEMY);
    }
};

// =====================================================================================================================
// Ragnaros (hard mode): Brand of the Seven Runes

// 224684, the Use's aura on the wearer: the data's cast-phase row reaches the check once per cast; the wearer's own
// cast (never an item's), once (RuneLights). Each lights a rune: a stack of 224685 on the wearer (its CumulativeAura
// caps it at 7), whose time is then set to what the Use has left, so the runes end with it.
class spell_mc_item_brand_of_the_seven_runes : public AuraScript
{
    PrepareAuraScript(spell_mc_item_brand_of_the_seven_runes);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_BURNING_RUNE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        return RuneLights(_lit, StampOf(eventInfo.GetProcSpell()), CastOf(GetTarget(), eventInfo));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, SPELL_BURNING_RUNE, true, nullptr, aurEff);
        Aura* rune = wearer->GetAura(SPELL_BURNING_RUNE, wearer->GetGUID());
        if (!rune)
            return;

        rune->SetMaxDuration(GetAura()->GetDuration());
        rune->SetDuration(GetAura()->GetDuration());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mc_item_brand_of_the_seven_runes::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mc_item_brand_of_the_seven_runes::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }

    CastStamp _lit;
};

// =====================================================================================================================
// Ragnaros (hard mode): Heart of the Living Flame

// 224686, the Use's aura on the wearer: the heal rules (HealRolls), once per cast. The data's PROC_TRIGGER_SPELL casts
// the flame 224687 on the healed ally (the action target: the wearer is the actor).
class spell_mc_item_heart_of_the_living_flame : public AuraScript
{
    PrepareAuraScript(spell_mc_item_heart_of_the_living_flame);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return HealRolls(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(wearer, eventInfo),
            AllyOf(wearer, eventInfo.GetActionTarget()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mc_item_heart_of_the_living_flame::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Hydraxian Waterlords (hard mode): Purging Flame Signet

// 224693 (Equip, Q18 A): the data's cast-phase row reaches the check once per cast. The wearer's own cast (never an
// item's) of a spell whose base cooldown (the larger of RecoveryTime and CategoryRecoveryTime, before Cooldown Haste)
// is the threshold (effect 1's amount, 60 sec) or more, once per cast (SignetFires): Purging Flame 224694 on the
// wearer (a new one refreshes it). The proc row carries a 60 sec internal cooldown (data, user ruling HM-Q1 C); the
// engine starts it after this check passed, so a cast the check refuses never spends it.
class spell_mc_item_purging_flame_signet : public AuraScript
{
    PrepareAuraScript(spell_mc_item_purging_flame_signet);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_PURGING_FLAME });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* cast = eventInfo.GetSpellInfo();
        AuraEffect const* threshold = GetEffect(EFFECT_0);
        if (!cast || !threshold)
            return false;

        return SignetFires(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(GetTarget(), eventInfo),
            cast->RecoveryTime, cast->CategoryRecoveryTime, threshold->GetAmount());
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, SPELL_PURGING_FLAME, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "mc-hm-items purging flame {} from {}", wearer->GetGUID().ToString(),
            eventInfo.GetSpellInfo() ? eventInfo.GetSpellInfo()->Id : 0);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mc_item_purging_flame_signet::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mc_item_purging_flame_signet::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Hydraxian Waterlords (hard mode): Mantle of the Rising Tide

// 224702 (Equip): the heal rules (HealRolls), once per cast. The data's PROC_TRIGGER_SPELL heals the healed ally with
// 224703; after it, the wearer casts 224703 on the group or raid member (the wearer included) within 10 yd of the
// healed ally, in its sight, injured, not the healed ally, with the lowest health percent (PickTide); none, nothing.
class spell_mc_item_mantle_of_the_rising_tide : public AuraScript
{
    PrepareAuraScript(spell_mc_item_mantle_of_the_rising_tide);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_RISING_TIDE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return HealRolls(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(wearer, eventInfo),
            AllyOf(wearer, eventInfo.GetActionTarget()));
    }

    void HandleSecondTide(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* healed = eventInfo.GetActionTarget();
        if (!healed || !healed->IsInWorld())
            return;

        std::vector<Unit*> const units = TideCandidatesOf(wearer);
        std::vector<TideCandidate> candidates;
        candidates.reserve(units.size());
        for (Unit* unit : units)
        {
            TideCandidate candidate;
            candidate.ally = AllyOf(wearer, unit);
            candidate.isHealed = unit == healed;
            if (candidate.ally.exists && !candidate.isHealed)
            {
                candidate.inRange = healed->IsWithinDist(unit, kRisingTideRadius);
                candidate.inSight = candidate.inRange && healed->IsWithinLOSInMap(unit);
                candidate.health = unit->GetHealth();
                candidate.maxHealth = unit->GetMaxHealth();
            }

            candidates.push_back(candidate);
        }

        std::size_t const picked = PickTide(candidates.data(), candidates.size());
        if (picked >= units.size())
            return;

        wearer->CastSpell(units[picked], SPELL_RISING_TIDE, true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mc_item_mantle_of_the_rising_tide::CheckProc);
        AfterEffectProc += AuraEffectProcFn(spell_mc_item_mantle_of_the_rising_tide::HandleSecondTide, EFFECT_0,
            SPELL_AURA_PROC_TRIGGER_SPELL);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Hydraxian Waterlords (hard mode): Bracers of the Seven Embers

// 224706 (Equip): the data's TAKEN_DAMAGE row reaches this after every hit the wearer takes. A hit that leaves the
// wearer alive below the threshold (effect 1's amount, 35) while Embers Spent 224708 is not up (EmbersFire) gives the
// wearer the lockout, then Seven Embers 224707.
class spell_mc_item_bracers_of_the_seven_embers : public AuraScript
{
    PrepareAuraScript(spell_mc_item_bracers_of_the_seven_embers);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_SEVEN_EMBERS, SPELL_EMBERS_SPENT });
    }

    bool CheckProc(ProcEventInfo& /*eventInfo*/)
    {
        Unit* wearer = GetTarget();
        AuraEffect const* threshold = GetEffect(EFFECT_0);
        if (!threshold)
            return false;

        BelowThreshold state;
        state.wearerAlive = wearer->IsAlive();
        state.belowThreshold = HealthUnderPct(wearer->GetHealth(), wearer->GetMaxHealth(), threshold->GetAmount());
        state.lockedOut = wearer->HasAura(SPELL_EMBERS_SPENT);
        return EmbersFire(state);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, SPELL_EMBERS_SPENT, true);
        wearer->CastSpell(wearer, SPELL_SEVEN_EMBERS, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "mc-hm-items seven embers {}", wearer->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mc_item_bracers_of_the_seven_embers::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mc_item_bracers_of_the_seven_embers::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

// =====================================================================================================================
// Hydraxian Waterlords (hard mode): Cauterizing Ember

// 224711 (Equip): the heal rules and the healed ally below the threshold (effect 2's amount, 35) before the heal (its
// health less the heal's effective part), then the cast's one roll (CauterizeRolls). The data's PROC_TRIGGER_SPELL
// shields the healed ally with 224712.
class spell_mc_item_cauterizing_ember : public AuraScript
{
    PrepareAuraScript(spell_mc_item_cauterizing_ember);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* healed = eventInfo.GetActionTarget();
        HealInfo const* heal = eventInfo.GetHealInfo();
        AuraEffect const* threshold = GetEffect(EFFECT_1);
        if (!healed || !heal || !threshold)
            return false;

        return CauterizeRolls(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(wearer, eventInfo),
            AllyOf(wearer, healed), HealthBeforeHeal(healed->GetHealth(), heal->GetEffectiveHeal()),
            healed->GetMaxHealth(), threshold->GetAmount());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mc_item_cauterizing_ember::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// The one-hit shields: 224705 Quenched Ember (the Pearl's, base potency only) and 224712 Cauterize (the Ember's, spell
// power potency: `spellPower` adds the generated coefficient times the caster's healing power, WardAbsorb, not
// recalculated). The first hit the shield soaks ends it: after the absorb the amount is set to what was just absorbed,
// so the engine's own subtraction leaves nothing and removes the aura (Unit::CalcAbsorbResist).
class spell_mc_item_one_hit_shield : public AuraScript
{
public:
    explicit spell_mc_item_one_hit_shield(bool spellPower) : _spellPower(spellPower) { }

    PrepareAuraScript(spell_mc_item_one_hit_shield);

private:
    void CalculateAmount(AuraEffect const* aurEff, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = false;
        if (!_spellPower)
            return;

        Unit* caster = GetCaster();
        if (!caster)
            return;

        SpellInfo const* spellInfo = GetSpellInfo();
        amount = WardAbsorb(amount, spellInfo->Effects[aurEff->GetEffIndex()].BonusMultiplier,
            caster->SpellBaseHealingBonusDone(spellInfo->GetSchoolMask()));
    }

    void SpendOnFirstHit(AuraEffect* aurEff, DamageInfo& /*dmgInfo*/, uint32& absorbAmount)
    {
        aurEff->SetAmount(static_cast<int32>(absorbAmount));
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_mc_item_one_hit_shield::CalculateAmount, EFFECT_0,
            SPELL_AURA_SCHOOL_ABSORB);
        AfterEffectAbsorb += AuraEffectAbsorbFn(spell_mc_item_one_hit_shield::SpendOnFirstHit, EFFECT_0);
    }

    bool _spellPower;
};

void AddSC_molten_core_hard_mode_items()
{
    RegisterSpellScript(spell_mc_item_hm_enemy_hit);
    RegisterSpellScript(spell_mc_item_hm_area_payout);
    RegisterSpellScript(spell_mc_item_brand_of_the_seven_runes);
    RegisterSpellScript(spell_mc_item_heart_of_the_living_flame);
    RegisterSpellScript(spell_mc_item_purging_flame_signet);
    RegisterSpellScript(spell_mc_item_mantle_of_the_rising_tide);
    RegisterSpellScript(spell_mc_item_bracers_of_the_seven_embers);
    RegisterSpellScript(spell_mc_item_cauterizing_ember);
    RegisterSpellScriptWithArgs(spell_mc_item_one_hit_shield, "spell_mc_item_one_hit_shield", false);
    RegisterSpellScriptWithArgs(spell_mc_item_one_hit_shield, "spell_mc_item_cauterize", true);
}
