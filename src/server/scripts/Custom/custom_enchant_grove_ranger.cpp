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

// Custom: classless enchants W8, Grove Ranger: the scripts (EnchantGroveRanger.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantGroveRanger.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellMgr.h"
#include "SpellScript.h"

// 227840 - the enchant's aura. Its spell_proc row lets the damage over time with Medicinal Sting's class bit through.
class spell_custom_grove_ranger : public AuraScript
{
    PrepareAuraScript(spell_custom_grove_ranger);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::GroveRanger::SPELL_MEDICINAL_STING,
            MysticEnchants::GroveRanger::SPELL_MEDICINAL_STING_HEAL,
            MysticEnchants::GroveRanger::SPELL_GROVE_MEDICINE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spell = eventInfo.GetSpellInfo();
        DamageInfo const* damage = eventInfo.GetDamageInfo();
        Unit const* target = eventInfo.GetActionTarget();
        return spell && spell->Id == MysticEnchants::GroveRanger::SPELL_MEDICINAL_STING && damage &&
            damage->GetDamage() && target && target != GetTarget() &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_GROVE_RANGER,
                MysticEnchants::GroveRanger::CLAUSE_MEDICINAL_STING);
    }

    int32 Percent(SpellEffIndex effect) const
    {
        AuraEffect const* percent = GetEffect(effect);
        return percent ? percent->GetAmount() : 0;
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        MysticEnchants::GroveRanger::OnStingTick(GetTarget(), eventInfo.GetActionTarget(),
            eventInfo.GetDamageInfo()->GetDamage(), Percent(EFFECT_0), Percent(EFFECT_1));
    }

    // The enchant is off (unslot, build load, library unlearn): the sting goes with it.
    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::GroveRanger::RemoveSting(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_grove_ranger::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_grove_ranger::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_grove_ranger::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 227841 - clause 1's aura is on with the enchant; its amount is 0 while the clause is not usable. Recomputed when
// Healing Touch or Regrowth is learned or forgotten (Custom_EnchantGroveRanger).
class spell_custom_grove_ranger_power : public AuraScript
{
    PrepareAuraScript(spell_custom_grove_ranger_power);

    void CalculateAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = true;
        if (!MysticEnchants::IsClauseActive(GetUnitOwner(), MysticEnchants::ENCHANT_GROVE_RANGER,
            MysticEnchants::GroveRanger::CLAUSE_RANGED_POWER))
            amount = 0;
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_custom_grove_ranger_power::CalculateAmount, EFFECT_0,
            SPELL_AURA_MOD_RANGED_ATTACK_POWER_OF_STAT_PERCENT);
    }
};

// 227842 - clause 2's aura is on with Spirit Focus, all a clause aura that follows a focus can ask for. The druid heal
// it needs too is clause 1's requirement, so its amount is 0 while clause 1 is not usable.
class spell_custom_grove_ranger_healing : public AuraScript
{
    PrepareAuraScript(spell_custom_grove_ranger_healing);

    void CalculateAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = true;
        if (!MysticEnchants::IsClauseActive(GetUnitOwner(), MysticEnchants::ENCHANT_GROVE_RANGER,
            MysticEnchants::GroveRanger::CLAUSE_RANGED_POWER))
            amount = 0;
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_custom_grove_ranger_healing::CalculateAmount, EFFECT_0,
            SPELL_AURA_MOD_SPELL_HEALING_OF_STAT_PERCENT);
    }
};

// 227843 - Blooming Shot. The bonus is decided once, at the cast; the heal lands at the spot with the damage.
class spell_custom_blooming_shot : public SpellScript
{
    PrepareSpellScript(spell_custom_blooming_shot);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::GroveRanger::SPELL_BLOOMING_SHOT_HEAL });
    }

    SpellCastResult CheckCast()
    {
        return MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_GROVE_RANGER,
            MysticEnchants::GroveRanger::CLAUSE_BLOOMING_SHOT) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void HandleCast()
    {
        if (Player* player = GetCaster()->ToPlayer())
            _bonusPct = MysticEnchants::GroveRanger::OnBloomingShotCast(player);
    }

    void HandleHit()
    {
        int32 damage = GetHitDamage();
        SetHitDamage(AddPct(damage, _bonusPct));
    }

    void HandleLand(SpellEffIndex /*effIndex*/)
    {
        WorldLocation const* spot = GetExplTargetDest();
        SpellInfo const* heal = sSpellMgr->GetSpellInfo(MysticEnchants::GroveRanger::SPELL_BLOOMING_SHOT_HEAL);
        if (!spot || !heal)
            return;

        SpellCastTargets targets;
        targets.SetDst(*spot);
        CustomSpellValues values;
        values.AddSpellMod(SPELLVALUE_BASE_POINT1, _bonusPct);
        GetCaster()->CastSpell(targets, heal, &values, TRIGGERED_FULL_MASK);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_blooming_shot::CheckCast);
        OnCast += SpellCastFn(spell_custom_blooming_shot::HandleCast);
        OnHit += SpellHitFn(spell_custom_blooming_shot::HandleHit);
        OnEffectHit += SpellEffectFn(spell_custom_blooming_shot::HandleLand, EFFECT_1, SPELL_EFFECT_DUMMY);
    }

    int32 _bonusPct = 0;
};

// 227844 - Blooming Shot's heal: stronger by the percent it was cast with.
class spell_custom_blooming_shot_heal : public SpellScript
{
    PrepareSpellScript(spell_custom_blooming_shot_heal);

    void HandleHit()
    {
        int32 heal = GetHitHeal();
        SetHitHeal(AddPct(heal, GetSpellValue()->EffectBasePoints[EFFECT_1]));
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_blooming_shot_heal::HandleHit);
    }
};

// 227845 - Medicinal Sting: only while its clause is usable. The spell data keeps it to one enemy.
class spell_custom_medicinal_sting : public SpellScript
{
    PrepareSpellScript(spell_custom_medicinal_sting);

    SpellCastResult CheckCast()
    {
        return MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_GROVE_RANGER,
            MysticEnchants::GroveRanger::CLAUSE_MEDICINAL_STING) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_medicinal_sting::CheckCast);
    }
};

class Custom_EnchantGroveRanger : public PlayerScript
{
public:
    Custom_EnchantGroveRanger() : PlayerScript("Custom_EnchantGroveRanger",
        { PLAYERHOOK_ON_LEARN_SPELL, PLAYERHOOK_ON_FORGOT_SPELL })
    {
    }

    void OnPlayerLearnSpell(Player* player, uint32 spellId) override
    {
        MysticEnchants::GroveRanger::OnSpellsChanged(player, spellId);
    }

    void OnPlayerForgotSpell(Player* player, uint32 spellId) override
    {
        MysticEnchants::GroveRanger::OnSpellsChanged(player, spellId);
    }
};

void AddSC_custom_enchant_grove_ranger()
{
    RegisterSpellScript(spell_custom_blooming_shot);
    RegisterSpellScript(spell_custom_blooming_shot_heal);
    RegisterSpellScript(spell_custom_grove_ranger);
    RegisterSpellScript(spell_custom_grove_ranger_healing);
    RegisterSpellScript(spell_custom_grove_ranger_power);
    RegisterSpellScript(spell_custom_medicinal_sting);
    new Custom_EnchantGroveRanger();
}
