/*
 * mod-dungeon-bosses, Molten Core: the list item effect scripts of the Molten Core gear stage (FX, HANDOFF section 16;
 * designer text: docs/dungeons/molten-core-rework.md ## Loot). The spells are
 * apps/dbc-tools/source/items/molten_core_effects.py; every number is spell data (potency, ratings, stats, chances,
 * cooldowns, charges, radius, target caps), so nothing here sizes an effect. Every scaled effect's tier copies run the
 * same scripts (ItemSpellCopies through the generated ItemSpellCopies.h). Ids are mirrored in
 * MoltenCoreListItemsLogic.h; the shared rules are MoltenCoreItemsCommon.h and the engine glue MoltenCoreItemsEngine.h
 * (both shared with hard_mode_items.cpp). Fifteen of the eighteen effects are pure data; three need a script:
 *
 *   spell_mc_item_lifted_doom      224600 (Use aura): the wearer's own heal on a living friendly unit, one charge per
 *                                  cast; the data casts the tier's 224601 on the healed unit; then one curse (else one
 *                                  magic effect) harmful to that unit is removed.
 *   spell_mc_item_earthshaker      224605 (the stun): its area keeps the enemy hit and the enemies a payout may reach,
 *                                  in sight of the enemy hit, nearest first, MaxTargets (5) in all.
 *   spell_mc_item_thunderstrike    224623 (Chain Lightning): the enemy hit is always struck (the engine adds it
 *                                  before the script); its jumps keep only enemies a payout may reach, so the chain
 *                                  targets (3) in all at most.
 *
 * Nothing is cast here: the heal is the aura's own PROC_TRIGGER_SPELL, the two filters cut a target list. The dispel
 * runs from the proc handler (as a Cleanse would from its effect) and logs one DEBUG line, "mc-items lifted doom
 * ...", in module.dungeonbosses; the filters log nothing.
 */

#include "Log.h"
#include "MoltenCoreItemsEngine.h"
#include "MoltenCoreListItemsLogic.h"
#include "ScriptMgr.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <list>
#include <vector>

using namespace MoltenCoreListItems;
using namespace MoltenCoreItemsEngine;

static constexpr char const* kLog = "module.dungeonbosses";

static DispelKind KindOf(SpellInfo const* spellInfo)
{
    if (spellInfo->Dispel == DISPEL_CURSE)
        return DispelKind::Curse;

    if (spellInfo->Dispel == DISPEL_MAGIC)
        return DispelKind::Magic;

    return DispelKind::Other;
}

// =====================================================================================================================
// Lucifron: Lucifron's Lifted Doom

// 224600 (and its tier copies), the Use's aura: the wearer's own heal on a living friendly unit, one charge per cast
// (HealSpendsCharge: the filters first, then the cast's one charge). The data's PROC_TRIGGER_SPELL casts the tier's
// 224601 on the healed unit (the action target: the wearer is the actor). After it, one curse harmful to the healed
// unit is removed, else one harmful magic effect (PickDispel over Unit::GetDispellableAuraList, the list a friendly
// Cleanse reads), with this Use as the dispelling spell.
class spell_mc_item_lifted_doom : public AuraScript
{
    PrepareAuraScript(spell_mc_item_lifted_doom);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return HealSpendsCharge(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(wearer, eventInfo));
    }

    void HandleDispel(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* healed = eventInfo.GetActionTarget();
        if (!healed || !healed->IsInWorld() || !healed->IsAlive())
            return;

        DispelChargesList dispellable;
        healed->GetDispellableAuraList(wearer, (1 << DISPEL_CURSE) | (1 << DISPEL_MAGIC), dispellable, GetSpellInfo());
        std::vector<Aura*> auras;
        std::vector<DispelKind> kinds;
        for (auto const& entry : dispellable)
        {
            auras.push_back(entry.first);
            kinds.push_back(KindOf(entry.first->GetSpellInfo()));
        }

        std::size_t const picked = PickDispel(kinds.data(), kinds.size());
        if (picked >= auras.size())
            return;

        Aura* aura = auras[picked];
        uint32 const removedId = aura->GetId();
        healed->RemoveAurasDueToSpellByDispel(removedId, GetId(), aura->GetCasterGUID(), wearer);
        LOG_DEBUG(kLog, "mc-items lifted doom {} removed {} from {}", wearer->GetGUID().ToString(), removedId,
            healed->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mc_item_lifted_doom::CheckProc);
        AfterEffectProc += AuraEffectProcFn(spell_mc_item_lifted_doom::HandleDispel, EFFECT_0,
            SPELL_AURA_PROC_TRIGGER_SPELL);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Magmadar: Earthshaker

// 224605 the stun (one spell for both tiers): cast at the enemy hit's spot (TARGET_DEST_TARGET_ENEMY), its area
// (TARGET_UNIT_DEST_AREA_ENEMY, 5 yd) keeps the enemy hit first, then the nearest enemies a payout may reach that the
// enemy hit can see, MaxTargets in all (FilterArea; the spell ignores line of sight from the wearer). No enemy hit (it
// died before the cast): nothing.
class spell_mc_item_earthshaker : public SpellScript
{
    PrepareSpellScript(spell_mc_item_earthshaker);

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
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mc_item_earthshaker::FilterTargets, EFFECT_0,
            TARGET_UNIT_DEST_AREA_ENEMY);
    }
};

// =====================================================================================================================
// Sulfuron Harbinger: Thunderstrike

// 224623 Chain Lightning (and its tier copies): the engine's chain (TARGET_UNIT_TARGET_ENEMY, 3 targets, the magic
// 10 yd jump) hands the script only the jumps, at most ChainTarget - 1 of them (Spell::SelectImplicitChainTargets adds
// the enemy hit earlier, so it is always struck and never in this list). The filter keeps the jumps to enemies a
// payout may reach that the enemy hit can see, in the engine's order (FilterArea; the cap passed is ChainTarget, which
// the list never exceeds, so the total stays at 3). A jump removed stays removed (the chain is not searched again), so
// a pack with a crowd-controlled enemy may take fewer jumps.
class spell_mc_item_thunderstrike : public SpellScript
{
    PrepareSpellScript(spell_mc_item_thunderstrike);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* wearer = GetCaster();
        Unit* enemyHit = GetExplTargetUnit();
        if (!wearer || !enemyHit)
        {
            targets.clear();
            return;
        }

        FilterArea(wearer, enemyHit, targets, enemyHit, GetSpellInfo()->Effects[EFFECT_0].ChainTarget);
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mc_item_thunderstrike::FilterTargets, EFFECT_0,
            TARGET_UNIT_TARGET_ENEMY);
    }
};

void AddSC_molten_core_list_items()
{
    RegisterSpellScript(spell_mc_item_lifted_doom);
    RegisterSpellScript(spell_mc_item_earthshaker);
    RegisterSpellScript(spell_mc_item_thunderstrike);
}
