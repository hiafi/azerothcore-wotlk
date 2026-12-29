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

// Custom: classless enchants W9, Tidecaller: the scripts (EnchantTidecaller.h). Every effect is gated by
// MysticEnchants::IsClauseActive. Each clause has its own aura, since an aura has one spell_proc row.

#include "EnchantNatureHeal.h"
#include "EnchantTidecaller.h"
#include "HealMechanics.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "ShamanMechanics.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "UnitScript.h"

// 228060 - Tidecaller, the slotted enchant, and clause 1: its spell_proc row is each heal of a Healing Rain pulse.
class spell_custom_tidecaller : public AuraScript
{
    PrepareAuraScript(spell_custom_tidecaller);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::Tidecaller::SPELL_TIDECALLERS_BOON });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        return eventInfo.GetActor() == GetTarget() && eventInfo.GetActionTarget() &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_TIDECALLER,
                MysticEnchants::Tidecaller::CLAUSE_BOON);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        MysticEnchants::Tidecaller::GrantBoon(GetTarget()->ToPlayer(), eventInfo.GetActionTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_tidecaller::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_tidecaller::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 228061 - clause 2: 5% of the ticks of Nature heals over time (the row's chance) lengthen the active Healing Rain. The
// row names no family; the rule leaves out the heals over time of items.
class spell_custom_tidecaller_ticks : public AuraScript
{
    PrepareAuraScript(spell_custom_tidecaller_ticks);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        return eventInfo.GetActor() == GetTarget() && Heal::IsNaturePeriodicHeal(eventInfo.GetSpellInfo()) &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_TIDECALLER,
                MysticEnchants::Tidecaller::CLAUSE_EXTEND);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        MysticEnchants::NatureHeal::ExtendHealingRain(GetTarget(), MysticEnchants::Tidecaller::EXTEND_MS,
            MysticEnchants::Tidecaller::EXTEND_LIMIT_MS);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_tidecaller_ticks::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_tidecaller_ticks::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 228062 - clause 3: Healing Wave's critical strikes. Its removal (an unslot, a build swap, the logout) takes the Gift
// away.
class spell_custom_tidecaller_wave : public AuraScript
{
    PrepareAuraScript(spell_custom_tidecaller_wave);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::Tidecaller::SPELL_TIDECALLERS_GIFT });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        return eventInfo.GetActor() == GetTarget() && MysticEnchants::IsClauseActive(GetTarget(),
            MysticEnchants::ENCHANT_TIDECALLER, MysticEnchants::Tidecaller::CLAUSE_GIFT);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        MysticEnchants::Tidecaller::GrantGift(GetTarget()->ToPlayer());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::Tidecaller::SPELL_TIDECALLERS_GIFT);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_tidecaller_wave::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_tidecaller_wave::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_tidecaller_wave::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 228063 - clause 4: one event per Rejuvenation cast. Germination and Proliferation's copies are triggered casts.
class spell_custom_tidecaller_rejuvenation : public AuraScript
{
    PrepareAuraScript(spell_custom_tidecaller_rejuvenation);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ ShamanData::SPELL_TIDAL_WAVES_BUFF });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        return eventInfo.GetActor() == GetTarget() && MysticEnchants::IsClauseActive(GetTarget(),
            MysticEnchants::ENCHANT_TIDECALLER, MysticEnchants::Tidecaller::CLAUSE_TIDAL_WAVES);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Shaman::GrantTidalWaves(GetTarget()->ToPlayer(), MysticEnchants::Tidecaller::TIDAL_WAVES_CHARGES);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::Tidecaller::ClearTidalWaves(GetTarget()->ToPlayer());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_tidecaller_rejuvenation::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_tidecaller_rejuvenation::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_tidecaller_rejuvenation::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// The Boon and the Gift raise the ticks themselves, so a heal over time that already runs gains at once.
class EnchantTidecallerUnit : public UnitScript
{
public:
    EnchantTidecallerUnit() : UnitScript("EnchantTidecallerUnit", true,
        { UNITHOOK_MODIFY_PERIODIC_DAMAGE_AURAS_TICK }) { }

    void ModifyPeriodicDamageAurasTick(Unit* target, Unit* attacker, uint32& damage,
                                       SpellInfo const* spellInfo) override
    {
        MysticEnchants::Tidecaller::ModifyTick(target, attacker, damage, spellInfo);
    }
};

void AddSC_custom_enchant_tidecaller()
{
    RegisterSpellScript(spell_custom_tidecaller);
    RegisterSpellScript(spell_custom_tidecaller_ticks);
    RegisterSpellScript(spell_custom_tidecaller_wave);
    RegisterSpellScript(spell_custom_tidecaller_rejuvenation);
    new EnchantTidecallerUnit();
}
