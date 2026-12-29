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

// Custom: classless enchants W9, Overflow: the scripts (EnchantOverflow.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantNatureHeal.h"
#include "EnchantOverflow.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include <algorithm>

// 227980 - the enchant's aura: its spell_proc row is one event per finished Healing Touch cast, never a triggered one.
class spell_custom_overflow : public AuraScript
{
    PrepareAuraScript(spell_custom_overflow);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::Overflow::SPELL_FLOWING,
            MysticEnchants::Overflow::SPELL_OVERFLOW_BUFF });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        return owner->IsPlayer() && eventInfo.GetActor() == owner && MysticEnchants::IsClauseActive(owner,
            MysticEnchants::ENCHANT_OVERFLOW, MysticEnchants::Overflow::CLAUSE_ENGINE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        MysticEnchants::Overflow::CountHealingTouch(GetTarget()->ToPlayer());
    }

    // Unslotted: neither buff outlives the enchant.
    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::Overflow::SPELL_FLOWING);
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::Overflow::SPELL_OVERFLOW_BUFF);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_overflow::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_overflow::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_overflow::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 1064 - Chain Heal, beside its class script spell_sha_resto_chain_heal: the cast that spends Overflow. The +50% is the
// buff's own spell mod, read by the engine at launch; the buff is gone before the first hit, so OnCast (just before the
// launch) remembers it. Without the enchant's aura the script is dropped when the cast starts.
class spell_custom_overflow_chain_heal : public SpellScript
{
    PrepareSpellScript(spell_custom_overflow_chain_heal);

    bool _overflow = false;
    uint32 _heal = 0;   // this target's heal before the crit bonus

    bool Load() override
    {
        Unit const* caster = GetCaster();
        return caster && caster->IsPlayer() && caster->HasAura(MysticEnchants::Overflow::SPELL_OVERFLOW_AURA) &&
            !GetSpell()->IsTriggered();
    }

    void HandleOnCast()
    {
        _overflow = GetCaster()->HasAura(MysticEnchants::Overflow::SPELL_OVERFLOW_BUFF) &&
            MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_OVERFLOW,
                MysticEnchants::Overflow::CLAUSE_ENGINE);
    }

    bool DidCrit(ObjectGuid targetGuid)
    {
        std::list<TargetInfo> const& targets = *GetSpell()->GetUniqueTargetInfo();
        return std::any_of(targets.begin(), targets.end(), [targetGuid](TargetInfo const& info)
        {
            return info.targetGUID == targetGuid && info.crit;
        });
    }

    // After the hit GetHitHeal is the health gained, without the overheal that Living Seed counts.
    void HandleOnHit()
    {
        _heal = _overflow ? uint32(std::max(GetHitHeal(), 0)) : 0;
    }

    // After the talent's own Living Seed from a crit, so that the larger of the two stays.
    void HandleAfterHit()
    {
        Unit* target = GetHitUnit();
        if (!_heal || !target)
            return;

        uint32 heal = _heal;
        if (DidCrit(target->GetGUID()))
            heal = Unit::SpellCriticalHealingBonus(GetCaster(), GetSpellInfo(), heal, nullptr);

        MysticEnchants::NatureHeal::PlantLivingSeed(GetCaster()->ToPlayer(), target, heal);
    }

    void HandleAfterCast()
    {
        if (_overflow)
            MysticEnchants::NatureHeal::GrantNaturesGrace(GetCaster()->ToPlayer());
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_custom_overflow_chain_heal::HandleOnCast);
        OnHit += SpellHitFn(spell_custom_overflow_chain_heal::HandleOnHit);
        AfterHit += SpellHitFn(spell_custom_overflow_chain_heal::HandleAfterHit);
        AfterCast += SpellCastFn(spell_custom_overflow_chain_heal::HandleAfterCast);
    }
};

void AddSC_custom_enchant_overflow()
{
    RegisterSpellScript(spell_custom_overflow);
    RegisterSpellScript(spell_custom_overflow_chain_heal);
}
