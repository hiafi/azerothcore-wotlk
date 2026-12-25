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

// Custom: classless enchants W1, Hot Hands: the scripts (EnchantHotHands.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantHotHands.h"
#include "EnchantHotStreak.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "Unit.h"

using namespace MysticEnchants;

namespace
{
    // The free Pyroblast lives exactly as long as Hot Streak, and only while the enchant is on.
    void GrantFreePyroblast(Unit* mage)
    {
        if (mage && mage->HasAura(HotHands::SPELL_HOT_STREAK_PROC) &&
            IsClauseActive(mage, ENCHANT_HOT_HANDS, HotHands::CLAUSE_ENGINE))
            mage->CastSpell(mage, HotHands::SPELL_HOT_HANDS_FREE_PYROBLAST, true);
    }
}

// 226420 - the slotted enchant: a direct Pyroblast hit counts toward Hot Streak (a crit heats up, a non-crit resets,
// as for Fireball). Its spell_proc row is Pyroblast's class bit and direct magic damage only, so its DoT ticks never
// count. Triggered Pyroblasts never proc.
class spell_custom_hot_hands_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_hot_hands_enchant);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && eventInfo.GetActor() == owner &&
            HotHands::CountsTowardHotStreak(OriginalOf(spellInfo->Id)) &&
            IsClauseActive(owner, ENCHANT_HOT_HANDS, HotHands::CLAUSE_ENGINE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        HotStreak::CountHit(GetTarget(), (eventInfo.GetHitMask() & PROC_EX_CRITICAL_HIT) != 0);
    }

    // Slotted while Hot Streak is up: that one is free too (when the clause is already usable).
    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GrantFreePyroblast(GetTarget());
    }

    // Unslotted: no free Pyroblast outlives the enchant.
    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(HotHands::SPELL_HOT_HANDS_FREE_PYROBLAST);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_hot_hands_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_hot_hands_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectApply += AuraEffectApplyFn(spell_custom_hot_hands_enchant::HandleApply, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_hot_hands_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 48108 - Hot Streak (the buff): gained with the enchant on, it brings the free Pyroblast 226421; it takes it away
// when it goes (spent by the instant Pyroblast's cast, expired, dispelled, death). The cost is set when the Pyroblast
// starts, before its cast drops 48108, so that Pyroblast is the free one. A refresh keeps both. Nothing changes for a
// mage without the enchant or on the Classic realm.
class spell_custom_hot_hands_hot_streak : public AuraScript
{
    PrepareAuraScript(spell_custom_hot_hands_hot_streak);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ HotHands::SPELL_HOT_HANDS_FREE_PYROBLAST });
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GrantFreePyroblast(GetTarget());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(HotHands::SPELL_HOT_HANDS_FREE_PYROBLAST);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_hot_hands_hot_streak::HandleApply, EFFECT_0,
            SPELL_AURA_ADD_PCT_MODIFIER, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_hot_hands_hot_streak::HandleRemove, EFFECT_0,
            SPELL_AURA_ADD_PCT_MODIFIER, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_custom_enchant_hot_hands()
{
    RegisterSpellScript(spell_custom_hot_hands_enchant);
    RegisterSpellScript(spell_custom_hot_hands_hot_streak);
}
