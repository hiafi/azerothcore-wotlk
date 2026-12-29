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

// Custom: classless enchants W8, Holy Radiance: the scripts (EnchantHolyRadiance.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantHolyRadiance.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

// 227880 - Holy Radiance, the slotted enchant. Its spell_proc row lets every direct Holy heal of the priest through.
// Under Spirit Shell those heal for nothing, so there is no event: no spread, and Penance leaves the Renew alone.
class spell_custom_holy_radiance : public AuraScript
{
    PrepareAuraScript(spell_custom_holy_radiance);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::HolyRadiance::SPELL_HOLY_RADIANCE_HEAL });
    }

    static uint32 HealSpell(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spell = eventInfo.GetSpellInfo();
        return spell ? MysticEnchants::OriginalOf(spell->Id) : 0;
    }

    static bool IsConsumingBolt(ProcEventInfo& eventInfo)
    {
        Spell const* bolt = eventInfo.GetProcSpell();
        return bolt && MysticEnchants::HolyRadiance::ConsumesRenew(HealSpell(eventInfo),
            bolt->GetTriggeredByAuraTickNumber());
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        HealInfo const* heal = eventInfo.GetHealInfo();
        if (!heal || !heal->GetHeal() || !eventInfo.GetActionTarget())
            return false;

        if (MysticEnchants::HolyRadiance::IsSpreadingHeal(HealSpell(eventInfo)))
            return MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_HOLY_RADIANCE,
                MysticEnchants::HolyRadiance::CLAUSE_SPREAD);

        return IsConsumingBolt(eventInfo) && MysticEnchants::IsClauseActive(GetTarget(),
            MysticEnchants::ENCHANT_HOLY_RADIANCE, MysticEnchants::HolyRadiance::CLAUSE_PENANCE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* priest = GetTarget();
        Unit* healed = eventInfo.GetActionTarget();
        uint32 const spell = HealSpell(eventInfo);
        if (!MysticEnchants::HolyRadiance::IsSpreadingHeal(spell))
        {
            MysticEnchants::HolyRadiance::ConsumeRenew(priest, healed);
            return;
        }

        // The heal with its critical strike and overheal, before the healing-taken modifiers of the ally it was cast
        // on: each other ally gets its own.
        AuraEffect const* pct = GetEffect(spell == MysticEnchants::HolyRadiance::SPELL_GREATER_HEAL ? EFFECT_0 :
            EFFECT_1);
        MysticEnchants::HolyRadiance::HealRenewed(priest, healed, MysticEnchants::HolyRadiance::Share(
            eventInfo.GetHealInfo()->GetHealBeforeTakenMods(), pct ? pct->GetAmount() : 0));
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::HolyRadiance::SeedRenews(GetTarget());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::HolyRadiance::ForgetRenews(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_holy_radiance::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_holy_radiance::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectApply += AuraEffectApplyFn(spell_custom_holy_radiance::HandleApply, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_holy_radiance::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 139 - Renew: every way it lands on a unit (a cast, a refresh, Answered Prayers' copies) lists that unit.
class spell_custom_holy_radiance_renew : public AuraScript
{
    PrepareAuraScript(spell_custom_holy_radiance_renew);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::HolyRadiance::TrackRenew(GetCaster(), GetTarget());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_holy_radiance_renew::HandleApply, EFFECT_0,
            SPELL_AURA_PERIODIC_HEAL, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
    }
};

void AddSC_custom_enchant_holy_radiance()
{
    RegisterSpellScript(spell_custom_holy_radiance);
    RegisterSpellScript(spell_custom_holy_radiance_renew);
}
