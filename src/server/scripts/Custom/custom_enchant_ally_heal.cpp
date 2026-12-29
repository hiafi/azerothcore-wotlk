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

// Custom: classless enchants W8, the shared heal-from-damage helper (EnchantAllyHeal.h): the script of every heal over
// time row (mystic_enchants_kit.ally_hot). The row is a PERIODIC_DUMMY, so its ticks take no haste and no healing
// modifiers of the caster; the script lands each one as the instant heal lands, without a critical strike or a proc
// event (a real periodic heal raises one on every tick, whatever its attributes say).

#include "EnchantAllyHeal.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

class spell_custom_enchant_ally_hot : public AuraScript
{
    PrepareAuraScript(spell_custom_enchant_ally_hot);

    void HandleTick(AuraEffect const* aurEff)
    {
        MysticEnchants::AllyHeal::Tick(GetCaster(), GetTarget(), GetId(), aurEff->GetAmount());
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_custom_enchant_ally_hot::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
    }
};

void AddSC_custom_enchant_ally_heal()
{
    RegisterSpellScript(spell_custom_enchant_ally_hot);
}
