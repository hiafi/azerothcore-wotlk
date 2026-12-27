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

// Custom: classless enchants W4, Fury of the Titans: the scripts (EnchantFuryOfTheTitans.h). Every effect is gated by
// MysticEnchants::IsClauseActive. Clause 2 (the builder) is custom_enchant_warrior_points.cpp's.

#include "EnchantFuryOfTheTitans.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "PlayerScript.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include "UnitScript.h"
#include "WarriorMechanics.h"

namespace
{
    bool TitanicStrikeActive(Unit* caster)
    {
        return MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_FURY_OF_THE_TITANS,
            MysticEnchants::FuryOfTheTitans::CLAUSE_TITANIC_STRIKE);
    }

    // The core takes the points in the cast's finish phase, after every target's hit and after the off-hand strike
    // the main hand's OnCast casts, so both strikes read them on the caster (Elemental Destruction's rule).
    void RaiseForPoints(SpellScript* script, Unit* caster)
    {
        if (!caster || !script->GetHitDamage())
            return;

        script->SetHitDamage(MysticEnchants::FuryOfTheTitans::StrikeAmount(script->GetHitDamage(),
            caster->GetComboPoints()));
    }
}

// 227071 - Titanic Strike: a warrior finisher (the core needs 1 point on the target and spends them). The main-hand
// strike is raised by 20% per point. The cast itself (OnCast, before the main hand rolls and before the finish phase
// takes the points) casts the off-hand strike 227072 when an off-hand weapon is wielded and sets Titanic Momentum to 3
// stacks: each hand rolls its own hit, so a main-hand miss, dodge or parry still gives the off hand and Momentum.
class spell_custom_titanic_strike : public SpellScript
{
    PrepareSpellScript(spell_custom_titanic_strike);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::FuryOfTheTitans::SPELL_TITANIC_STRIKE_OFF_HAND,
            MysticEnchants::FuryOfTheTitans::SPELL_TITANIC_MOMENTUM });
    }

    SpellCastResult HandleCheckCast()
    {
        return TitanicStrikeActive(GetCaster()) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    // The weapon effect's whole hit (done and taken bonuses in, before the crit and armor).
    void HandleHit(SpellEffIndex /*effIndex*/)
    {
        RaiseForPoints(this, GetCaster());
    }

    void HandleOnCast()
    {
        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetExplTargetUnit();
        if (!player || !target || target == player)
            return;

        // The Rampage shape: the off-hand strike rows skip the cast-time weapon check (EquippedItemClass -1), so no
        // off-hand weapon, no strike. The guard keeps one press spending one Recklessness or Bloodsurge charge.
        if (target->IsAlive() && player->HasOffhandWeaponForAttack())
        {
            Warrior::PressChargeGuard const chargeGuard(player);
            player->CastSpell(target, MysticEnchants::FuryOfTheTitans::SPELL_TITANIC_STRIKE_OFF_HAND,
                TRIGGERED_FULL_MASK);
        }

        MysticEnchants::FuryOfTheTitans::GrantMomentum(player);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_titanic_strike::HandleCheckCast);
        OnEffectHitTarget += SpellEffectFn(spell_custom_titanic_strike::HandleHit, EFFECT_0,
            SPELL_EFFECT_WEAPON_PERCENT_DAMAGE);
        OnCast += SpellCastFn(spell_custom_titanic_strike::HandleOnCast);
    }
};

// 227072 - Titanic Strike (off hand): cast inside the main hand's OnCast, before the finisher's points are spent.
class spell_custom_titanic_strike_off_hand : public SpellScript
{
    PrepareSpellScript(spell_custom_titanic_strike_off_hand);

    void HandleHit(SpellEffIndex /*effIndex*/)
    {
        RaiseForPoints(this, GetCaster());
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_custom_titanic_strike_off_hand::HandleHit, EFFECT_0,
            SPELL_EFFECT_WEAPON_PERCENT_DAMAGE);
    }
};

// 227070 - the enchant aura: going off (unslot, or for any reason) takes Titanic Momentum and the press away.
class spell_custom_fury_of_the_titans_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_fury_of_the_titans_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::FuryOfTheTitans::OnEnchantRemoved(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_fury_of_the_titans_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// Titanic Momentum's spend: every warrior-family cast a player presses (not triggered). The body stops at two aura
// lookups for a player without the buff or a press.
class custom_enchant_fury_of_the_titans_cast : public PlayerScript
{
public:
    custom_enchant_fury_of_the_titans_cast()
        : PlayerScript("custom_enchant_fury_of_the_titans_cast", { PLAYERHOOK_ON_SPELL_CAST })
    {
    }

    void OnPlayerSpellCast(Player* player, Spell* spell, bool /*skipCheck*/) override
    {
        if (!player || !spell || spell->IsTriggered() || spell->GetSpellInfo()->SpellFamilyName != SPELLFAMILY_WARRIOR)
            return;

        MysticEnchants::FuryOfTheTitans::OnWarriorCast(player, spell);
    }
};

// The press's 15%: pre-mitigation spell damage (Unit::CalculateSpellDamageTaken), every hit of the press.
class custom_enchant_fury_of_the_titans_damage : public UnitScript
{
public:
    custom_enchant_fury_of_the_titans_damage()
        : UnitScript("custom_enchant_fury_of_the_titans_damage", true, { UNITHOOK_MODIFY_SPELL_DAMAGE_TAKEN })
    {
    }

    void ModifySpellDamageTaken(Unit* /*target*/, Unit* attacker, int32& damage, SpellInfo const* spellInfo) override
    {
        MysticEnchants::FuryOfTheTitans::ModifyPressHit(attacker, damage, spellInfo);
    }
};

void AddSC_custom_enchant_fury_of_the_titans()
{
    RegisterSpellScript(spell_custom_titanic_strike);
    RegisterSpellScript(spell_custom_titanic_strike_off_hand);
    RegisterSpellScript(spell_custom_fury_of_the_titans_enchant);
    new custom_enchant_fury_of_the_titans_cast();
    new custom_enchant_fury_of_the_titans_damage();
}
