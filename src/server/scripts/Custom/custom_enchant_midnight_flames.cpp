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

// Custom: classless enchants W1, Midnight Flames: the scripts (EnchantMidnightFlames.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantMidnightFlames.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "Unit.h"

using namespace MysticEnchants;

// 226400 - Midnight Flames: a tick of the caster's Corruption, Immolate, Conflagrate DoT or Shadowflame DoT 47960 adds
// a Shadow Kindling to the target. The row is periodic damage only; the ids are checked in OnTick.
class spell_custom_midnight_flames_tick : public AuraScript
{
    PrepareAuraScript(spell_custom_midnight_flames_tick);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MidnightFlames::SPELL_SHADOW_KINDLING });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && eventInfo.GetActor() == GetUnitOwner() && eventInfo.GetActionTarget() &&
               MidnightFlames::AddsKindling(OriginalOf(spellInfo->Id));
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        MidnightFlames::OnTick(GetTarget(), eventInfo.GetActionTarget(), eventInfo.GetSpellInfo());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_midnight_flames_tick::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_midnight_flames_tick::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 11366 - Pyroblast: the hit spends the caster's Shadow Kindling on the target for more direct damage. OnHit runs
// before the crit roll, so the crit (and Ignite) see the raised hit; the DoT part (GetHitAura) is left as it is. The
// raise is relative, so its order against spell_mage_pyroblast's Hot Streak Mastery does not matter.
class spell_custom_midnight_flames_pyroblast : public SpellScript
{
    PrepareSpellScript(spell_custom_midnight_flames_pyroblast);

    bool _hit = false;

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleOnHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!_hit || !caster || !target || caster == target)
            return;

        uint8 const stacks = MidnightFlames::SpendKindling(caster, target);
        int32 damage = GetHitDamage();
        if (stacks && damage > 0)
            SetHitDamage(AddPct(damage, MidnightFlames::BonusPct(stacks)));
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_midnight_flames_pyroblast::HandleBeforeHit);
        OnHit += SpellHitFn(spell_custom_midnight_flames_pyroblast::HandleOnHit);
    }
};

void AddSC_custom_enchant_midnight_flames()
{
    RegisterSpellScript(spell_custom_midnight_flames_tick);
    RegisterSpellScript(spell_custom_midnight_flames_pyroblast);
}
