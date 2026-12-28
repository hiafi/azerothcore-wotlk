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

// Custom: classless enchants W6, Knight of the Eclipse: the scripts (EnchantKnightOfTheEclipse.h). Every effect is
// gated by MysticEnchants::IsClauseActive.

#include "EnchantKnightOfTheEclipse.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"

// 227390 - Knight of the Eclipse, the slotted enchant. Its Knight stacks do not outlive it.
class spell_custom_knight_of_the_eclipse_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_knight_of_the_eclipse_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::KnightOfTheEclipse::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_knight_of_the_eclipse_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 227391 - Eclipse Strike: cast only while clause 1 is usable.
class spell_custom_knight_of_the_eclipse_strike : public SpellScript
{
    PrepareSpellScript(spell_custom_knight_of_the_eclipse_strike);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::KnightOfTheEclipse::CanCastStrike(GetCaster()) ? SPELL_CAST_OK :
            SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_knight_of_the_eclipse_strike::HandleCheckCast);
    }
};

// 227391 - Eclipse Strike, beside Sinister Strike's talent scripts: a landed hit on an enemy (AfterHit runs only for a
// unit the strike hit; a dodge or miss runs nothing) tries an Eclipse and gives the Knight of the Eclipse that is up.
// One target, once per cast. A triggered cast does nothing.
class spell_custom_knight_of_the_eclipse_hit : public SpellScript
{
    PrepareSpellScript(spell_custom_knight_of_the_eclipse_hit);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::KnightOfTheEclipse::SPELL_SOLAR_KNIGHT,
            MysticEnchants::KnightOfTheEclipse::SPELL_LUNAR_KNIGHT });
    }

    void HandleAfterHit()
    {
        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetHitUnit();
        if (_done || !player || !target || target == player || GetSpell()->IsTriggered())
            return;

        _done = true;
        MysticEnchants::KnightOfTheEclipse::OnStrikeHit(player);
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_knight_of_the_eclipse_hit::HandleAfterHit);
    }

    bool _done = false;
};

// 5176 Wrath, 2912 Starfire, 226601 Astral Flare (a Starfire twin): beside the stock and enchant scripts. A cast by
// the player (not triggered) spends every stack of its Knight at the cast (BeforeCast, so a cast-time Wrath spends it
// when it finishes, never when it starts) and its hit on the target deals the stored factor more. Starfire's cleave
// 200337 is another spell and gets nothing.
class spell_custom_knight_of_the_eclipse_payoff : public SpellScript
{
    PrepareSpellScript(spell_custom_knight_of_the_eclipse_payoff);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleBeforeCast()
    {
        if (GetSpell()->IsTriggered())
            return;

        _factor = MysticEnchants::KnightOfTheEclipse::SpendKnight(GetCaster()->ToPlayer(), GetSpellInfo()->Id);
    }

    void HandleHit()
    {
        if (_factor <= 1.0f || GetHitUnit() != GetExplTargetUnit())
            return;

        SetHitDamage(int32(float(GetHitDamage()) * _factor));
    }

    void Register() override
    {
        BeforeCast += SpellCastFn(spell_custom_knight_of_the_eclipse_payoff::HandleBeforeCast);
        OnHit += SpellHitFn(spell_custom_knight_of_the_eclipse_payoff::HandleHit);
    }

    float _factor = 1.0f;
};

void AddSC_custom_enchant_knight_of_the_eclipse()
{
    RegisterSpellScript(spell_custom_knight_of_the_eclipse_enchant);
    RegisterSpellScript(spell_custom_knight_of_the_eclipse_strike);
    RegisterSpellScript(spell_custom_knight_of_the_eclipse_hit);
    RegisterSpellScript(spell_custom_knight_of_the_eclipse_payoff);
}
