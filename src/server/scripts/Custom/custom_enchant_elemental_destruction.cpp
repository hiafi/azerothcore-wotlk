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

// Custom: classless enchants W3, Elemental Destruction: the scripts (EnchantElementalDestruction.h). Every effect is
// gated by MysticEnchants::IsClauseActive.

#include "EnchantElementalDestruction.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

namespace
{
    // A taught spell is cast only while its clause is usable (Energy Bolt needs Lightning Bolt, Elemental Immolation
    // Immolate).
    SpellCastResult CheckElementalDestructionClause(Unit* caster, uint32 spellId)
    {
        uint8 const clause = MysticEnchants::ElementalDestruction::ClauseOfTaught(spellId);
        return clause && MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_ELEMENTAL_DESTRUCTION, clause)
            ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }
}

// 226781 - Energy Bolt: Lightning Bolt with 1 combo point (its own ADD_COMBO_POINTS effect). Lightning Overload and
// the Lightning Bolt talents see it through its family and class bit and MysticEnchants::OriginalOf;
// spell_sha_ele_spell_hooks is bound beside this one.
class spell_custom_energy_bolt : public SpellScript
{
    PrepareSpellScript(spell_custom_energy_bolt);

    SpellCastResult HandleCheckCast()
    {
        return CheckElementalDestructionClause(GetCaster(), GetSpellInfo()->Id);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_energy_bolt::HandleCheckCast);
    }
};

// 226782 - Elemental Immolation: an instant finisher. Potency is one combo point's worth; the hit and the DoT are
// multiplied by the points spent. The core takes the points in the cast's finish phase, after the hit and the aura,
// so both still read them on the caster (as Rip, spell_druid.cpp).
class spell_custom_elemental_immolation : public SpellScript
{
    PrepareSpellScript(spell_custom_elemental_immolation);

    SpellCastResult HandleCheckCast()
    {
        return CheckElementalDestructionClause(GetCaster(), GetSpellInfo()->Id);
    }

    // OnHit runs before the crit and the target's mods, so they apply to the whole hit.
    void HandleHit()
    {
        Unit* caster = GetCaster();
        if (!caster || !GetHitDamage())
            return;

        SetHitDamage(MysticEnchants::ElementalDestruction::FinisherAmount(GetHitDamage(), caster->GetComboPoints()));
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_elemental_immolation::HandleCheckCast);
        OnHit += SpellHitFn(spell_custom_elemental_immolation::HandleHit);
    }
};

class spell_custom_elemental_immolation_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_elemental_immolation_aura);

    // Runs after the caster's done bonuses (AuraEffect::CalculateAmount), so the multiply covers spell power and done
    // mods. Never recalculated later: a recalculation would read no points (Rip's rule). A recast refreshes the aura
    // through Aura::SetStackAmount, which calculates again with the new cast's points.
    void CalculateAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = false;

        Unit* caster = GetCaster();
        amount = MysticEnchants::ElementalDestruction::FinisherAmount(amount, caster ? caster->GetComboPoints() : 0);
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_custom_elemental_immolation_aura::CalculateAmount, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE);
    }
};

void AddSC_custom_enchant_elemental_destruction()
{
    RegisterSpellScript(spell_custom_energy_bolt);
    RegisterSpellAndAuraScriptPair(spell_custom_elemental_immolation, spell_custom_elemental_immolation_aura);
}
