/*
 * mod-dungeon-bosses, Razorfen Downs: the hard mode item effects of the Razorfen Downs gear stage (RFDG-HM, HANDOFF
 * section 4.3; designer text: docs/dungeons/razorfen-downs-rework.md ## Loot, "Hard mode: Amnennar the Coldbringer, The
 * Long Cold", ruling 29). The spells are apps/dbc-tools/source/items/razorfen_downs_hard_mode_effects.py; every damage
 * and absorb number is potency, so nothing here sizes one. The Rimeblade and the Shroud (scale="budget") carry their
 * own copies on every tier above 71, bound to the same scripts; each copy's PROC_TRIGGER_SPELL names its own tier's
 * payout, so no script casts a payout by id. Ids are mirrored in RazorfenDownsHardModeItemsLogic.h; the shared rules
 * are RazorfenDownsItemsCommon.h and the shared engine glue RazorfenDownsItemsEngine.h.
 *
 *   spell_rfd_item_longclimb_greaves             218890 Longclimb Greaves (Equip, PERIODIC_DUMMY every 0.5 sec, amount
 *                                                = the cut). Every movement slow on the wearer that it owns alone is
 *                                                cut by the amount; the tick re-cuts what the engine recalculated, and
 *                                                the wearer's event queue restores the cuts when the Greaves come off.
 *   RazorfenDownsLongclimbHook (UnitScript)      cuts a slow on a Greaves wearer at once: after every new aura and
 *                                                every stack or refresh of one (UnitScript::OnAuraApply).
 *   spell_rfd_item_rimeblade_of_the_coldbringer  218891 Rimeblade (Equip). The wearer's own damaging spell (not an
 *                                                item's) whose direct hit crit, on an enemy a payout may reach, one
 *                                                check per cast; the data casts the tier's nova 218892 on it.
 *   spell_rfd_item_rimeblade_nova                218892 the nova: the half to the others keeps enemies a payout may
 *                                                reach, in sight of the struck enemy, never the struck enemy; the
 *                                                nearest 5.
 *   spell_rfd_item_shroud_of_the_frost_spectre   218893 Shroud (Equip). A helpful spell of the wearer's own on an ally
 *                                                the coat may reach, one roll per cast; the data casts the tier's coat
 *                                                218894 on it.
 *   spell_rfd_item_rime_coat                     218894 Rime Coat: adds the spell power part of the absorb.
 *
 * Nothing is cast inside an aura removal: the Rimeblade and the Shroud cast through their proc data, the Greaves's
 * restore runs from the wearer's event queue (build LESSONS K1). The Greaves changes the amount of an aura effect only
 * (AuraEffect::ChangeAmount, as Aura::SetStackAmount does), never from inside the aura list it reads (the effects are
 * copied first: ChangeAmount re-registers the effect). Every action logs one DEBUG line, "rfd-hm-items <effect> ...",
 * in module.dungeonbosses.
 */

#include "RazorfenDownsHardModeItemsLogic.h"
#include "RazorfenDownsItemsEngine.h"
#include "Log.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <algorithm>
#include <list>
#include <vector>

using namespace RazorfenDownsHardModeItems;
using namespace RazorfenDownsItemsEngine;

static constexpr char const* kLog = "module.dungeonbosses";
static constexpr char const* kGreavesScript = "spell_rfd_item_longclimb_greaves";

// =====================================================================================================================
// Amnennar the Coldbringer, The Long Cold: Longclimb Greaves

namespace
{
    // One cut slow effect: the aura's caster, spell and effect index find it again on the wearer.
    struct GreavesCutEntry
    {
        ObjectGuid caster;
        uint32 spellId = 0;
        uint8 effIndex = 0;
        SlowRecord record;
    };

    SlowEffect SlowOf(Unit const* wearer, AuraEffect const* effect)
    {
        Aura const* aura = effect->GetBase();
        SlowEffect slow;
        slow.decreaseSpeed = effect->GetAuraType() == SPELL_AURA_MOD_DECREASE_SPEED;
        slow.amount = effect->GetAmount();
        slow.unitAura = aura->GetType() == UNIT_AURA_TYPE;
        slow.ownedByWearer = aura->GetOwner() == wearer;
        slow.area = aura->IsArea();
        return slow;
    }

    // The effect a record stands for, if the wearer still carries it.
    AuraEffect* EffectOf(Unit* wearer, GreavesCutEntry const& entry)
    {
        Aura* aura = wearer->GetAura(entry.spellId, entry.caster);
        return aura ? aura->GetEffect(entry.effIndex) : nullptr;
    }

    // The Greaves restore (from the wearer's event queue, never inside the aura removal): each cut still in place goes
    // back to its uncut amount.
    void RestoreCuts(Unit* wearer, std::vector<GreavesCutEntry> const& entries)
    {
        for (GreavesCutEntry const& entry : entries)
        {
            AuraEffect* effect = EffectOf(wearer, entry);
            if (!effect)
                continue;

            Aura const* aura = effect->GetBase();
            SlowSeen const seen = ReadSlow(entry.record, effect->GetAmount(), aura->GetStackAmount(),
                aura->GetCaster() != nullptr);
            int32 const restored = RestoredAmount(entry.record, seen, effect->GetAmount(), aura->GetStackAmount());
            if (restored == effect->GetAmount())
                continue;

            effect->ChangeAmount(restored, false);
            LOG_DEBUG(kLog, "rfd-hm-items longclimb greaves {} restored {} to {}", wearer->GetGUID().ToString(),
                entry.spellId, restored);
        }
    }
}

// 218890 Longclimb Greaves, on the wearer (one spell for every tier). Every SPELL_AURA_MOD_DECREASE_SPEED effect with a
// negative amount on an aura the wearer owns alone is cut by effect 1's amount (GreavesCut, CutSlowAmount). The unit
// hook below calls HoldAura at once for a new or restacked slow; the 0.5 sec tick sweeps every slow, so a cut the
// engine undid without a hook (a stack taken off, a dispel of one stack) comes back within the tick. A record per
// effect tells the script's own cut (Held), the engine's casterless rescale (Scaled) and a recalculation (Fresh)
// apart. When the Greaves come off, the wearer's event queue restores the cuts (or hands them to a Greaves aura put on
// again meanwhile).
class spell_rfd_item_longclimb_greaves : public AuraScript
{
    PrepareAuraScript(spell_rfd_item_longclimb_greaves);

public:
    // Cut (or keep cut) every slow effect of `slow` on the wearer.
    void HoldAura(Aura* slow)
    {
        Unit* wearer = GetUnitOwner();
        if (!wearer || !slow)
            return;

        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
            if (AuraEffect* effect = slow->GetEffect(i))
                if (effect->GetAuraType() == SPELL_AURA_MOD_DECREASE_SPEED)
                    HoldEffect(wearer, effect);
    }

    // A record the wearer's previous Greaves aura left (the restore found this one in its place): kept unless this
    // aura already holds the effect.
    void Adopt(GreavesCutEntry const& entry)
    {
        if (!Find(entry.caster, entry.spellId, entry.effIndex))
            _cuts.push_back(entry);
    }

private:
    int32 CutPct() const
    {
        AuraEffect const* cut = GetEffect(EFFECT_0);
        return cut ? cut->GetAmount() : 0;
    }

    GreavesCutEntry* Find(ObjectGuid caster, uint32 spellId, uint8 effIndex)
    {
        for (GreavesCutEntry& entry : _cuts)
            if (entry.caster == caster && entry.spellId == spellId && entry.effIndex == effIndex)
                return &entry;

        return nullptr;
    }

    void HoldEffect(Unit* wearer, AuraEffect* effect)
    {
        if (!GreavesCut(SlowOf(wearer, effect)))
            return;

        Aura const* aura = effect->GetBase();
        uint8 const stacks = aura->GetStackAmount();
        int32 const amount = effect->GetAmount();
        GreavesCutEntry* entry = Find(aura->GetCasterGUID(), aura->GetId(), uint8(effect->GetEffIndex()));
        SlowSeen const seen = ReadSlow(entry ? entry->record : SlowRecord{}, amount, stacks,
            aura->GetCaster() != nullptr);
        if (seen == SlowSeen::Held)
            return;

        if (seen == SlowSeen::Scaled)
        {
            entry->record = Rescaled(entry->record, amount, stacks);
            return;
        }

        int32 const cut = CutSlowAmount(amount, CutPct());
        if (!entry)
        {
            _cuts.push_back(GreavesCutEntry{ aura->GetCasterGUID(), aura->GetId(), uint8(effect->GetEffIndex()),
                SlowRecord{} });
            entry = &_cuts.back();
        }
        entry->record = RecordCut(amount, cut, stacks);
        if (cut != amount)
            effect->ChangeAmount(cut, false);
        LOG_DEBUG(kLog, "rfd-hm-items longclimb greaves {} cut {} from {} to {}", wearer->GetGUID().ToString(),
            aura->GetId(), amount, cut);
    }

    // The sweep: every slow on the wearer (copied first: ChangeAmount re-registers the effect in the list), then the
    // records of effects no longer there are dropped.
    void HandleTick(AuraEffect const* /*aurEff*/)
    {
        Unit* wearer = GetUnitOwner();
        if (!wearer)
            return;

        Unit::AuraEffectList const& slows = wearer->GetAuraEffectsByType(SPELL_AURA_MOD_DECREASE_SPEED);
        std::vector<AuraEffect*> const effects(slows.begin(), slows.end());
        for (AuraEffect* effect : effects)
            HoldEffect(wearer, effect);

        _cuts.erase(std::remove_if(_cuts.begin(), _cuts.end(), [wearer](GreavesCutEntry const& entry)
        {
            return EffectOf(wearer, entry) == nullptr;
        }), _cuts.end());
    }

    // The Greaves come off: the restore waits for the wearer's next update (never inside the aura removal). If a
    // Greaves aura is on the wearer by then (a swap between two tiers), it takes the records over and the cuts stay.
    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetUnitOwner();
        if (!wearer || _cuts.empty())
            return;

        std::vector<GreavesCutEntry> entries = std::move(_cuts);
        _cuts.clear();
        wearer->m_Events.AddEventAtOffset([wearer, entries]()
        {
            if (Aura* greaves = wearer->GetAura(SPELL_LONGCLIMB_GREAVES))
                if (auto* script = greaves->GetScript<spell_rfd_item_longclimb_greaves>(kGreavesScript))
                {
                    for (GreavesCutEntry const& entry : entries)
                        script->Adopt(entry);
                    return;
                }

            RestoreCuts(wearer, entries);
        }, Milliseconds(0));
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_rfd_item_longclimb_greaves::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_rfd_item_longclimb_greaves::HandleRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }

    std::vector<GreavesCutEntry> _cuts;
};

// The Greaves's unit hook: OnAuraApply runs after a new aura's effects are applied (Unit::_ApplyAura) and after an
// existing aura's stack or refresh (Unit::_TryStackingOrRefreshingExistingAura, after ModStackAmount recalculated it),
// so a slow on a Greaves wearer is cut before the wearer moves at the uncut speed. Players only (the Greaves are an
// item); the aura type check comes first, so other auras cost one lookup.
class RazorfenDownsLongclimbHook : public UnitScript
{
public:
    RazorfenDownsLongclimbHook() : UnitScript("RazorfenDownsLongclimbHook", true, { UNITHOOK_ON_AURA_APPLY }) { }

    void OnAuraApply(Unit* unit, Aura* aura) override
    {
        if (!unit || !aura || !unit->IsPlayer() || !aura->GetSpellInfo()->HasAura(SPELL_AURA_MOD_DECREASE_SPEED))
            return;

        Aura* greaves = unit->GetAura(SPELL_LONGCLIMB_GREAVES);
        if (!greaves)
            return;

        if (auto* script = greaves->GetScript<spell_rfd_item_longclimb_greaves>(kGreavesScript))
            script->HoldAura(aura);
    }
};

// =====================================================================================================================
// Amnennar the Coldbringer, The Long Cold: Rimeblade of the Coldbringer

// 218891 Rimeblade of the Coldbringer (and its tier copies): a landed damaging spell of the wearer's own whose direct
// hit crit (the data keeps crits of landed harmful spells only, no periodic tick, no wand shot), on an enemy alive,
// attackable, in combat, not under a breakable crowd control and never player side; then one check per cast
// (RimebladeSetsOff: the filters first). The data then holds the 6 sec internal cooldown and casts the tier's nova.
class spell_rfd_item_rimeblade_of_the_coldbringer : public AuraScript
{
    PrepareAuraScript(spell_rfd_item_rimeblade_of_the_coldbringer);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        bool const critical = (eventInfo.GetHitMask() & PROC_HIT_CRITICAL) != 0;
        return RimebladeSetsOff(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo), critical,
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_rfd_item_rimeblade_of_the_coldbringer::CheckProc);
    }

    CastStamp _rolled;
};

// 218892 Frost Nova (and its tier copies), effect 2: the half to the others keeps enemies a payout may reach that the
// struck enemy can see (the spell ignores line of sight), never the struck enemy (effect 1 hits it); the nearest to it
// first, at most the spell's MaxTargets (5).
class spell_rfd_item_rimeblade_nova : public SpellScript
{
    PrepareSpellScript(spell_rfd_item_rimeblade_nova);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* wearer = GetCaster();
        Unit* struck = GetExplTargetUnit();
        if (!wearer || !struck)
        {
            targets.clear();
            return;
        }

        targets.remove_if([wearer, struck](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return !unit || !NovaSplashHolds(StateOf(wearer, unit), unit == struck, unit->IsWithinLOSInMap(struck));
        });
        targets.sort([struck](WorldObject const* lhs, WorldObject const* rhs)
        {
            return struck->GetExactDistSq(lhs) < struck->GetExactDistSq(rhs);
        });
        targets.resize(CappedCount(targets.size(), GetSpellInfo()->MaxAffectedTargets));
        LOG_DEBUG(kLog, "rfd-hm-items rimeblade nova {} on {} splashes {}", wearer->GetGUID().ToString(),
            struck->GetGUID().ToString(), targets.size());
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_rfd_item_rimeblade_nova::FilterTargets,
            EFFECT_1, TARGET_UNIT_DEST_AREA_ENEMY);
    }
};

// =====================================================================================================================
// Amnennar the Coldbringer, The Long Cold: Shroud of the Frost Spectre

// 218893 Shroud of the Frost Spectre (and its tier copies): a landed helpful spell of the wearer's own (not an item's,
// not a self-only spell) on a living friendly unit that is the wearer or a player of its group or raid, never hostile
// or charmed; then one roll per cast (ShroudRolls: the filters first). The data rolls the 25% and the 10 sec internal
// cooldown and casts the tier's coat on that ally.
class spell_rfd_item_shroud_of_the_frost_spectre : public AuraScript
{
    PrepareAuraScript(spell_rfd_item_shroud_of_the_frost_spectre);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return ShroudRolls(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(wearer, eventInfo),
            AllyOf(wearer, eventInfo.GetActionTarget()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_rfd_item_shroud_of_the_frost_spectre::CheckProc);
    }

    CastStamp _rolled;
};

// 218894 Rime Coat (and its tier copies): the absorb's spell power part, the generated coefficient times the wearer's
// healing power (CoatAbsorb). Not recalculated (an absorb soaks down from its first amount); a refresh recalculates it
// at full (Aura::SetStackAmount).
class spell_rfd_item_rime_coat : public AuraScript
{
    PrepareAuraScript(spell_rfd_item_rime_coat);

    void CalculateAmount(AuraEffect const* aurEff, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = false;
        Unit* wearer = GetCaster();
        if (!wearer)
            return;

        SpellInfo const* spellInfo = GetSpellInfo();
        amount = CoatAbsorb(amount, spellInfo->Effects[aurEff->GetEffIndex()].BonusMultiplier,
            wearer->SpellBaseHealingBonusDone(spellInfo->GetSchoolMask()));
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_rfd_item_rime_coat::CalculateAmount, EFFECT_0,
            SPELL_AURA_SCHOOL_ABSORB);
    }
};

void AddSC_razorfen_downs_hard_mode_items()
{
    RegisterSpellScript(spell_rfd_item_longclimb_greaves);
    new RazorfenDownsLongclimbHook();
    RegisterSpellScript(spell_rfd_item_rimeblade_of_the_coldbringer);
    RegisterSpellScript(spell_rfd_item_rimeblade_nova);
    RegisterSpellScript(spell_rfd_item_shroud_of_the_frost_spectre);
    RegisterSpellScript(spell_rfd_item_rime_coat);
}
