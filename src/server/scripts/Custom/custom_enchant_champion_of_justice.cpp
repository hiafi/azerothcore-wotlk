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

// Custom: classless enchants W10, Champion of Justice: the scripts (EnchantChampionOfJustice.h). Every effect is gated
// by MysticEnchants::IsClauseActive.

#include "Chat.h"
#include "EnchantAllyHeal.h"
#include "EnchantChampionOfJustice.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 228220 - Champion of Justice, the slotted enchant. Its removal (an unslot, a build swap, the logout) takes Justice
// and the bond away.
class spell_custom_champion_of_justice : public AuraScript
{
    PrepareAuraScript(spell_custom_champion_of_justice);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ChampionOfJustice::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_champion_of_justice::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 35395 - Crusader Strike, a binding beside the stock scripts: a hit grants a charge of Justice. AfterHit never runs
// for a miss, a dodge or a parry.
class spell_custom_champion_of_justice_builder : public SpellScript
{
    PrepareSpellScript(spell_custom_champion_of_justice_builder);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::ChampionOfJustice::SPELL_JUSTICE });
    }

    void HandleAfterHit()
    {
        MysticEnchants::ChampionOfJustice::OnCrusaderStrikeHit(GetCaster()->ToPlayer(), GetSpellInfo()->Id,
            GetSpell()->IsTriggered());
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_champion_of_justice_builder::HandleAfterHit);
    }
};

// 53385 - Divine Storm, a binding beside the stock scripts: Divine Justice once per cast that hit an enemy. Its
// EFFECT_0 and EFFECT_1 also hit the paladin, skipped.
class spell_custom_champion_of_justice_divine_storm : public SpellScript
{
    PrepareSpellScript(spell_custom_champion_of_justice_divine_storm);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::ChampionOfJustice::SPELL_DIVINE_JUSTICE,
            MysticEnchants::ChampionOfJustice::SPELL_DIVINE_JUSTICE_AMOUNT });
    }

    void HandleAfterHit()
    {
        Unit* target = GetHitUnit();
        if (target && target != GetCaster() && !GetCaster()->IsFriendlyTo(target))
            _hitEnemy = true;
    }

    void HandleAfterCast()
    {
        if (_hitEnemy)
            MysticEnchants::ChampionOfJustice::OnDivineStormHit(GetCaster()->ToPlayer());
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_champion_of_justice_divine_storm::HandleAfterHit);
        AfterCast += SpellCastFn(spell_custom_champion_of_justice_divine_storm::HandleAfterCast);
    }

private:
    bool _hitEnemy = false;
};

// 228222 - Crusader's Justice, the button. The charge is its CasterAuraSpell. Every refusal comes before the cost and
// the charge; a strike that misses keeps both spent.
class spell_custom_crusaders_justice : public SpellScript
{
    PrepareSpellScript(spell_custom_crusaders_justice);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::ChampionOfJustice::SPELL_CRUSADERS_JUSTICE_STRIKE,
            MysticEnchants::ChampionOfJustice::SPELL_CRUSADERS_JUSTICE_HEAL,
            MysticEnchants::ChampionOfJustice::SPELL_CRUSADERS_BOND });
    }

    SpellCastResult CheckCast()
    {
        using MysticEnchants::ChampionOfJustice::StrikeRefusal;

        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetExplTargetUnit();
        if (!MysticEnchants::IsClauseActive(player, MysticEnchants::ENCHANT_CHAMPION_OF_JUSTICE,
            MysticEnchants::ChampionOfJustice::CLAUSE_CRUSADERS_JUSTICE))
            return SPELL_FAILED_SPELL_UNAVAILABLE;

        if (!target)
            return SPELL_FAILED_BAD_TARGETS;

        if (player->IsFriendlyTo(target))
            return MysticEnchants::AllyHeal::CanHeal(player, target,
                MysticEnchants::ChampionOfJustice::SPELL_CRUSADERS_JUSTICE_HEAL) ? SPELL_CAST_OK :
                SPELL_FAILED_BAD_TARGETS;

        switch (MysticEnchants::ChampionOfJustice::CheckStrike(player, target))
        {
            case StrikeRefusal::None:
                return SPELL_CAST_OK;
            case StrikeRefusal::OutOfRange:
                return SPELL_FAILED_OUT_OF_RANGE;
            case StrikeRefusal::NotInFront:
                return SPELL_FAILED_UNIT_NOT_INFRONT;
            case StrikeRefusal::NoWeapon:
                // EQUIPPED_ITEM_CLASS would name the button's own item class, and it has none.
                ChatHandler(player->GetSession()).SendNotification("You must have a melee weapon equipped");
                return SPELL_FAILED_DONT_REPORT;
            case StrikeRefusal::BadTarget:
                break;
        }

        return SPELL_FAILED_BAD_TARGETS;
    }

    void HandleOnCast()
    {
        MysticEnchants::ChampionOfJustice::SpendJustice(GetCaster()->ToPlayer());
    }

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetHitUnit();
        if (!player || !target)
            return;

        if (player->IsFriendlyTo(target))
            MysticEnchants::ChampionOfJustice::HealAndBond(player, target);
        else
            MysticEnchants::ChampionOfJustice::Strike(player, target, GetSpell()->GetPowerCost());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_crusaders_justice::CheckCast);
        OnCast += SpellCastFn(spell_custom_crusaders_justice::HandleOnCast);
        OnEffectHitTarget += SpellEffectFn(spell_custom_crusaders_justice::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 228223 - the strike half, beside Crusader Strike's own scripts. The button passes its mana cost in EFFECT_2; read
// raw, so no Crusader Strike talent can change it.
class spell_custom_crusaders_justice_strike : public SpellScript
{
    PrepareSpellScript(spell_custom_crusaders_justice_strike);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleAfterHit()
    {
        int32 const damage = GetHitDamage();
        MysticEnchants::ChampionOfJustice::OnStrikeLanded(GetCaster()->ToPlayer(), damage > 0 ? uint32(damage) : 0,
            GetSpellValue()->EffectBasePoints[EFFECT_2]);
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_crusaders_justice_strike::HandleAfterHit);
    }
};

// The enchant aura stays through death, so the bond on another ally needs its own clean-up.
class Custom_EnchantChampionOfJustice : public PlayerScript
{
public:
    Custom_EnchantChampionOfJustice()
        : PlayerScript("Custom_EnchantChampionOfJustice", { PLAYERHOOK_ON_PLAYER_JUST_DIED }) { }

    void OnPlayerJustDied(Player* player) override
    {
        if (player->HasAura(MysticEnchants::ChampionOfJustice::SPELL_CHAMPION_OF_JUSTICE_AURA))
            MysticEnchants::ChampionOfJustice::Clear(player);
    }
};

void AddSC_custom_enchant_champion_of_justice()
{
    RegisterSpellScript(spell_custom_champion_of_justice);
    RegisterSpellScript(spell_custom_champion_of_justice_builder);
    RegisterSpellScript(spell_custom_champion_of_justice_divine_storm);
    RegisterSpellScript(spell_custom_crusaders_justice);
    RegisterSpellScript(spell_custom_crusaders_justice_strike);
    new Custom_EnchantChampionOfJustice();
}
