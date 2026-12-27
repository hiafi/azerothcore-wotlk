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

// Custom: classless enchants W4, Wind Rager: the scripts (EnchantWindRager.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantWindRager.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 227130 - Wind Rager, the slotted enchant. Its spell_proc row is every direct Physical hit the owner lands (melee
// swings and melee-class spells, triggered ones too; 10%, once every 6 sec, both scaled by Proc Chance): the owner's
// own damaging hit, while clause 2 is active and fewer than 2 charges are held, grants a charge of Calm Before the
// Storm. A rejected hit starts no internal cooldown. The removal of the enchant (an unslot, a build swap, the logout)
// takes Calm Before the Storm, Rising Winds and Rampant Tornado away.
class spell_custom_wind_rager_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_wind_rager_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::WindRager::SPELL_CALM_BEFORE_THE_STORM,
            MysticEnchants::WindRager::SPELL_RISING_WINDS, MysticEnchants::WindRager::SPELL_RAMPANT_TORNADO });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetTarget();
        DamageInfo* damage = eventInfo.GetDamageInfo();
        return eventInfo.GetActor() == owner && owner->IsPlayer() && damage && damage->GetDamage() > 0 &&
            eventInfo.GetActionTarget() != owner &&
            MysticEnchants::IsClauseActive(owner, MysticEnchants::ENCHANT_WIND_RAGER,
                                           MysticEnchants::WindRager::CLAUSE_HURRICANE_STRIKE) &&
            MysticEnchants::WindRager::CanGainCalm(MysticEnchants::WindRager::CalmCharges(owner));
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        MysticEnchants::WindRager::GrantCalm(GetTarget()->ToPlayer());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::WindRager::Clear(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_wind_rager_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_wind_rager_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_wind_rager_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 227131 - Wind Strike and 227133 - Hurricane Strike, the taught buttons: cast only while their clause is usable
// (Hurricane Strike's charge is its CasterAuraSpell). The main hand lands its own hit (1 Rising Winds, clause 3); then
// a Hurricane Strike spends its charge, and the off-hand strike follows on the explicit target when the warrior holds
// an off-hand weapon (dual wield or Titan's Grip), rolling its own hit.
class spell_custom_wind_rager_strike : public SpellScript
{
    PrepareSpellScript(spell_custom_wind_rager_strike);

    bool _hit = false;

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::WindRager::SPELL_WIND_STRIKE_OFF_HAND,
            MysticEnchants::WindRager::SPELL_HURRICANE_STRIKE_OFF_HAND });
    }

    SpellCastResult HandleCheckCast()
    {
        uint8 const clause = MysticEnchants::WindRager::ClauseOfTaught(GetSpellInfo()->Id);
        return clause && MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_WIND_RAGER, clause)
            ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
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
        if (!_hit || !player || !target || target == player || target != GetExplTargetUnit())
            return;

        _hit = false;
        MysticEnchants::WindRager::AddRisingWinds(player, MysticEnchants::WindRager::RISING_WINDS_PER_STRIKE_HIT);
    }

    void HandleAfterCast()
    {
        Player* player = GetCaster()->ToPlayer();
        if (!player)
            return;

        uint32 const spellId = GetSpellInfo()->Id;
        if (spellId == MysticEnchants::WindRager::SPELL_HURRICANE_STRIKE)
            MysticEnchants::WindRager::SpendCalm(player);

        Unit* target = GetExplTargetUnit();
        uint32 const offHand = MysticEnchants::WindRager::OffHandOf(spellId);
        if (offHand && target && target != player && target->IsAlive() && player->HasOffhandWeaponForAttack())
            player->CastSpell(target, offHand, true);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_wind_rager_strike::HandleCheckCast);
        BeforeHit += BeforeSpellHitFn(spell_custom_wind_rager_strike::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_wind_rager_strike::HandleAfterHit);
        AfterCast += SpellCastFn(spell_custom_wind_rager_strike::HandleAfterCast);
    }
};

// 227132 / 227134 - the off-hand strikes: a landed hit gives 1 Rising Winds (clause 3).
class spell_custom_wind_rager_off_hand : public SpellScript
{
    PrepareSpellScript(spell_custom_wind_rager_off_hand);

    bool _hit = false;

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetHitUnit();
        if (!_hit || !player || !target || target == player)
            return;

        _hit = false;
        MysticEnchants::WindRager::AddRisingWinds(player, MysticEnchants::WindRager::RISING_WINDS_PER_STRIKE_HIT);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_wind_rager_off_hand::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_wind_rager_off_hand::HandleAfterHit);
    }
};

// 1680 - Whirlwind, a second binding beside spell_warr_whirlwind_seismic. A non-triggered cast, hit or miss, gives 2
// Rising Winds (clause 3). Its off hand 44949 and Bladestorm's whirls are other spells, so they give nothing.
class spell_custom_wind_rager_whirlwind : public SpellScript
{
    PrepareSpellScript(spell_custom_wind_rager_whirlwind);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleAfterCast()
    {
        if (GetSpell()->IsTriggered())
            return;

        MysticEnchants::WindRager::AddRisingWinds(GetCaster()->ToPlayer(),
            MysticEnchants::WindRager::RISING_WINDS_PER_WHIRLWIND);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_custom_wind_rager_whirlwind::HandleAfterCast);
    }
};

void AddSC_custom_enchant_wind_rager()
{
    RegisterSpellScript(spell_custom_wind_rager_enchant);
    RegisterSpellScript(spell_custom_wind_rager_strike);
    RegisterSpellScript(spell_custom_wind_rager_off_hand);
    RegisterSpellScript(spell_custom_wind_rager_whirlwind);
}
