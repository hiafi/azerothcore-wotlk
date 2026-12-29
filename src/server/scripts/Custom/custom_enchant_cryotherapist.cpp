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

// Custom: classless enchants W8, Cryotherapist: the scripts (EnchantCryotherapist.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantAllyHeal.h"
#include "EnchantCryotherapist.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

// 227800 - the enchant's aura. Its spell_proc row lets every direct Frost hit through, triggered ones too (White
// Walker's Ice Lance), at the impact. The damage of Frostbolt, Ice Lance and Icy Penance's bolts heals the most injured
// allies near the enemy. Each hit is one heal with its own cap; the rest a running Cryotherapy owes is added on top of
// it, so hits in quick succession lose nothing.
class spell_custom_cryotherapist : public AuraScript
{
    PrepareAuraScript(spell_custom_cryotherapist);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::Cryotherapist::SPELL_CRYOTHERAPY });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spell = eventInfo.GetSpellInfo();
        DamageInfo const* damage = eventInfo.GetDamageInfo();
        Unit const* enemy = eventInfo.GetActionTarget();
        if (!spell || !damage || !damage->GetDamage() || !enemy || enemy == GetTarget())
            return false;

        uint8 const clause = MysticEnchants::Cryotherapist::ClauseOfDamage(MysticEnchants::OriginalOf(spell->Id));
        return clause && MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_CRYOTHERAPIST, clause);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        AuraEffect const* allies = GetEffect(EFFECT_1);
        AuraEffect const* cap = GetEffect(EFFECT_2);
        if (!allies || !cap)
            return;

        MysticEnchants::AllyHeal::Share share;
        share.heal = MysticEnchants::Cryotherapist::SPELL_CRYOTHERAPY;
        share.pct = aurEff->GetAmount();
        share.allies = uint32(allies->GetAmount());
        share.range = MysticEnchants::AllyHeal::RANGE_NEAR_TARGET;
        share.overTime = true;
        share.hotMode = MysticEnchants::AllyHeal::HotMode::RollOver;
        share.maxHealthPct = cap->GetAmount();
        MysticEnchants::AllyHeal::HealFromDamage(GetTarget(), eventInfo.GetActionTarget(),
            eventInfo.GetDamageInfo()->GetDamage(), share);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_cryotherapist::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_cryotherapist::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 227801 - Icy Penance: a taught spell is cast only while its clause is usable.
class spell_custom_cryotherapist_icy_penance : public SpellScript
{
    PrepareSpellScript(spell_custom_cryotherapist_icy_penance);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_CRYOTHERAPIST,
            MysticEnchants::Cryotherapist::CLAUSE_ICY_PENANCE) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_cryotherapist_icy_penance::HandleCheckCast);
    }
};

void AddSC_custom_enchant_cryotherapist()
{
    RegisterSpellScript(spell_custom_cryotherapist);
    RegisterSpellScript(spell_custom_cryotherapist_icy_penance);
}
