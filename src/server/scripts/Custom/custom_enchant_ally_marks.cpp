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

// Custom: classless enchants W10, the shared scripts of auras on allies: the list of the marked allies
// (EnchantAllyMarks.h) and the damage-taken store (EnchantDamageStore.h).

#include "EnchantAllyMarks.h"
#include "EnchantDamageStore.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "UnitScript.h"

// Every row of mystic_enchants_kit.ally_mark binds it, beside a script of its own if it has one.
class spell_custom_enchant_ally_mark : public AuraScript
{
    PrepareAuraScript(spell_custom_enchant_ally_mark);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Unit* caster = GetCaster())
            MysticEnchants::AllyMarks::Track(caster, GetTarget(), GetId());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Unit* caster = GetCaster())
            MysticEnchants::AllyMarks::Untrack(caster, GetTarget(), GetId());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_enchant_ally_mark::HandleApply, EFFECT_0, SPELL_AURA_ANY,
            AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_enchant_ally_mark::HandleRemove, EFFECT_0,
            SPELL_AURA_ANY, AURA_EFFECT_HANDLE_REAL);
    }
};

class custom_enchant_damage_store : public UnitScript
{
public:
    custom_enchant_damage_store() : UnitScript("custom_enchant_damage_store", true, { UNITHOOK_ON_DAMAGE }) { }

    void OnDamage(Unit* attacker, Unit* victim, uint32& damage) override
    {
        MysticEnchants::DamageStore::OnDamage(attacker, victim, damage);
    }
};

void AddSC_custom_enchant_ally_marks()
{
    RegisterSpellScript(spell_custom_enchant_ally_mark);
    new custom_enchant_damage_store();
}
