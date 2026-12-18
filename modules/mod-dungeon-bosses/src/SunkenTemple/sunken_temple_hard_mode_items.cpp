/*
 * mod-dungeon-bosses, Sunken Temple: the hard mode item effects of the Sunken Temple gear stage (STG-HM, HANDOFF
 * section 4.3). The rules are SunkenTempleHardModeItemsLogic.h (and STG-FX's SunkenTempleItemsCommon.h); this file is
 * the engine glue, with STG-FX's SunkenTempleItemsEngine.h (the stamp, the payout and ally states, the tier spell,
 * the place and the helper engine). The data is apps/dbc-tools/source/items/sunken_temple_hard_mode_effects.py.
 *
 *   spell_sunk_item_the_dreamers_lid           223140 The Dreamer's Lid (Use). When the sleep runs out (expired only),
 *                                              the wearer's event queue casts 223141 (Wide Awake) on the wearer, if
 *                                              alive and still on that map and instance.
 *   spell_sunk_item_waking_nightmare           223142 (Equip): the wearer's own damaging spell, one roll per cast;
 *                                              the proc casts the tier's clock 223143 on the wearer and calls the
 *                                              whelp.
 *   spell_sunk_item_waking_nightmare_whelp     223143 the clock: holds the whelp (301386) and the Place it was called
 *                                              in; each tick the whelp shows 223145 and the wearer casts the tier's
 *                                              223144 at the wearer's current target (StrikeWithHelper).
 *   spell_sunk_item_shroud_of_the_green_flight 223146 and
 *   spell_sunk_item_band_of_the_banished       223152 (Equip, DUMMY with a TAKEN_DAMAGE proc; one class with the cut
 *                                              and the lockout as arguments): a hit that leaves the wearer alive
 *                                              below the threshold (effect 1's amount) while the item's own lockout
 *                                              (223148 / 223154) is not up: the wearer gets the lockout and the cut
 *                                              (223147 / 223153).
 *   spell_sunk_item_seal_of_the_first_chain    223149 (Equip): the hit rule, one roll per cast; after the data's lash
 *                                              the wearer gains a stack of the tier's 223151.
 *   spell_sunk_item_lash_of_the_first_chain    223150 the lash: its hit is raised by the wearer's First Chain stacks
 *                                              at the cast (SealBonusPct).
 *   spell_sunk_item_jailers_torc               223155 (Equip): the helpful-spell and ally rules, one roll per cast.
 *   spell_sunk_item_jailers_ward               223156 the ward: adds the spell power part of the absorb.
 *   spell_sunk_item_bloodletters_fetish        223157 (Equip): a critical hit of the wearer's own, the hit rule, one
 *                                              check per cast.
 * Wide Awake (223141), the bolt and its look (223144, 223145), the cuts and the lockouts (223147, 223148, 223153,
 * 223154), First Chain (223151) and Bloodletting (223158) are pure data.
 *
 * Nothing is cast inside an aura removal or a damage calculation: the Lid's raise waits on the wearer's event queue,
 * the procs cast from their proc handlers (as the engine's own PROC_TRIGGER_SPELL does), the bolts from the clock's
 * periodic tick, each rechecking the map and instance and finding the whelp again by guid (build LESSONS K1). A
 * replaced whelp fades through DespawnOrUnsummon (deferred to its next update); every whelp is a timed summon. Three
 * DEBUG lines in module.dungeonbosses, one per event: each wake "sunk-hm-items dreamers lid ...", each whelp call
 * "sunk-hm-items waking nightmare ...", each Shroud fade or Band unbinding "sunk-hm-items below a third ..."; the
 * bolts, the lashes, the steps, the wards and the bleeds log nothing.
 */

#include "Log.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "SunkenTempleHardModeItemsLogic.h"
#include "SunkenTempleItemsEngine.h"
#include "Unit.h"

using namespace SunkenTempleHardModeItems;
using namespace SunkenTempleItemsEngine;

static constexpr char const* kLog = "module.dungeonbosses";
static constexpr char const* kWhelpScript = "spell_sunk_item_waking_nightmare_whelp";

// =====================================================================================================================
// The Shade of Eranikus, Wake the Dreamer (hard mode): The Dreamer's Lid

// 223140 The Dreamer's Lid, the Use's aura on the wearer (one spell for every tier, G23): the cut and the sleep are the
// data's. When the aura runs out (AURA_REMOVE_BY_EXPIRE only: not a death, a dispel, a cancel or a logout) the wearer's
// event queue casts Wide Awake on the wearer, if it is alive and still on that map and instance (LidRaises; never
// inside the removal: build LESSONS K1).
class spell_sunk_item_the_dreamers_lid : public AuraScript
{
    PrepareAuraScript(spell_sunk_item_the_dreamers_lid);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_WIDE_AWAKE });
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (GetTargetApplication()->GetRemoveMode() != AURA_REMOVE_BY_EXPIRE)
            return;

        Unit* wearer = GetTarget();
        Place const place = PlaceOf(wearer);
        wearer->m_Events.AddEventAtOffset([wearer, place]()
        {
            if (!LidRaises(true, wearer->IsAlive(), StillThere(wearer, place)))
                return;

            wearer->CastSpell(wearer, SPELL_WIDE_AWAKE, true);
            LOG_DEBUG(kLog, "sunk-hm-items dreamers lid {} awake", wearer->GetGUID().ToString());
        }, Milliseconds(0));
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_sunk_item_the_dreamers_lid::HandleRemove, EFFECT_0,
            SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN, AURA_EFFECT_HANDLE_REAL);
    }
};

// =====================================================================================================================
// The Shade of Eranikus, Wake the Dreamer (hard mode): Waking Nightmare

// 223143 the whelp's clock (and its tier copies) on the wearer: Call() summons the whelp (a look, one per wearer:
// SummonHelper dismisses the wearer's earlier ones) and keeps the place it was called in; each tick StrikeWithHelper
// re-finds the wearer's target and, if the whelp is there and sees it, shows the bolt and casts the tier's bolt.
class spell_sunk_item_waking_nightmare_whelp : public AuraScript
{
    PrepareAuraScript(spell_sunk_item_waking_nightmare_whelp);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_NIGHTMARE_BOLT), SPELL_NIGHTMARE_BOLT_LOOK });
    }

public:
    void Call()
    {
        Unit* wearer = GetUnitOwner();
        if (!wearer)
            return;

        _whelp = SummonHelper(wearer, NPC_NIGHTMARE_WHELP, HelperLifeMs(GetMaxDuration()));
        _place = PlaceOf(wearer);
        LOG_DEBUG(kLog, "sunk-hm-items waking nightmare {} whelp {}", wearer->GetGUID().ToString(),
            _whelp.ToString());
    }

private:
    void HandleTick(AuraEffect const* aurEff)
    {
        StrikeWithHelper(GetTarget(), _whelp, _place, SPELL_NIGHTMARE_BOLT_LOOK,
            TierSpell(GetSpellInfo(), SPELL_NIGHTMARE_BOLT), aurEff);
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_sunk_item_waking_nightmare_whelp::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
    }

    ObjectGuid _whelp;
    Place _place;
};

// 223142 Waking Nightmare (and its tier copies): the hit rule on the wearer's damaging spells, one roll per cast. On
// the proc the default cast is prevented (it would not call the whelp); the script casts the tier's clock 223143 on
// the wearer itself and calls the whelp through the clock's script.
class spell_sunk_item_waking_nightmare : public AuraScript
{
    PrepareAuraScript(spell_sunk_item_waking_nightmare);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_WAKING_NIGHTMARE_WHELP) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return EnemyHitRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        uint32 const clockId = TierSpell(GetSpellInfo(), SPELL_WAKING_NIGHTMARE_WHELP);
        wearer->CastSpell(wearer, clockId, true, nullptr, aurEff);
        if (Aura* clock = wearer->GetAura(clockId))
            if (auto* script = clock->GetScript<spell_sunk_item_waking_nightmare_whelp>(kWhelpScript))
                script->Call();
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_sunk_item_waking_nightmare::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_sunk_item_waking_nightmare::HandleProc, EFFECT_0,
            SPELL_AURA_PROC_TRIGGER_SPELL);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Shroud of the Green Flight (the Shade) and Band of the Banished (Atal'alarion)

// 223146 and 223152 (one spell each for every tier): the data's TAKEN_DAMAGE row reaches this after every hit the
// wearer takes. A hit that leaves the wearer alive below the threshold (effect 1's amount, 33) while the item's own
// lockout is not up (BelowAThirdFires; G20 A: each item its own) gives the wearer the lockout, then the cut.
class spell_sunk_item_below_a_third : public AuraScript
{
public:
    spell_sunk_item_below_a_third(uint32 cutId, uint32 lockoutId) : _cutId(cutId), _lockoutId(lockoutId) { }

    PrepareAuraScript(spell_sunk_item_below_a_third);

private:
    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ _cutId, _lockoutId });
    }

    bool CheckProc(ProcEventInfo& /*eventInfo*/)
    {
        Unit* wearer = GetTarget();
        AuraEffect const* threshold = GetEffect(EFFECT_0);
        if (!threshold)
            return false;

        BelowAThird state;
        state.wearerAlive = wearer->IsAlive();
        state.belowThreshold = HealthUnderPct(wearer->GetHealth(), wearer->GetMaxHealth(), threshold->GetAmount());
        state.lockedOut = wearer->HasAura(_lockoutId);
        return BelowAThirdFires(state);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, _lockoutId, true);
        wearer->CastSpell(wearer, _cutId, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "sunk-hm-items below a third {} cut {}", wearer->GetGUID().ToString(), _cutId);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_sunk_item_below_a_third::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_sunk_item_below_a_third::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    uint32 _cutId;
    uint32 _lockoutId;
};

// =====================================================================================================================
// Atal'alarion, The Wardens Return (hard mode): Seal of the First Chain

// 223149 Seal of the First Chain (and its tier copies): the hit rule on "your attacks and damaging spells" (the proc
// row's flags), one roll per cast. The data's PROC_TRIGGER_SPELL lashes the enemy hit with the tier's 223150 (it reads
// the stacks before this adds one); after it the wearer gains a stack of the tier's First Chain 223151, which also
// refreshes its 10 sec.
class spell_sunk_item_seal_of_the_first_chain : public AuraScript
{
    PrepareAuraScript(spell_sunk_item_seal_of_the_first_chain);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_FIRST_CHAIN) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return EnemyHitRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void HandleStep(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, TierSpell(GetSpellInfo(), SPELL_FIRST_CHAIN), true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_sunk_item_seal_of_the_first_chain::CheckProc);
        AfterEffectProc += AuraEffectProcFn(spell_sunk_item_seal_of_the_first_chain::HandleStep, EFFECT_0,
            SPELL_AURA_PROC_TRIGGER_SPELL);
    }

    CastStamp _rolled;
};

// 223150 the lash (and its tier copies): before the cast the wearer's stacks of the same tier's First Chain and its
// step (the aura's amount) are read; the hit is raised to SealBonusPct of the data's damage (OnHit, before crit and
// mitigation: the Maraudon Shattered Bond precedent). Effect 2 (the chain's beam on the enemy) is the data's.
class spell_sunk_item_lash_of_the_first_chain : public SpellScript
{
    PrepareSpellScript(spell_sunk_item_lash_of_the_first_chain);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_FIRST_CHAIN) });
    }

    void ReadSteps()
    {
        Unit* wearer = GetCaster();
        if (!wearer)
            return;

        uint32 const chainId = TierSpell(GetSpellInfo(), SPELL_FIRST_CHAIN);
        Aura const* chain = wearer->GetAura(chainId);
        if (!chain)
            return;

        _stacks = chain->GetStackAmount();
        if (AuraEffect const* step = chain->GetEffect(EFFECT_0))
            _stepPct = step->GetAmount();

        _maxStacks = static_cast<int32>(chain->GetSpellInfo()->StackAmount);
    }

    void HandleHit()
    {
        SetHitDamage(LashDamage(GetHitDamage(), SealBonusPct(_stacks, _stepPct, _maxStacks)));
    }

    void Register() override
    {
        BeforeCast += SpellCastFn(spell_sunk_item_lash_of_the_first_chain::ReadSteps);
        OnHit += SpellHitFn(spell_sunk_item_lash_of_the_first_chain::HandleHit);
    }

    int32 _stacks = 0;
    int32 _stepPct = 0;
    int32 _maxStacks = 0;
};

// =====================================================================================================================
// Atal'alarion, The Wardens Return (hard mode): Jailer's Torc

// 223155 Jailer's Torc (and its tier copies): "your helpful spells" (G8 A). The data's flags keep landed positive
// spells; this keeps the wearer's own (never an item's, never a self-only spell) on an ally the ward may reach, then
// rolls once per cast. The data's PROC_TRIGGER_SPELL wards the unit the spell landed on with the tier's 223156.
class spell_sunk_item_jailers_torc : public AuraScript
{
    PrepareAuraScript(spell_sunk_item_jailers_torc);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return WardRolls(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(wearer, eventInfo),
            AllyOf(wearer, eventInfo.GetActionTarget()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_sunk_item_jailers_torc::CheckProc);
    }

    CastStamp _rolled;
};

// 223156 Jailer's Ward (and its tier copies): the absorb's spell power part, the generated coefficient times the
// wearer's healing power (WardAbsorb). Not recalculated (an absorb soaks down from its first amount); a new ward from
// the same wearer refreshes it at full.
class spell_sunk_item_jailers_ward : public AuraScript
{
    PrepareAuraScript(spell_sunk_item_jailers_ward);

    void CalculateAmount(AuraEffect const* aurEff, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = false;
        Unit* wearer = GetCaster();
        if (!wearer)
            return;

        SpellInfo const* spellInfo = GetSpellInfo();
        amount = WardAbsorb(amount, spellInfo->Effects[aurEff->GetEffIndex()].BonusMultiplier,
            wearer->SpellBaseHealingBonusDone(spellInfo->GetSchoolMask()));
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_sunk_item_jailers_ward::CalculateAmount, EFFECT_0,
            SPELL_AURA_SCHOOL_ABSORB);
    }
};

// =====================================================================================================================
// Atal'alarion, The Wardens Return (hard mode): Bloodletter's Fetish

// 223157 Bloodletter's Fetish (and its tier copies): a critical landed hit of the wearer's own attack or damaging
// spell on an enemy a payout may reach, one check per cast (FetishRolls). The data's PROC_TRIGGER_SPELL bleeds the
// enemy crit with the tier's 223158; a later bleed from the same wearer refreshes it (no stacks).
class spell_sunk_item_bloodletters_fetish : public AuraScript
{
    PrepareAuraScript(spell_sunk_item_bloodletters_fetish);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return FetishRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()), eventInfo.GetHitMask());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_sunk_item_bloodletters_fetish::CheckProc);
    }

    CastStamp _rolled;
};

void AddSC_sunken_temple_hard_mode_items()
{
    RegisterSpellScript(spell_sunk_item_the_dreamers_lid);
    RegisterSpellScript(spell_sunk_item_waking_nightmare_whelp);
    RegisterSpellScript(spell_sunk_item_waking_nightmare);
    RegisterSpellScriptWithArgs(spell_sunk_item_below_a_third, "spell_sunk_item_shroud_of_the_green_flight",
        SPELL_FADE_INTO_THE_DREAM, SPELL_DREAM_SPENT);
    RegisterSpellScriptWithArgs(spell_sunk_item_below_a_third, "spell_sunk_item_band_of_the_banished", SPELL_UNBOUND,
        SPELL_BOUND_AGAIN);
    RegisterSpellScript(spell_sunk_item_seal_of_the_first_chain);
    RegisterSpellScript(spell_sunk_item_lash_of_the_first_chain);
    RegisterSpellScript(spell_sunk_item_jailers_torc);
    RegisterSpellScript(spell_sunk_item_jailers_ward);
    RegisterSpellScript(spell_sunk_item_bloodletters_fetish);
}
