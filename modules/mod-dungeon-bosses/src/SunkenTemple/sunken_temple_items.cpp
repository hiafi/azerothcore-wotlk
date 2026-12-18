/*
 * mod-dungeon-bosses, Sunken Temple: the list item effects of the Sunken Temple gear stage (STG-FX, HANDOFF section
 * 4.1; designer text: docs/dungeons/sunken-temple-rework.md ## Loot, decisions 63 and 64). The spells are
 * apps/dbc-tools/source/items/sunken_temple_effects.py and the whelp source/npcs/sunken_temple/items.py; every damage
 * and absorb number is potency, so nothing here sizes a hit. Every effect is scale="budget": its tier copies run the
 * same scripts, so a script never casts a family spell by its base id (TierSpell, ItemSpellCopies::Resolve through the
 * generated ItemSpellCopies.h, gives the tier's copy). Ids are mirrored in SunkenTempleItemsLogic.h; the shared rules
 * are SunkenTempleItemsCommon.h and the engine glue SunkenTempleItemsEngine.h (shared with
 * sunken_temple_hard_mode_items.cpp, which reuses the helper engine).
 *
 *   spell_sunk_item_smoldering_claw        223100, 223102, 223104, 223106, 223108: the melee hit procs (one class,
 *   spell_sunk_item_firebreather           spell_sunk_item_hit_proc, registered under each item's name). The
 *   spell_sunk_item_drakefang_butcher      wearer's own landed melee hit on an enemy a payout may reach, one roll per
 *   spell_sunk_item_blade_of_the_wretched  cast; the data triggers the tier's payout (223101, 223103, 223105,
 *   spell_sunk_item_fist_of_the_damned     223107, 223109).
 *   spell_sunk_item_vial_of_corrupted_blood
 *                                          223110 (Equip): the wearer's own attack or damaging spell on an enemy a
 *                                          payout may reach, one roll per cast; the data infects the enemy hit with
 *                                          the tier's 223111; then the script lands the same tier's 223111 on the
 *                                          nearest other enemy within the radius of the enemy hit that a payout may
 *                                          reach and the enemy hit can see (the jump; none, no jump).
 *   spell_sunk_item_dragons_call           223112 (Equip): the wearer's own melee hit, one roll per cast; the proc
 *                                          casts the tier's clock 223113 on the wearer and calls the whelp.
 *   spell_sunk_item_dragons_call_whelp     223113 the clock: holds the whelp (301385) and the Place it was called
 *                                          in; each tick the whelp spits 223115 and the wearer casts the tier's
 *                                          223114 at the wearer's current target (StrikeWithHelper).
 * The other payouts (223101, 223103, 223105, 223107, 223109, 223111, 223114, 223115) and Shed Scale of the Dreamer's
 * Use (223116) are pure data.
 *
 * Nothing is cast inside an aura removal or a damage calculation: the hit procs cast through their proc data, the
 * Vial's jump and the whelp's call from the proc handler (as the engine's own PROC_TRIGGER_SPELL does), the breaths
 * from the clock's periodic tick, each rechecking the map and instance and finding the whelp again by guid (build
 * LESSONS K1). A replaced whelp fades through DespawnOrUnsummon (deferred to its next update); every whelp is a timed
 * summon. Each jump logs one DEBUG line, "sunk-items vial jump ...", and each call one, "sunk-items dragons call ...",
 * in module.dungeonbosses; the breaths log nothing.
 */

#include "Log.h"
#include "ScriptMgr.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "SunkenTempleItemsEngine.h"
#include "SunkenTempleItemsLogic.h"
#include "Unit.h"

using namespace SunkenTempleItems;
using namespace SunkenTempleItemsEngine;

static constexpr char const* kLog = "module.dungeonbosses";
static constexpr char const* kWhelpScript = "spell_sunk_item_dragons_call_whelp";

// =====================================================================================================================
// Dreamscythe, Morphaz and Hazzas, Jammal'an and Ogom: the melee hit procs

// 223100 Smoldering Claw, 223102 Firebreather, 223104 Drakefang Butcher, 223106 Blade of the Wretched, 223108 Fist of
// the Damned (and their tier copies): the wearer's own landed melee hit may land the item's payout on the enemy hit.
// The payout rule first, then one roll per cast (HitProcRolls: a cleave rolls for its first enemy that passes). The
// data rolls the chance and the internal cooldown and triggers the tier's payout.
class spell_sunk_item_hit_proc : public AuraScript
{
    PrepareAuraScript(spell_sunk_item_hit_proc);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return HitProcRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_sunk_item_hit_proc::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Avatar of Hakkar: Vial of Corrupted Blood

// 223110 (and its tier copies): the hit rule on "your attacks and damaging spells" (the proc row's flags), one roll per
// cast. The data's PROC_TRIGGER_SPELL infects the enemy hit with the tier's 223111; after it the infection jumps once:
// the nearest other enemy within the radius (effect 2's) of the enemy hit that a payout may reach and the enemy hit can
// see gets the same tier's 223111 (JumpTarget). The jump is this script's, never the infection's, so it never jumps
// again; the infection carries SUPPRESS_CASTER_PROCS, so it rolls nothing either.
class spell_sunk_item_vial_of_corrupted_blood : public AuraScript
{
    PrepareAuraScript(spell_sunk_item_vial_of_corrupted_blood);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_VIAL_CORRUPTED_BLOOD) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return HitProcRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void HandleJump(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* enemyHit = eventInfo.GetActionTarget();
        float const radius = GetSpellInfo()->Effects[kVialJumpRadiusEffect].CalcRadius(wearer);
        Unit* next = JumpTarget(wearer, enemyHit, radius);
        if (!next)
            return;

        wearer->CastSpell(next, TierSpell(GetSpellInfo(), SPELL_VIAL_CORRUPTED_BLOOD), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "sunk-items vial jump {} from {} to {}", wearer->GetGUID().ToString(),
            enemyHit->GetGUID().ToString(), next->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_sunk_item_vial_of_corrupted_blood::CheckProc);
        AfterEffectProc += AuraEffectProcFn(spell_sunk_item_vial_of_corrupted_blood::HandleJump, EFFECT_0,
            SPELL_AURA_PROC_TRIGGER_SPELL);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Shade of Eranikus: Dragon's Call

// 223113 the whelp's clock (and its tier copies), on the wearer: it holds the whelp (one per wearer) and the Place it
// was called in. Call summons the whelp beside the wearer for the clock's duration (the wearer's older whelps fade);
// each tick the whelp spits its look and the wearer casts the tier's breath at the wearer's current target, found again
// each tick (StrikeWithHelper; no target a payout may reach, or the whelp gone or out of sight: no breath that tick).
class spell_sunk_item_dragons_call_whelp : public AuraScript
{
    PrepareAuraScript(spell_sunk_item_dragons_call_whelp);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_EMERALD_BREATH), SPELL_EMERALD_BREATH_LOOK });
    }

public:
    void Call()
    {
        Unit* wearer = GetUnitOwner();
        if (!wearer)
            return;

        _whelp = SummonHelper(wearer, NPC_EMERALD_DRAGON_WHELP, HelperLifeMs(GetMaxDuration()));
        _place = PlaceOf(wearer);
        LOG_DEBUG(kLog, "sunk-items dragons call {} whelp {}", wearer->GetGUID().ToString(), _whelp.ToString());
    }

private:
    void HandleTick(AuraEffect const* aurEff)
    {
        StrikeWithHelper(GetTarget(), _whelp, _place, SPELL_EMERALD_BREATH_LOOK,
            TierSpell(GetSpellInfo(), SPELL_EMERALD_BREATH), aurEff);
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_sunk_item_dragons_call_whelp::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
    }

    ObjectGuid _whelp;
    Place _place;
};

// 223112 Dragon's Call (and its tier copies): the hit rule on the wearer's melee hits, one roll per cast. On the proc
// the default cast is prevented (it would not call the whelp); the script casts the tier's clock 223113 on the wearer
// itself and calls the whelp through the clock's script.
class spell_sunk_item_dragons_call : public AuraScript
{
    PrepareAuraScript(spell_sunk_item_dragons_call);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_DRAGONS_CALL_WHELP) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return HitProcRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        uint32 const clockId = TierSpell(GetSpellInfo(), SPELL_DRAGONS_CALL_WHELP);
        wearer->CastSpell(wearer, clockId, true, nullptr, aurEff);
        if (Aura* clock = wearer->GetAura(clockId))
            if (auto* script = clock->GetScript<spell_sunk_item_dragons_call_whelp>(kWhelpScript))
                script->Call();
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_sunk_item_dragons_call::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_sunk_item_dragons_call::HandleProc, EFFECT_0,
            SPELL_AURA_PROC_TRIGGER_SPELL);
    }

    CastStamp _rolled;
};

void AddSC_sunken_temple_items()
{
    RegisterSpellScriptWithArgs(spell_sunk_item_hit_proc, "spell_sunk_item_smoldering_claw");
    RegisterSpellScriptWithArgs(spell_sunk_item_hit_proc, "spell_sunk_item_firebreather");
    RegisterSpellScriptWithArgs(spell_sunk_item_hit_proc, "spell_sunk_item_drakefang_butcher");
    RegisterSpellScriptWithArgs(spell_sunk_item_hit_proc, "spell_sunk_item_blade_of_the_wretched");
    RegisterSpellScriptWithArgs(spell_sunk_item_hit_proc, "spell_sunk_item_fist_of_the_damned");
    RegisterSpellScript(spell_sunk_item_vial_of_corrupted_blood);
    RegisterSpellScript(spell_sunk_item_dragons_call_whelp);
    RegisterSpellScript(spell_sunk_item_dragons_call);
}
