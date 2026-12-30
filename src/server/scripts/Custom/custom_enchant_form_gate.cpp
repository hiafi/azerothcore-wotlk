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

// Custom: classless enchants W11, a form an enchant teaches and what is on only in it (EnchantFormGate.h). The scripts
// sit on the enchants' own spells only.

#include "EnchantFormGate.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// Every form of mystic_enchants_kit.cat_form (228261 - Serpent Form, 228281 - Worgen Form): known while the enchant is
// on, cast only while its clause is usable.
class spell_custom_enchant_form : public SpellScript
{
    PrepareSpellScript(spell_custom_enchant_form);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::FormGate::CanEnter(GetCaster()->ToPlayer(), GetSpellInfo()->Id) ? SPELL_CAST_OK :
            SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_enchant_form::HandleCheckCast);
    }
};

// The same forms. After the apply the aura is on the player, after the remove it is not.
class spell_custom_enchant_form_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_enchant_form_aura);

    void HandleChange(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::FormGate::Sync(GetTarget()->ToPlayer());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_enchant_form_aura::HandleChange, EFFECT_0,
            SPELL_AURA_MOD_SHAPESHIFT, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_enchant_form_aura::HandleChange, EFFECT_0,
            SPELL_AURA_MOD_SHAPESHIFT, AURA_EFFECT_HANDLE_REAL);
    }
};

// Every enchant aura given to mystic_enchants_kit.form_gate: slotted or unslotted, perhaps in the form already.
class spell_custom_enchant_form_gate : public AuraScript
{
    PrepareAuraScript(spell_custom_enchant_form_gate);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::FormGate::Sync(GetTarget()->ToPlayer());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::FormGate::Sync(GetTarget()->ToPlayer(), GetId());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_enchant_form_gate::HandleApply, EFFECT_0, SPELL_AURA_ANY,
            AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_enchant_form_gate::HandleRemove, EFFECT_0,
            SPELL_AURA_ANY, AURA_EFFECT_HANDLE_REAL);
    }
};

class Custom_EnchantFormGate : public PlayerScript
{
public:
    Custom_EnchantFormGate() : PlayerScript("Custom_EnchantFormGate", { PLAYERHOOK_ON_LOGIN }) { }

    void OnPlayerLogin(Player* player) override
    {
        MysticEnchants::FormGate::DropUnknownForms(player);
    }
};

void AddSC_custom_enchant_form_gate()
{
    RegisterSpellScript(spell_custom_enchant_form);
    RegisterSpellScript(spell_custom_enchant_form_aura);
    RegisterSpellScript(spell_custom_enchant_form_gate);
    new Custom_EnchantFormGate();
}
