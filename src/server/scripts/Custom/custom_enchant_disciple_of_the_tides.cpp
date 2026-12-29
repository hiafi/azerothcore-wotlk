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

// Custom: classless enchants W9, Disciple of the Tides: the scripts (EnchantDiscipleOfTheTides.h). Every effect is
// gated by MysticEnchants::IsClauseActive.

#include "EnchantDiscipleOfTheTides.h"
#include "MysticEnchants.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 227940 - Disciple of the Tides, the slotted enchant. Its spell_proc row is a heal with Lesser Healing Wave's family
// bit, at the hit: there the whole heal (crit and overheal in it) and what landed are both known. Only Tidal Shield
// leaves the absorb, never Lesser Healing Wave.
class spell_custom_disciple_of_the_tides : public AuraScript
{
    PrepareAuraScript(spell_custom_disciple_of_the_tides);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::DiscipleOfTheTides::SPELL_TIDAL_SHIELD_ABSORB,
            MysticEnchants::DiscipleOfTheTides::SPELL_TIDAL_SWELL });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        HealInfo const* heal = eventInfo.GetHealInfo();
        return GetTarget()->IsPlayer() && eventInfo.GetActor() == GetTarget() && heal && heal->GetTarget() &&
            spellInfo && spellInfo->Id == MysticEnchants::DiscipleOfTheTides::SPELL_TIDAL_SHIELD &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_DISCIPLE_OF_THE_TIDES,
                MysticEnchants::DiscipleOfTheTides::CLAUSE_TIDAL_SHIELD);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        AuraEffect const* overheal = GetEffect(EFFECT_1);
        HealInfo const* heal = eventInfo.GetHealInfo();
        MysticEnchants::DiscipleOfTheTides::Shield(GetTarget()->ToPlayer(), heal->GetTarget(),
            MysticEnchants::DiscipleOfTheTides::ShieldAmount(heal->GetHeal(), heal->GetEffectiveHeal(),
                aurEff->GetAmount(), overheal ? overheal->GetAmount() : 0));
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::DiscipleOfTheTides::Clear(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_disciple_of_the_tides::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_disciple_of_the_tides::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_disciple_of_the_tides::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 227941 - Blessed Waves, the cast: only while its clause is usable.
class spell_custom_blessed_waves : public SpellScript
{
    PrepareSpellScript(spell_custom_blessed_waves);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_DISCIPLE_OF_THE_TIDES,
            MysticEnchants::DiscipleOfTheTides::CLAUSE_BLESSED_WAVES) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_blessed_waves::HandleCheckCast);
    }
};

// 227941 - Blessed Waves, the channel: EFFECT_0 is on the ally, EFFECT_1 ticks on the caster, at once and then every
// second. The ally is noted when the channel starts: its end clears UNIT_FIELD_CHANNEL_OBJECT before the last tick.
class spell_custom_blessed_waves_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_blessed_waves_aura);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::DiscipleOfTheTides::SPELL_BLESSED_WAVES_BOLT,
            MysticEnchants::DiscipleOfTheTides::SPELL_TIDAL_SWELL });
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        _ally = GetTarget()->GetGuidValue(UNIT_FIELD_CHANNEL_OBJECT);
    }

    void HandlePeriodic(AuraEffect const* /*aurEff*/)
    {
        PreventDefaultAction();
        Player* player = GetTarget()->ToPlayer();
        if (player && _ally)
            MysticEnchants::DiscipleOfTheTides::SendWave(player, ObjectAccessor::GetUnit(*player, _ally));
    }

    void Register() override
    {
        OnEffectApply += AuraEffectApplyFn(spell_custom_blessed_waves_aura::HandleApply, EFFECT_1,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_custom_blessed_waves_aura::HandlePeriodic, EFFECT_1,
            SPELL_AURA_PERIODIC_DUMMY);
    }

    ObjectGuid _ally;
};

// 227943 - Tidal Shield: cast only while its clause is usable; the stack is its CasterAuraSpell. The stack goes in
// OnCast, after the check at the end of the cast time, so a refused or interrupted cast spends nothing. Lesser Healing
// Wave's talents come from its own script, bound to this spell too.
class spell_custom_tidal_shield : public SpellScript
{
    PrepareSpellScript(spell_custom_tidal_shield);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_DISCIPLE_OF_THE_TIDES,
            MysticEnchants::DiscipleOfTheTides::CLAUSE_TIDAL_SHIELD) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void HandleOnCast()
    {
        MysticEnchants::DiscipleOfTheTides::SpendTidalSwell(GetCaster()->ToPlayer());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_tidal_shield::HandleCheckCast);
        OnCast += SpellCastFn(spell_custom_tidal_shield::HandleOnCast);
    }
};

void AddSC_custom_enchant_disciple_of_the_tides()
{
    RegisterSpellScript(spell_custom_disciple_of_the_tides);
    RegisterSpellAndAuraScriptPair(spell_custom_blessed_waves, spell_custom_blessed_waves_aura);
    RegisterSpellScript(spell_custom_tidal_shield);
}
