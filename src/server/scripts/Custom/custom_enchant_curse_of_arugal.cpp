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

// Custom: classless enchants W11, Curse of Arugal: the scripts (EnchantCurseOfArugal.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantCurseOfArugal.h"
#include "EnchantFormGate.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <optional>

// The clause of Worgen Form: the form is cast and its gate is open only while it is usable.
static bool IsFormClauseActive(Player const* player)
{
    return MysticEnchants::IsClauseActive(player, MysticEnchants::ENCHANT_CURSE_OF_ARUGAL,
        MysticEnchants::CurseOfArugal::CLAUSE_FORM);
}

// 228280 - Curse of Arugal, the slotted enchant: Goldrinn's Guile goes with it (an unslot, a build swap, the logout).
class spell_custom_curse_of_arugal_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_curse_of_arugal_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::CurseOfArugal::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_curse_of_arugal_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 8092 - Mind Blast, 34914 - Vampiric Touch: beside the stock and enchant scripts. Load runs in Spell::prepare, before
// the cost and the cast time are read from the buff's modifiers, so the three always agree: a cast that began without
// Goldrinn's Guile never spends one gained during it. OnCast comes after the last check, so a refused cast spends
// nothing, and before the hit, so a Guile gained by the hit itself stays.
class spell_custom_curse_of_arugal_guile : public SpellScript
{
    PrepareSpellScript(spell_custom_curse_of_arugal_guile);

    bool Load() override
    {
        Unit* caster = GetCaster();
        _guile = caster && MysticEnchants::CurseOfArugal::IsGuileCast(caster->IsPlayer(), GetSpell()->IsTriggered(),
            caster->HasAura(MysticEnchants::CurseOfArugal::SPELL_GOLDRINNS_GUILE));
        return true;
    }

    void HandleCast()
    {
        if (_guile)
            MysticEnchants::CurseOfArugal::Clear(GetCaster());
    }

    void HandleBeforeHit(SpellMissInfo /*missInfo*/)
    {
        if (GetSpellInfo()->Id == MysticEnchants::CurseOfArugal::SPELL_VAMPIRIC_TOUCH)
            MysticEnchants::CurseOfArugal::EnterLanding(GetCaster()->GetGUID(), _guile);
    }

    // Mind Blast's direct damage, after the damage bonuses and before the critical strike. Vampiric Touch has none.
    void HandleHit()
    {
        if (_guile && GetHitDamage() > 0)
            SetHitDamage(MysticEnchants::CurseOfArugal::GuileDamage(GetHitDamage(), true));
    }

    // Only for a unit the cast hit.
    void HandleAfterHit()
    {
        MysticEnchants::CurseOfArugal::LeaveLanding();
        if (_guile)
            MysticEnchants::CurseOfArugal::AwardGuilePoints(GetCaster()->ToPlayer(), GetHitUnit());
    }

    // A missed or immune hit has no AfterHit.
    void HandleAfterCast()
    {
        MysticEnchants::CurseOfArugal::LeaveLanding();
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_custom_curse_of_arugal_guile::HandleCast);
        BeforeHit += BeforeSpellHitFn(spell_custom_curse_of_arugal_guile::HandleBeforeHit);
        OnHit += SpellHitFn(spell_custom_curse_of_arugal_guile::HandleHit);
        AfterHit += SpellHitFn(spell_custom_curse_of_arugal_guile::HandleAfterHit);
        AfterCast += SpellCastFn(spell_custom_curse_of_arugal_guile::HandleAfterCast);
    }

    bool _guile = false;
};

// 34914 - Vampiric Touch, the damage over time: the ticks of a Goldrinn's Guile cast deal more until it ends or is cast
// again. A recast refreshes the same aura and calculates it anew, so it decides for all ticks left.
class spell_custom_curse_of_arugal_vampiric_touch : public AuraScript
{
    PrepareAuraScript(spell_custom_curse_of_arugal_vampiric_touch);

    void CalculateAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& /*canBeRecalculated*/)
    {
        std::optional<bool> const landing = MysticEnchants::CurseOfArugal::CurrentLanding().Of(
            GetCasterGUID());
        _empowered = MysticEnchants::CurseOfArugal::IsApplicationEmpowered(landing, _empowered);
        amount = MysticEnchants::CurseOfArugal::GuileDamage(amount, _empowered);
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_custom_curse_of_arugal_vampiric_touch::CalculateAmount,
            EFFECT_1, SPELL_AURA_PERIODIC_DAMAGE);
    }

    bool _empowered = false;
};

void AddSC_custom_enchant_curse_of_arugal()
{
    RegisterSpellScript(spell_custom_curse_of_arugal_enchant);
    RegisterSpellScript(spell_custom_curse_of_arugal_guile);
    RegisterSpellScript(spell_custom_curse_of_arugal_vampiric_touch);

    // The form's own listener comes first: FormGate::CanEnter reads its clause.
    MysticEnchants::FormGate::Register({ MysticEnchants::CurseOfArugal::SPELL_CURSE_OF_ARUGAL_AURA, &IsFormClauseActive,
        MysticEnchants::CurseOfArugal::SPELL_WORGEN_FORM, MysticEnchants::CurseOfArugal::SPELL_WORGEN_SPELLS });
    MysticEnchants::FormGate::Register({ MysticEnchants::CurseOfArugal::SPELL_CURSE_OF_ARUGAL_AURA,
        &MysticEnchants::CurseOfArugal::GivesShadowDamage, MysticEnchants::CurseOfArugal::SPELL_WORGEN_FORM,
        MysticEnchants::CurseOfArugal::SPELL_WORGEN_SHADOW });
}
