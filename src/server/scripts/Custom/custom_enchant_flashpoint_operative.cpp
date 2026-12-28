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

// Custom: classless enchants W5, Flashpoint Operative: the scripts (EnchantFlashpointOperative.h). Every effect is
// gated by MysticEnchants::IsClauseActive.

#include "EnchantFlashpointOperative.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellScript.h"

// 227230 - Flashpoint Operative, the slotted enchant. Its stacks and buff do not outlive it.
class spell_custom_flashpoint_operative_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_flashpoint_operative_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::FlashpointOperative::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_flashpoint_operative_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 53301 Explosive Shot, 19434 Aimed Shot: a binding beside the stock scripts. A cast that is not triggered fires a
// Burst Shot at its target, once per cast (AfterCast runs at the cast, never for the Explosive Shot blasts, which are
// 53352 from the aura's ticks). The role comes from OriginalOf, so a twin bound here counts as its original.
class spell_custom_flashpoint_operative_trigger : public SpellScript
{
    PrepareSpellScript(spell_custom_flashpoint_operative_trigger);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::FlashpointOperative::SPELL_BURST_SHOT });
    }

    void HandleAfterCast()
    {
        MysticEnchants::FlashpointOperative::OnTriggerCast(GetCaster()->ToPlayer(), GetExplTargetUnit(),
            MysticEnchants::OriginalOf(GetSpellInfo()->Id), GetSpell()->IsTriggered());
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_custom_flashpoint_operative_trigger::HandleAfterCast);
    }
};

// 227231 - Burst Shot. A landed hit (not a miss, dodge, immune or other avoid) grants a Powder Burn stack.
class spell_custom_burst_shot : public SpellScript
{
    PrepareSpellScript(spell_custom_burst_shot);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::FlashpointOperative::SPELL_POWDER_BURN });
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _landed = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        Unit* caster = GetCaster();
        if (_landed && caster && GetHitUnit() && GetHitUnit() != caster)
            MysticEnchants::FlashpointOperative::OnBurstShotHit(caster->ToPlayer());
        _landed = false;
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_burst_shot::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_burst_shot::HandleAfterHit);
    }

private:
    bool _landed = false;
};

// 11366 - Pyroblast, a fourth binding beside spell_mage_pyroblast, spell_custom_consumed_by_fire_pyroblast and
// spell_custom_midnight_flames_pyroblast. OnCast (before the launch and the hit) spends Powder Burn and grants the
// buff; the spent count stays in this instance, so a stack gained while the Pyroblast flies is not counted and a later
// cast cannot spend these again. OnHit, before the crit roll, raises the hit and the burn this hit applied (the
// Pyroblast's damage is both parts, as for spell_mage_pyroblast's Hot Streak Mastery); the raise is relative, so its
// order against the other bindings does not matter. A refreshed burn has just been recalculated from scratch, so this
// never compounds.
class spell_custom_flashpoint_operative_pyroblast : public SpellScript
{
    PrepareSpellScript(spell_custom_flashpoint_operative_pyroblast);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::FlashpointOperative::SPELL_POWDER_BURN,
            MysticEnchants::FlashpointOperative::SPELL_FLASHPOINT_HUNTER,
            MysticEnchants::FlashpointOperative::SPELL_FLASHPOINT_MAGE });
    }

    void HandleCast()
    {
        _spent = MysticEnchants::FlashpointOperative::OnPyroblastCast(GetCaster()->ToPlayer(),
            MysticEnchants::OriginalOf(GetSpellInfo()->Id), GetSpell()->IsTriggered());
    }

    void HandleHit()
    {
        int32 const pct = MysticEnchants::FlashpointOperative::PyroblastBonusPct(_spent);
        Unit* target = GetHitUnit();
        if (pct <= 0 || !target || target == GetCaster())
            return;

        SetHitDamage(MysticEnchants::FlashpointOperative::Raised(GetHitDamage(), pct));

        if (Aura* aura = GetHitAura())
            for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
                if (AuraEffect* dot = aura->GetEffect(i))
                    if (dot->GetAuraType() == SPELL_AURA_PERIODIC_DAMAGE)
                        dot->ChangeAmount(MysticEnchants::FlashpointOperative::Raised(dot->GetAmount(), pct));
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_custom_flashpoint_operative_pyroblast::HandleCast);
        OnHit += SpellHitFn(spell_custom_flashpoint_operative_pyroblast::HandleHit);
    }

private:
    uint8 _spent = 0;
};

// 227233 - Flashpoint Operative, the buff's hunter half: expired, cancelled, dispelled or replaced, its hidden Living
// Bomb half goes with it.
class spell_custom_flashpoint_operative_buff : public AuraScript
{
    PrepareAuraScript(spell_custom_flashpoint_operative_buff);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::FlashpointOperative::OnBuffRemoved(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_flashpoint_operative_buff::HandleRemove, EFFECT_0,
            SPELL_AURA_ADD_PCT_MODIFIER, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_custom_enchant_flashpoint_operative()
{
    RegisterSpellScript(spell_custom_flashpoint_operative_enchant);
    RegisterSpellScript(spell_custom_flashpoint_operative_trigger);
    RegisterSpellScript(spell_custom_burst_shot);
    RegisterSpellScript(spell_custom_flashpoint_operative_pyroblast);
    RegisterSpellScript(spell_custom_flashpoint_operative_buff);
}
