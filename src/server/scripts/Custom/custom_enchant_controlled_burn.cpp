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

// Custom: classless enchants W1, Controlled Burn: the scripts (EnchantControlledBurn.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantControlledBurn.h"
#include "EnchantHotStreak.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "Unit.h"

using namespace MysticEnchants;

// 226522 - clause 2: a direct Fire hit of the owner's Chaos Bolt, Incinerate, Searing Pain or Scorch adds a stack to
// the target. The row is family 0 (Scorch is a Mage spell); the ids are checked here.
class spell_custom_controlled_burn_builder : public AuraScript
{
    PrepareAuraScript(spell_custom_controlled_burn_builder);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ ControlledBurn::SPELL_CONTROLLED_BURN_STACK });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Spell const* spell = eventInfo.GetProcSpell();
        return spellInfo && eventInfo.GetActor() == GetUnitOwner() && eventInfo.GetActionTarget() &&
               !(spell && spell->IsTriggered()) && ControlledBurn::BuildsStack(OriginalOf(spellInfo->Id));
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        ControlledBurn::AddStack(GetTarget(), eventInfo.GetActionTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_controlled_burn_builder::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_controlled_burn_builder::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 226525 - clause 4: Conflagrate's direct hit counts toward Hot Streak, crit or not (a hit that does not crit clears
// Heating Up, as Fireball's does). Its DoT ticks are periodic and never reach the row.
class spell_custom_controlled_burn_hot_streak : public AuraScript
{
    PrepareAuraScript(spell_custom_controlled_burn_hot_streak);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Spell const* spell = eventInfo.GetProcSpell();
        return spellInfo && eventInfo.GetActor() == GetUnitOwner() && !(spell && spell->IsTriggered()) &&
               OriginalOf(spellInfo->Id) == ControlledBurn::SPELL_CONFLAGRATE;
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* caster = GetTarget();
        if (!IsClauseActive(caster, ENCHANT_CONTROLLED_BURN, ControlledBurn::CLAUSE_HOT_STREAK))
            return;

        HotStreak::CountHit(caster, (eventInfo.GetHitMask() & PROC_HIT_CRITICAL) != 0);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_controlled_burn_hot_streak::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_controlled_burn_hot_streak::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

// 50796 - Chaos Bolt: the player's own cast refreshes the caster's Immolate on the target and saves it from the next
// Conflagrate. The Havoc and Soulburn copies (200980) are another spell and do neither.
class spell_custom_controlled_burn_chaos_bolt : public SpellScript
{
    PrepareSpellScript(spell_custom_controlled_burn_chaos_bolt);

    bool _hit = false;

    // A reflected spell reaches AfterHit too, with the caster as its target.
    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        if (_hit && !GetSpell()->IsTriggered())
            ControlledBurn::OnChaosBoltHit(GetCaster(), GetHitUnit());
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_controlled_burn_chaos_bolt::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_controlled_burn_chaos_bolt::HandleAfterHit);
    }
};

void AddSC_custom_enchant_controlled_burn()
{
    RegisterSpellScript(spell_custom_controlled_burn_builder);
    RegisterSpellScript(spell_custom_controlled_burn_hot_streak);
    RegisterSpellScript(spell_custom_controlled_burn_chaos_bolt);
}
