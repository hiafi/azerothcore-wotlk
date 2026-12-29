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

// Custom: classless enchants W7, Corrupted Bear Form: the scripts (EnchantCorruptedBearForm.h). Every effect is gated
// by MysticEnchants::IsClauseActive and form 8. The damage penalty 227741 is put on and taken off by
// MysticEnchants::BearGate (the listener below).

#include "EnchantBearGate.h"
#include "EnchantCorruptedBearForm.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 227740 - Corrupted Bear Form, the slotted enchant (beside spell_custom_enchant_bear_gate). Its spell_proc row is the
// player's landed melee auto attacks only: a miss, dodge or parry never fires it, and Maul and Mangle (Bear) are
// spells, which the row does not see.
class spell_custom_corrupted_bear_form_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_corrupted_bear_form_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::CorruptedBearForm::SPELL_CORRUPTED_STRIKE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetTarget();
        Unit* target = eventInfo.GetActionTarget();
        return eventInfo.GetActor() == owner && owner->IsPlayer() && !eventInfo.GetSpellInfo() && target &&
            target != owner && MysticEnchants::CorruptedBearForm::StrikesNow(owner);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        MysticEnchants::CorruptedBearForm::OnSwing(GetTarget()->ToPlayer(), eventInfo.GetActionTarget(),
            (eventInfo.GetHitMask() & PROC_HIT_CRITICAL) != 0);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_corrupted_bear_form_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_corrupted_bear_form_enchant::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

// 6807 - Maul (beside spell_dru_maul), 33878 - Mangle (Bear) (beside spell_dru_mangle). BeforeHit and AfterHit run in a
// pair for each target.
class spell_custom_corrupted_bear_form_ability : public SpellScript
{
    PrepareSpellScript(spell_custom_corrupted_bear_form_ability);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::CorruptedBearForm::SPELL_CORRUPTED_STRIKE,
            MysticEnchants::CorruptedBearForm::SPELL_CORRUPTION });
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _landed = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        MysticEnchants::CorruptedBearForm::OnAbilityHit(GetCaster()->ToPlayer(), GetSpell(), GetHitUnit(), _landed);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_corrupted_bear_form_ability::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_corrupted_bear_form_ability::HandleAfterHit);
    }

    bool _landed = false;
};

void AddSC_custom_enchant_corrupted_bear_form()
{
    MysticEnchants::BearGate::Register({ MysticEnchants::CorruptedBearForm::SPELL_CORRUPTED_BEAR_FORM_AURA,
        &MysticEnchants::CorruptedBearForm::IsStrikeActive,
        MysticEnchants::CorruptedBearForm::SPELL_CORRUPTED_BEAR_FORM_FORM });
    RegisterSpellScript(spell_custom_corrupted_bear_form_enchant);
    RegisterSpellScript(spell_custom_corrupted_bear_form_ability);
}
