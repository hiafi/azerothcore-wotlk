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

// Custom: classless enchants W8, Cauterizing Flames: the scripts (EnchantCauterizingFlames.h). Every effect is gated
// by MysticEnchants::IsClauseActive.

#include "EnchantCauterizingFlames.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

// 227780 - the enchant's aura. Its spell_proc row lets every Holy damage hit and tick through, triggered ones too.
class spell_custom_cauterizing_flames : public AuraScript
{
    PrepareAuraScript(spell_custom_cauterizing_flames);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::CauterizingFlames::SPELL_CAUTERIZING_FLAMES_HEAL });
    }

    static uint8 ClauseOf(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spell = eventInfo.GetSpellInfo();
        return spell ? MysticEnchants::CauterizingFlames::ClauseOfDamage(MysticEnchants::OriginalOf(spell->Id)) : 0;
    }

    // A reflected Cauterizing Fire burns the player itself: no heal from that.
    bool CheckProc(ProcEventInfo& eventInfo)
    {
        DamageInfo const* damage = eventInfo.GetDamageInfo();
        uint8 const clause = ClauseOf(eventInfo);
        return clause && damage && damage->GetDamage() && eventInfo.GetActionTarget() &&
            eventInfo.GetActionTarget() != GetTarget() &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_CAUTERIZING_FLAMES, clause);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        uint8 const clause = ClauseOf(eventInfo);
        AuraEffect const* pct = GetEffect(
            clause == MysticEnchants::CauterizingFlames::CLAUSE_HOLY_FIRE ? EFFECT_0 : EFFECT_1);
        if (pct)
            MysticEnchants::CauterizingFlames::HealFromDamage(GetTarget(), eventInfo.GetActionTarget(), clause,
                eventInfo.GetDamageInfo()->GetDamage(), pct->GetAmount());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_cauterizing_flames::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_cauterizing_flames::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 227781 - Cauterizing Fire, the button: damage on an enemy, a heal on an ally, as Holy Shock and Penance. The range
// and line of sight are the core's checks on the target, at the start and at the end of the cast.
class spell_custom_cauterizing_fire : public SpellScript
{
    PrepareSpellScript(spell_custom_cauterizing_fire);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::CauterizingFlames::SPELL_CAUTERIZING_FIRE_DAMAGE,
            MysticEnchants::CauterizingFlames::SPELL_CAUTERIZING_FIRE_HEAL });
    }

    SpellCastResult HandleCheckCast()
    {
        Unit* caster = GetCaster();
        if (!MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_CAUTERIZING_FLAMES,
            MysticEnchants::CauterizingFlames::CLAUSE_CAUTERIZING_FIRE))
            return SPELL_FAILED_SPELL_UNAVAILABLE;

        Unit* target = GetExplTargetUnit();
        uint32 const half = target ? MysticEnchants::CauterizingFlames::HalfOn(caster, target) : 0;
        if (!half)
            return SPELL_FAILED_BAD_TARGETS;

        // The data cannot ask for facing: an ally may stand behind.
        if (half == MysticEnchants::CauterizingFlames::SPELL_CAUTERIZING_FIRE_DAMAGE && !caster->isInFront(target))
            return SPELL_FAILED_UNIT_NOT_INFRONT;

        return SPELL_CAST_OK;
    }

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        Unit* target = GetHitUnit();
        if (uint32 const half = MysticEnchants::CauterizingFlames::HalfOn(GetCaster(), target))
            GetCaster()->CastSpell(target, half, TRIGGERED_FULL_MASK);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_cauterizing_fire::HandleCheckCast);
        OnEffectHitTarget += SpellEffectFn(spell_custom_cauterizing_fire::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

void AddSC_custom_enchant_cauterizing_flames()
{
    RegisterSpellScript(spell_custom_cauterizing_flames);
    RegisterSpellScript(spell_custom_cauterizing_fire);
}
