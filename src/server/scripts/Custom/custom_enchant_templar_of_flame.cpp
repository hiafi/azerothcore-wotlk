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

// Custom: classless enchants W6, Templar of Flame: the scripts (EnchantTemplarOfFlame.h). Every effect is gated by
// MysticEnchants::IsClauseActive. The seal itself is the seventh paladin seal type (Paladin::SealType::Fervor):
// spell_pal_seal_aura, spell_pal_primed_aura, spell_pal_seal_unleash and spell_pal_judgement_dispatch run it.

#include "EnchantTemplarOfFlame.h"
#include "MysticEnchants.h"
#include "PaladinMechanics.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 227350 - Templar of Flame, the slotted enchant. Seal of Fervor and Primed: Fervor do not outlive it.
class spell_custom_templar_of_flame_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_templar_of_flame_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::TemplarOfFlame::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_templar_of_flame_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 227351 - Seal of Fervor: cast only while clause 1 is usable. spell_pal_seal_aura (the seal state, stacks and
// passive) is bound beside this one.
class spell_custom_templar_of_flame_seal : public SpellScript
{
    PrepareSpellScript(spell_custom_templar_of_flame_seal);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::TemplarOfFlame::CheckSealCast(GetCaster());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_templar_of_flame_seal::HandleCheckCast);
    }
};

// 227357 - Seal of Fervor's burn, cast by spell_pal_judgement_dispatch inside the unleash context with each Fervor
// unleash (and by the spread). A refreshed aura keeps its old amount, so an older burn of the same caster goes first;
// the new one is scaled like the unleash (stacks, Sanctified Seals) and by Deliverance's share.
class spell_custom_templar_of_flame_burn : public SpellScript
{
    PrepareSpellScript(spell_custom_templar_of_flame_burn);

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (missInfo == SPELL_MISS_NONE && caster && target)
            target->RemoveAurasDueToSpell(GetSpellInfo()->Id, caster->GetGUID());
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_templar_of_flame_burn::HandleBeforeHit);
    }
};

class spell_custom_templar_of_flame_burn_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_templar_of_flame_burn_aura);

    void CalculateAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& canBeRecalculated)
    {
        // A later recalculation has no unleash context, so the first (in-cast) one is final
        canBeRecalculated = false;

        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!player)
            return;

        if (Paladin::UnleashContext const* context = Paladin::GetUnleashContext(player))
            amount = int32(float(amount) * MysticEnchants::TemplarOfFlame::BurnMultiplier(
                Paladin::GetUnleashMultiplier(player, *context), context->aoe));
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_custom_templar_of_flame_burn_aura::CalculateAmount,
            EFFECT_0, SPELL_AURA_PERIODIC_DAMAGE);
    }
};

void AddSC_custom_enchant_templar_of_flame()
{
    RegisterSpellScript(spell_custom_templar_of_flame_enchant);
    RegisterSpellScript(spell_custom_templar_of_flame_seal);
    RegisterSpellAndAuraScriptPair(spell_custom_templar_of_flame_burn, spell_custom_templar_of_flame_burn_aura);
}
