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

// Custom: classless enchants W5, Locust Ranger: the scripts (EnchantLocustRanger.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantLocustRanger.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

// 227271 - Locust Shot: cast only while clause 1 is usable (the copies of the Steady Shot talents are recomputed at
// each cast). A landed hit (BeforeHit, before its damage can kill the target and take the sting with it) on a target
// with the caster's Serpent Sting cuts Chimera Shot's cooldown by 2 sec while clause 2 is usable.
class spell_custom_locust_shot : public SpellScript
{
    PrepareSpellScript(spell_custom_locust_shot);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::LocustRanger::SPELL_LOCUST_SHOT_TALENTS,
            MysticEnchants::LocustRanger::SPELL_CHIMERA_SHOT, MysticEnchants::LocustRanger::SPELL_SERPENT_STING });
    }

    SpellCastResult HandleCheckCast()
    {
        Unit* caster = GetCaster();
        if (!MysticEnchants::LocustRanger::LocustShotActive(caster))
            return SPELL_FAILED_SPELL_UNAVAILABLE;

        MysticEnchants::LocustRanger::RefreshCopies(caster);
        return SPELL_CAST_OK;
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        if (missInfo != SPELL_MISS_NONE)
            return;

        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        MysticEnchants::LocustRanger::OnLocustShotHit(player, GetHitUnit());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_locust_shot::HandleCheckCast);
        BeforeHit += BeforeSpellHitFn(spell_custom_locust_shot::HandleBeforeHit);
    }
};

// 227272 - clause 1's hidden aura: each spell modifier's amount is the player's own ranks of the copied Steady Shot
// talents (EnchantLocustRanger.h COPY_*), 0 without them. Recomputed at each Locust Shot cast (RefreshCopies).
class spell_custom_locust_shot_talents : public AuraScript
{
    PrepareAuraScript(spell_custom_locust_shot_talents);

    void CalculateAmount(AuraEffect const* aurEff, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = true;
        amount = MysticEnchants::LocustRanger::CopiedAmount(GetUnitOwner(), uint8(aurEff->GetEffIndex()));
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_custom_locust_shot_talents::CalculateAmount, EFFECT_ALL,
            SPELL_AURA_ANY);
    }
};

void AddSC_custom_enchant_locust_ranger()
{
    RegisterSpellScript(spell_custom_locust_shot);
    RegisterSpellScript(spell_custom_locust_shot_talents);
}
