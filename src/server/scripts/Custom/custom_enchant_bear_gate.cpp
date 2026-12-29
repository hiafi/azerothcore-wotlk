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

// Custom: classless enchants W7, "while in Bear Form or Dire Bear Form" (EnchantBearGate.h): the scripts that open and
// close the gate. Neither does anything for a player without a listener's enchant aura.

#include "EnchantBearGate.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 5487 - Bear Form, 9634 - Dire Bear Form (form 8). After the apply the form is set, after the remove it is not.
class spell_custom_enchant_bear_gate_form : public AuraScript
{
    PrepareAuraScript(spell_custom_enchant_bear_gate_form);

    void HandleChange(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::BearGate::Sync(GetTarget()->ToPlayer());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_enchant_bear_gate_form::HandleChange, EFFECT_0,
            SPELL_AURA_MOD_SHAPESHIFT, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_enchant_bear_gate_form::HandleChange, EFFECT_0,
            SPELL_AURA_MOD_SHAPESHIFT, AURA_EFFECT_HANDLE_REAL);
    }
};

// Every enchant aura given to mystic_enchants_kit.bear_gate: slotted or unslotted, perhaps in the form already.
class spell_custom_enchant_bear_gate : public AuraScript
{
    PrepareAuraScript(spell_custom_enchant_bear_gate);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::BearGate::Sync(GetTarget()->ToPlayer());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::BearGate::Sync(GetTarget()->ToPlayer(), GetId());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_enchant_bear_gate::HandleApply, EFFECT_0, SPELL_AURA_ANY,
            AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_enchant_bear_gate::HandleRemove, EFFECT_0,
            SPELL_AURA_ANY, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_custom_enchant_bear_gate()
{
    RegisterSpellScript(spell_custom_enchant_bear_gate_form);
    RegisterSpellScript(spell_custom_enchant_bear_gate);
}
