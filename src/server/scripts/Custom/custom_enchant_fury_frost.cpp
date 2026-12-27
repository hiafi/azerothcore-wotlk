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

// Custom: classless enchants W4, Glacial Fury: the scripts (EnchantFuryFrost.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantFuryFrost.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include "WarriorMechanics.h"

// 23881 - Bloodthirst, 1680 - Whirlwind. One roll per cast, on its first landed target (AfterHit runs only for a unit
// the cast hit): 20% through Proc Chance to give Fingers of Frost, cast on yourself as Ice Lash grants it, so no mage
// talent or roll is touched. A script binding, not a class-mask row: Whirlwind's off-hand 44949 and Bladestorm's whirl
// 50622 share its bit and must not roll. Triggered casts roll nothing, as Bloodsurge's row.
class spell_custom_fury_frost_strike : public SpellScript
{
    PrepareSpellScript(spell_custom_fury_frost_strike);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::FuryFrost::SPELL_FINGERS_OF_FROST });
    }

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleAfterHit()
    {
        Unit* target = GetHitUnit();
        if (_rolled || !target || target == GetCaster())
            return;

        _rolled = true;
        Player* player = GetCaster()->ToPlayer();
        if (GetSpell()->IsTriggered() || !MysticEnchants::IsClauseActive(player, MysticEnchants::ENCHANT_FURY_FROST,
                MysticEnchants::FuryFrost::CLAUSE_FINGERS))
            return;

        if (Warrior::RollProcChance(player, MysticEnchants::FuryFrost::FINGERS_CHANCE_PCT))
            player->CastSpell(player, MysticEnchants::FuryFrost::SPELL_FINGERS_OF_FROST, true);
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_fury_frost_strike::HandleAfterHit);
    }

    bool _rolled = false;
};

// 30455 - Ice Lance. Fingers of Frost is noted at the cast (the CAST-phase proc of 74396 spends a charge after OnCast);
// a real cast that began with it credits 15 rage to the Enrage meter after it (Warrior::AddRagePaid: nothing without
// an Enrage rank). While Enraged, the hit gains the Enrage bonus (Enrage 204636 itself raises Physical only).
// BeforeHit, so the Splintering Ice copy, which reads the hit in OnHit, always sees the raised hit whatever the binding
// order.
class spell_custom_fury_frost_ice_lance : public SpellScript
{
    PrepareSpellScript(spell_custom_fury_frost_ice_lance);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleOnCast()
    {
        _creditPower = MysticEnchants::FuryFrost::EnrageCreditPower(
            GetCaster()->HasAura(MysticEnchants::FuryFrost::SPELL_FINGERS_OF_FROST), GetSpell()->IsTriggered());
    }

    void HandleAfterCast()
    {
        Player* player = GetCaster()->ToPlayer();
        if (_creditPower > 0 && MysticEnchants::IsClauseActive(player, MysticEnchants::ENCHANT_FURY_FROST,
                MysticEnchants::FuryFrost::CLAUSE_ENRAGE))
            Warrior::AddRagePaid(player, _creditPower);
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        if (missInfo != SPELL_MISS_NONE)
            return;

        Player* player = GetCaster()->ToPlayer();
        if (!Warrior::IsEnraged(player) || !MysticEnchants::IsClauseActive(player,
                MysticEnchants::ENCHANT_FURY_FROST, MysticEnchants::FuryFrost::CLAUSE_ENRAGE))
            return;

        SetHitDamage(MysticEnchants::FuryFrost::EnragedHit(GetHitDamage(), Warrior::GetEnrageBonusPct(player)));
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_custom_fury_frost_ice_lance::HandleOnCast);
        AfterCast += SpellCastFn(spell_custom_fury_frost_ice_lance::HandleAfterCast);
        BeforeHit += BeforeSpellHitFn(spell_custom_fury_frost_ice_lance::HandleBeforeHit);
    }

    int32 _creditPower = 0;
};

// 227190 - Glacial Fury, the slotted enchant. Unslot, build swap and logout take away the Fingers of Frost charges it
// may have given, unless the player has the Fingers of Frost talent (its own charges cannot be told apart).
class spell_custom_fury_frost_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_fury_frost_aura);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* target = GetTarget();
        if (!MysticEnchants::OwnsAnyRank(target, MysticEnchants::FuryFrost::SPELL_FINGERS_OF_FROST_R1))
            target->RemoveAurasDueToSpell(MysticEnchants::FuryFrost::SPELL_FINGERS_OF_FROST);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_fury_frost_aura::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_custom_enchant_fury_frost()
{
    RegisterSpellScript(spell_custom_fury_frost_strike);
    RegisterSpellScript(spell_custom_fury_frost_ice_lance);
    RegisterSpellScript(spell_custom_fury_frost_aura);
}
