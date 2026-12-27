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

// Custom: classless enchants W4, Dragon Warrior: the scripts (EnchantDragonWarrior.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantDragonWarrior.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 227110 - Dragon Warrior, the slotted enchant: its removal (an unslot, a build swap, the logout) takes the buff away.
class spell_custom_dragon_warrior_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_dragon_warrior_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::DragonWarrior::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_dragon_warrior_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 23881 - Bloodthirst and 20647 - Execute's damage, a second binding (beside spell_warr_bloodthirst_fury on 23881;
// Blood and Guts binds its own on 20647). A landed hit on the cast's explicit target, once per cast, grants a fresh
// Dragon Warrior and resets Slam. 20647 is cast triggered by Execute 5308's script, so triggered casts count; a miss,
// dodge or parry gives nothing. Sweeping Strikes' copies are their own spell ids.
class spell_custom_dragon_warrior_grant : public SpellScript
{
    PrepareSpellScript(spell_custom_dragon_warrior_grant);

    bool _hit = false;
    bool _done = false;

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::DragonWarrior::SPELL_DRAGON_WARRIOR_BUFF });
    }

    // A reflected spell reaches the hit hooks too, with the caster as its target: it is not SPELL_MISS_NONE here.
    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetHitUnit();
        if (_done || !_hit || !player || !target || target == player || target != GetExplTargetUnit() ||
            !MysticEnchants::DragonWarrior::Grants(MysticEnchants::OriginalOf(GetSpellInfo()->Id)))
            return;

        _done = true;
        MysticEnchants::DragonWarrior::Grant(player);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_dragon_warrior_grant::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_dragon_warrior_grant::HandleAfterHit);
    }
};

// 1464 - Slam, the only binding (spell_warr_slam was unbound in warrior-rework W0a). A non-triggered Slam cast while
// Dragon Warrior is up and the clause is active: OnCast takes the buff for this cast (before any hit), its hit on the
// explicit target deals 50% more (OnHit: after the done and taken bonuses, before the crit and armor), and AfterCast
// spends the buff and roars Dragon Fury, landed or not. The buff has no class mask, so no other spell (Cleave) reads
// or spends it.
class spell_custom_dragon_warrior_slam : public SpellScript
{
    PrepareSpellScript(spell_custom_dragon_warrior_slam);

    bool _empowered = false;
    bool _hit = false;

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::DragonWarrior::SPELL_DRAGON_WARRIOR_BUFF,
            MysticEnchants::DragonWarrior::SPELL_DRAGON_FURY });
    }

    void HandleOnCast()
    {
        _empowered = !GetSpell()->IsTriggered() &&
            MysticEnchants::DragonWarrior::IsSlam(MysticEnchants::OriginalOf(GetSpellInfo()->Id)) &&
            MysticEnchants::DragonWarrior::IsEmpowered(GetCaster());
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleHit()
    {
        Unit* target = GetHitUnit();
        if (!_empowered || !_hit || !target || target == GetCaster() || target != GetExplTargetUnit())
            return;

        SetHitDamage(MysticEnchants::DragonWarrior::Empowered(GetHitDamage()));
    }

    void HandleAfterCast()
    {
        if (!_empowered)
            return;

        _empowered = false;
        MysticEnchants::DragonWarrior::Spend(GetCaster()->ToPlayer());
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_custom_dragon_warrior_slam::HandleOnCast);
        BeforeHit += BeforeSpellHitFn(spell_custom_dragon_warrior_slam::HandleBeforeHit);
        OnHit += SpellHitFn(spell_custom_dragon_warrior_slam::HandleHit);
        AfterCast += SpellCastFn(spell_custom_dragon_warrior_slam::HandleAfterCast);
    }
};

void AddSC_custom_enchant_dragon_warrior()
{
    RegisterSpellScript(spell_custom_dragon_warrior_enchant);
    RegisterSpellScript(spell_custom_dragon_warrior_grant);
    RegisterSpellScript(spell_custom_dragon_warrior_slam);
}
