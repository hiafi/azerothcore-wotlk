/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// Custom: classless enchants W8, Dark Surgeon: the scripts (EnchantDarkSurgeon.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantAllyHeal.h"
#include "EnchantDarkSurgeon.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include <vector>

// 227860 - Dark Surgeon, the slotted enchant. Its spell_proc row is Mutilate's landed hands, Titanic Mutilate's strike
// included. Its removal (an unslot, a build swap, the logout) takes the buff, the stacks and the timer away.
class spell_custom_dark_surgeon : public AuraScript
{
    PrepareAuraScript(spell_custom_dark_surgeon);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::DarkSurgeon::SPELL_DARK_SURGEON_BUFF,
            MysticEnchants::DarkSurgeon::SPELL_TRANSFUSION, MysticEnchants::DarkSurgeon::SPELL_TRANSFUSION_TIMER });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return eventInfo.GetActor() == GetTarget() && GetTarget()->IsPlayer() && spellInfo &&
            MysticEnchants::DarkSurgeon::IsMutilateHand(MysticEnchants::OriginalOf(spellInfo->Id));
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        MysticEnchants::DarkSurgeon::OnMutilateHit(GetTarget()->ToPlayer());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::DarkSurgeon::Clear(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_dark_surgeon::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_dark_surgeon::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_dark_surgeon::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 227861 - clause 1's hidden aura, on while the Hero has Spirit Focus: the buff goes with it, at once.
class spell_custom_dark_surgeon_focus : public AuraScript
{
    PrepareAuraScript(spell_custom_dark_surgeon_focus);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::DarkSurgeon::SPELL_DARK_SURGEON_BUFF);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_dark_surgeon_focus::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 227863 - Dark Transfusion: cast only while its clause is usable; the stack is its CasterAuraSpell. Every refusal
// comes before OnCast and the spell is instant, so a refused cast spends nothing. Holy Nova has no such script, so it
// never spends a stack.
class spell_custom_dark_transfusion : public SpellScript
{
    PrepareSpellScript(spell_custom_dark_transfusion);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::DarkSurgeon::SPELL_DARK_TRANSFUSION_HEAL });
    }

    SpellCastResult CheckCast()
    {
        return MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_DARK_SURGEON,
            MysticEnchants::DarkSurgeon::CLAUSE_DARK_TRANSFUSION) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void HandleOnCast()
    {
        MysticEnchants::DarkSurgeon::SpendTransfusion(GetCaster()->ToPlayer());
    }

    void HandleAfterCast()
    {
        MysticEnchants::DarkSurgeon::FinishDarkTransfusion(GetCaster()->ToPlayer());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_dark_transfusion::CheckCast);
        OnCast += SpellCastFn(spell_custom_dark_transfusion::HandleOnCast);
        AfterCast += SpellCastFn(spell_custom_dark_transfusion::HandleAfterCast);
    }
};

// 227864 - Dark Transfusion's heal: the 6 most injured allies in range, the caster included, never one at full health.
class spell_custom_dark_transfusion_heal : public SpellScript
{
    PrepareSpellScript(spell_custom_dark_transfusion_heal);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        std::vector<Unit*> allies;
        for (WorldObject* object : targets)
            if (Unit* ally = object->ToUnit())
                if (MysticEnchants::AllyHeal::NeedsHealing(ally->GetHealth(), ally->GetMaxHealth()) &&
                    MysticEnchants::AllyHeal::CanHeal(caster, ally, GetSpellInfo()->Id))
                    allies.push_back(ally);

        MysticEnchants::AllyHeal::KeepMostInjured(allies, MysticEnchants::DarkSurgeon::HEAL_ALLIES,
            [](Unit const* ally) { return ally->GetHealthPct(); });
        targets.assign(allies.begin(), allies.end());
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_custom_dark_transfusion_heal::FilterTargets,
            EFFECT_0, TARGET_UNIT_SRC_AREA_ALLY);
    }
};

void AddSC_custom_enchant_dark_surgeon()
{
    RegisterSpellScript(spell_custom_dark_surgeon);
    RegisterSpellScript(spell_custom_dark_surgeon_focus);
    RegisterSpellScript(spell_custom_dark_transfusion);
    RegisterSpellScript(spell_custom_dark_transfusion_heal);
}
