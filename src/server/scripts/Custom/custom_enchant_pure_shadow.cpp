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

// Custom: classless enchants P1, Pure Shadow and its three amplifiers: the scripts (EnchantPureShadow.h). Every effect
// is gated by MysticEnchants::IsClauseActive.

#include "EnchantPureShadow.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include <algorithm>
#include <list>

using namespace MysticEnchants;

// 226220 - Pure Shadow, the slotted enchant. Its stacks do not outlive it.
class spell_custom_pure_shadow_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_pure_shadow_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(PureShadow::SPELL_PURE_SHADOW_STACKS);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_pure_shadow_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 226221 - Pure Shadow, the stacks. However they go (spent, run out, death, unslot), the amplifiers' buffs go too.
class spell_custom_pure_shadow_stacks : public AuraScript
{
    PrepareAuraScript(spell_custom_pure_shadow_stacks);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Player* player = GetTarget()->ToPlayer())
            PureShadow::RemoveAmplifierStacks(player);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_pure_shadow_stacks::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 226240, 226260 - Deepening Shadow and Piercing Shadow, the slotted enchants: slotted or unslotted while stacks are
// up, their buff follows at once.
class spell_custom_pure_shadow_amplifier : public AuraScript
{
    PrepareAuraScript(spell_custom_pure_shadow_amplifier);

    void HandleChange(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Player* player = GetTarget()->ToPlayer())
            PureShadow::SyncAmplifiers(player);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_pure_shadow_amplifier::HandleChange, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_pure_shadow_amplifier::HandleChange, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 686, 17877, 32379 - Shadow Bolt, Shadowburn, Shadow Word: Death. A stack per cast, whether or not it hits; triggered
// copies give none.
class spell_custom_pure_shadow_builder : public SpellScript
{
    PrepareSpellScript(spell_custom_pure_shadow_builder);

    void HandleAfterCast()
    {
        if (GetSpell()->IsTriggered())
            return;

        if (Player* player = GetCaster()->ToPlayer())
            PureShadow::AddStack(player);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_custom_pure_shadow_builder::HandleAfterCast);
    }
};

// 30283 - Shadowfury spends the stacks.
class spell_custom_pure_shadow_spender : public SpellScript
{
    PrepareSpellScript(spell_custom_pure_shadow_spender);

    void HandleAfterCast()
    {
        if (GetSpell()->IsTriggered())
            return;

        Player* player = GetCaster()->ToPlayer();
        WorldLocation const* dest = GetExplTargetDest();
        if (player && dest)
            PureShadow::OnShadowfury(player, dest->GetPositionX(), dest->GetPositionY(), dest->GetPositionZ());
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_custom_pure_shadow_spender::HandleAfterCast);
    }
};

// 226222 - Shadow Crash: one hit's damage, split between the enemies hit.
class spell_custom_shadow_crash : public SpellScript
{
    PrepareSpellScript(spell_custom_shadow_crash);

    void HandleHit()
    {
        std::list<TargetInfo> const& targets = *GetSpell()->GetUniqueTargetInfo();
        auto const hit = std::count_if(targets.begin(), targets.end(),
            [](TargetInfo const& target) { return target.missCondition == SPELL_MISS_NONE; });
        SetHitDamage(PureShadow::SplitDamage(GetHitDamage(), targets.size(), std::size_t(hit)));
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_shadow_crash::HandleHit);
    }
};

// 17877 - Shadowburn (Quickened Fury): its damage shortens Shadowfury's cooldown.
class spell_custom_quickened_fury : public SpellScript
{
    PrepareSpellScript(spell_custom_quickened_fury);

    bool _hit = false;

    // A reflected Shadowburn reaches AfterHit too, with the caster as its target.
    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        Player* player = GetCaster()->ToPlayer();
        if (_hit && player)
            PureShadow::OnShadowburnDamage(player);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_quickened_fury::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_quickened_fury::HandleAfterHit);
    }
};

void AddSC_custom_enchant_pure_shadow()
{
    RegisterSpellScript(spell_custom_pure_shadow_enchant);
    RegisterSpellScript(spell_custom_pure_shadow_stacks);
    RegisterSpellScript(spell_custom_pure_shadow_amplifier);
    RegisterSpellScript(spell_custom_pure_shadow_builder);
    RegisterSpellScript(spell_custom_pure_shadow_spender);
    RegisterSpellScript(spell_custom_shadow_crash);
    RegisterSpellScript(spell_custom_quickened_fury);
}
