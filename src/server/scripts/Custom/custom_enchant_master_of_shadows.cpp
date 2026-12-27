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

// Custom: classless enchants W4, Master of Shadows: the scripts (EnchantMasterOfShadows.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantMasterOfShadows.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"

namespace
{
    // This spell's entry for `target` in its target list, or null.
    TargetInfo* MasterOfShadowsTargetEntry(Spell* spell, Unit const* target)
    {
        if (!spell || !target)
            return nullptr;

        for (TargetInfo& info : *spell->GetUniqueTargetInfo())
            if (info.targetGUID == target->GetGUID())
                return &info;

        return nullptr;
    }
}

// 227030 - Master of Shadows, the slotted enchant. Its stacks and buff do not outlive it.
class spell_custom_master_of_shadows_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_master_of_shadows_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::MasterOfShadows::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_master_of_shadows_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 1752 Sinister Strike, 2098 Eviscerate, and any twin of them: a third binding beside the stock scripts. A landed hit
// on an enemy (AfterHit runs only for a unit that was hit; Eviscerate's EFFECT_1 also hits the rogue, skipped) adds a
// Shadow Strike, a crit when this hit crit. The role comes from OriginalOf, so a twin bound here counts as its
// original.
class spell_custom_master_of_shadows_hit : public SpellScript
{
    PrepareSpellScript(spell_custom_master_of_shadows_hit);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::MasterOfShadows::SPELL_SHADOW_STRIKE,
            MysticEnchants::MasterOfShadows::SPELL_APPRENTICE_OF_SHADOWS,
            MysticEnchants::MasterOfShadows::SPELL_MASTER_OF_SHADOWS_BUFF });
    }

    void HandleAfterHit()
    {
        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetHitUnit();
        if (!player || !target || target == player)
            return;

        MysticEnchants::MasterOfShadows::Role const role =
            MysticEnchants::MasterOfShadows::RoleOf(MysticEnchants::OriginalOf(GetSpellInfo()->Id));
        TargetInfo const* entry = MasterOfShadowsTargetEntry(GetSpell(), target);
        MysticEnchants::MasterOfShadows::OnStrikeHit(player, target, role, entry && entry->crit,
            GetSpell()->IsTriggered());
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_master_of_shadows_hit::HandleAfterHit);
    }
};

// 1943 - Rupture, a binding beside the stock scripts: a landed Rupture on an enemy spends 5 Apprentice stacks. Its
// EFFECT_1 hits the rogue too, skipped.
class spell_custom_master_of_shadows_rupture : public SpellScript
{
    PrepareSpellScript(spell_custom_master_of_shadows_rupture);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleAfterHit()
    {
        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetHitUnit();
        if (player && target && target != player)
            MysticEnchants::MasterOfShadows::OnRuptureHit(player, GetSpell()->IsTriggered());
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_master_of_shadows_rupture::HandleAfterHit);
    }
};

// 703 Garrote, 1943 Rupture: a new aura (AURA_EFFECT_HANDLE_REAL; a refresh is a REAPPLY and a tick no apply at all)
// adds a Shadow Strike on its target. Every new one counts, Cut Throat's triggered Garrote and Indiscriminate Carnage's
// Rupture copies included. Never a crit: a damage over time has no direct hit.
class spell_custom_master_of_shadows_bleed : public AuraScript
{
    PrepareAuraScript(spell_custom_master_of_shadows_bleed);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* caster = GetCaster();
        Player* player = caster ? caster->ToPlayer() : nullptr;
        if (player && MysticEnchants::MasterOfShadows::IsStrikingBleed(MysticEnchants::OriginalOf(GetId())))
            MysticEnchants::MasterOfShadows::OnBleedApplied(player, GetTarget());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_master_of_shadows_bleed::HandleApply, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE, AURA_EFFECT_HANDLE_REAL);
    }
};

// 227031 - Shadow Strike. Its crit is the trigger's (EFFECT_2's value), set before the hit is computed (the crit
// bonus is applied after OnHit, from this entry's crit); OnHit, after the done and taken bonuses, multiplies the hit by
// the Sinister Strike modifiers (EFFECT_1's value, a percent).
class spell_custom_shadow_strike : public SpellScript
{
    PrepareSpellScript(spell_custom_shadow_strike);

    void HandleBeforeHit(SpellMissInfo /*missInfo*/)
    {
        if (TargetInfo* entry = MasterOfShadowsTargetEntry(GetSpell(), GetHitUnit()))
            entry->crit = GetSpellValue()->EffectBasePoints[EFFECT_2] != 0;
    }

    void HandleHit()
    {
        SetHitDamage(MysticEnchants::MasterOfShadows::StrikeDamage(GetHitDamage(),
            GetSpellValue()->EffectBasePoints[EFFECT_1]));
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_shadow_strike::HandleBeforeHit);
        OnHit += SpellHitFn(spell_custom_shadow_strike::HandleHit);
    }
};

void AddSC_custom_enchant_master_of_shadows()
{
    RegisterSpellScript(spell_custom_master_of_shadows_enchant);
    RegisterSpellScript(spell_custom_master_of_shadows_hit);
    RegisterSpellScript(spell_custom_master_of_shadows_rupture);
    RegisterSpellScript(spell_custom_master_of_shadows_bleed);
    RegisterSpellScript(spell_custom_shadow_strike);
}
