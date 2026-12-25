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

// Custom: classless enchants W1, Focused Barrage: the scripts (EnchantAmpArcaneMissiles.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantAmpArcaneMissiles.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "Unit.h"

using namespace MysticEnchants;

// 226910 - Focused Barrage, the slotted enchant: the stacks go with it.
class spell_custom_amp_arcane_missiles_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_amp_arcane_missiles_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(AmpArcaneMissiles::SPELL_AMP_ARCANE_MISSILES_BUFF);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_amp_arcane_missiles_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 5143 - Arcane Missiles, 226321 - Shadow Missiles (counts as Arcane Missiles): the channel. Before each missile is
// triggered (its crit is rolled at its launch, inside the tick), the stacks are set to the missiles this channel
// already fired. A new channel, a refreshed lingering one included, starts over; the channel's end removes them.
class spell_custom_amp_arcane_missiles_channel : public AuraScript
{
    PrepareAuraScript(spell_custom_amp_arcane_missiles_channel);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        _missilesFired = 0;
        if (Unit* caster = GetCaster())
            caster->RemoveAurasDueToSpell(AmpArcaneMissiles::SPELL_AMP_ARCANE_MISSILES_BUFF);
    }

    void HandlePeriodic(AuraEffect const* /*aurEff*/)
    {
        uint8 const stacks = AmpArcaneMissiles::StacksBeforeMissile(_missilesFired++);
        Unit* caster = GetCaster();
        if (!stacks || !caster ||
            !IsClauseActive(caster, ENCHANT_AMP_ARCANE_MISSILES, AmpArcaneMissiles::CLAUSE))
            return;

        Aura* buff = caster->GetAura(AmpArcaneMissiles::SPELL_AMP_ARCANE_MISSILES_BUFF);
        if (!buff)
            buff = caster->AddAura(AmpArcaneMissiles::SPELL_AMP_ARCANE_MISSILES_BUFF, caster);

        if (buff)
        {
            buff->SetStackAmount(stacks);
            buff->RefreshDuration();
        }
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Unit* caster = GetCaster())
            caster->RemoveAurasDueToSpell(AmpArcaneMissiles::SPELL_AMP_ARCANE_MISSILES_BUFF);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_amp_arcane_missiles_channel::HandleApply, EFFECT_1,
            SPELL_AURA_PERIODIC_TRIGGER_SPELL, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_custom_amp_arcane_missiles_channel::HandlePeriodic, EFFECT_1,
            SPELL_AURA_PERIODIC_TRIGGER_SPELL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_amp_arcane_missiles_channel::HandleRemove, EFFECT_1,
            SPELL_AURA_PERIODIC_TRIGGER_SPELL, AURA_EFFECT_HANDLE_REAL);
    }

private:
    uint32 _missilesFired = 0;
};

void AddSC_custom_enchant_amp_arcane_missiles()
{
    RegisterSpellScript(spell_custom_amp_arcane_missiles_enchant);
    RegisterSpellScript(spell_custom_amp_arcane_missiles_channel);
}
