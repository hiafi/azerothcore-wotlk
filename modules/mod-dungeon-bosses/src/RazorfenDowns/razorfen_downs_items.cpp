/*
 * mod-dungeon-bosses, Razorfen Downs: the list item effects of the Razorfen Downs gear stage (RFDG-FX, HANDOFF section
 * 4.1; designer text: docs/dungeons/razorfen-downs-rework.md ## Loot, ruling 29). The spells are
 * apps/dbc-tools/source/items/razorfen_downs_effects.py; every damage and heal number is potency, so nothing here
 * sizes a hit. Every effect is scale="budget": its tier copies run the same scripts, so a script never casts a family
 * spell by its base id (TierSpell, ItemSpellCopies::Resolve through the generated ItemSpellCopies.h, gives the tier's
 * copy). Ids are mirrored in RazorfenDownsItemsLogic.h; the shared rules are RazorfenDownsItemsCommon.h and the engine
 * glue RazorfenDownsItemsEngine.h (shared with razorfen_downs_hard_mode_items.cpp).
 *
 *   spell_rfd_item_cinder_of_the_quenched_idol  218860, 218867, 218869, 218865: the hit procs (one class,
 *   spell_rfd_item_gluttons_cleaver             spell_rfd_item_hit_proc, registered under each item's name). The
 *   spell_rfd_item_coldrage_dagger              wearer's own landed hit (melee and ranged for the Cinder, melee for
 *   spell_rfd_item_hand_of_the_coldbringer      the two weapons, damaging spells or attacks for the Hand's buff: the
 *                                               proc rows) on an enemy a payout may reach, one roll per cast; the data
 *                                               triggers the tier's payout (218861, 218868, 218870, 218866) and, for
 *                                               the Hand, spends one of its 3 charges.
 *   spell_rfd_item_second_helping               218862 Second Helping (Equip, DUMMY with a TAKEN_DAMAGE proc). A hit
 *                                               that leaves the wearer alive below the threshold (effect 1's amount)
 *                                               while Full (218864) is not up feeds it: the wearer gets the lockout
 *                                               and casts the tier's 218863 (the meal) on itself.
 * The payouts (218861, 218863, 218864, 218866, 218868, 218870) are pure data.
 *
 * Nothing is cast inside an aura removal: Second Helping casts from its proc handler (the Ringside Bell's and the
 * Cloak of Dark Protection's shape), the hit procs cast nothing themselves. Every meal logs one DEBUG line,
 * "rfd-items second helping ...", in module.dungeonbosses.
 */

#include "Log.h"
#include "RazorfenDownsItemsEngine.h"
#include "RazorfenDownsItemsLogic.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

using namespace RazorfenDownsItems;
using namespace RazorfenDownsItemsEngine;

static constexpr char const* kLog = "module.dungeonbosses";

// =====================================================================================================================
// The Idol, Glutton, Amnennar the Coldbringer: the hit procs

// 218860 Cinder of the Quenched Idol, 218867 Glutton's Cleaver, 218869 Coldrage Dagger, 218865 Hand of the Coldbringer
// (and their tier copies): the wearer's own landed hit may land the item's payout on the enemy hit. The payout rule
// first, then one roll per cast (HitProcRolls: a cleave, a Multi-Shot or an Arcane Explosion rolls for its first enemy
// that passes; Blizzard's ticks are triggered casts and never proc). The data rolls the chance and the internal
// cooldown (the Hand: 100%, one charge a proc) and triggers the tier's payout.
class spell_rfd_item_hit_proc : public AuraScript
{
    PrepareAuraScript(spell_rfd_item_hit_proc);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return HitProcRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_rfd_item_hit_proc::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Glutton: Second Helping

// 218862 (and its tier copies), on the wearer: any damage taken (a boss's triggered spell too: TRIGGERED_CAN_PROC)
// that leaves the wearer alive below the threshold, with no Full up, feeds it. The wearer gets the lockout first, then
// casts its tier's meal on itself. The DUMMY's default proc does nothing useful, so it is prevented.
class spell_rfd_item_second_helping : public AuraScript
{
    PrepareAuraScript(spell_rfd_item_second_helping);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_SECOND_HELPING_MEAL), SPELL_SECOND_HELPING_FULL });
    }

    bool CheckProc(ProcEventInfo& /*eventInfo*/)
    {
        Unit* wearer = GetTarget();
        AuraEffect const* threshold = GetEffect(EFFECT_0);
        if (!threshold)
            return false;

        MealState state;
        state.wearerAlive = wearer->IsAlive();
        state.belowThreshold = HealthUnderPct(wearer->GetHealth(), wearer->GetMaxHealth(), threshold->GetAmount());
        state.full = wearer->HasAura(SPELL_SECOND_HELPING_FULL);
        return MealServes(state);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, SPELL_SECOND_HELPING_FULL, true);
        wearer->CastSpell(wearer, TierSpell(GetSpellInfo(), SPELL_SECOND_HELPING_MEAL), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "rfd-items second helping fed {}", wearer->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_rfd_item_second_helping::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_rfd_item_second_helping::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

void AddSC_razorfen_downs_items()
{
    RegisterSpellScriptWithArgs(spell_rfd_item_hit_proc, "spell_rfd_item_cinder_of_the_quenched_idol");
    RegisterSpellScriptWithArgs(spell_rfd_item_hit_proc, "spell_rfd_item_gluttons_cleaver");
    RegisterSpellScriptWithArgs(spell_rfd_item_hit_proc, "spell_rfd_item_coldrage_dagger");
    RegisterSpellScriptWithArgs(spell_rfd_item_hit_proc, "spell_rfd_item_hand_of_the_coldbringer");
    RegisterSpellScript(spell_rfd_item_second_helping);
}
