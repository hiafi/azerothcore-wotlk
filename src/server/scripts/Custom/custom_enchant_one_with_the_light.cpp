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

// Custom: classless enchants W6, One With The Light: the scripts (EnchantOneWithTheLight.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantOneWithTheLight.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 227450 - One With The Light, the slotted enchant. Its Empowered Light does not outlive it.
class spell_custom_one_with_the_light_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_one_with_the_light_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::OneWithTheLight::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_one_with_the_light_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 35395 Crusader Strike, 53385 Divine Storm: a binding beside the stock scripts. AfterHit runs once for each unit
// that was hit (a dodged or parried target never arrives); Divine Storm's EFFECT_0 and EFFECT_1 also hit the paladin,
// skipped. Each enemy gets its own Holy hit; the first of the cast gives the Empowered Light stack.
class spell_custom_one_with_the_light_strike : public SpellScript
{
    PrepareSpellScript(spell_custom_one_with_the_light_strike);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::OneWithTheLight::SPELL_HOLY_HIT,
            MysticEnchants::OneWithTheLight::SPELL_EMPOWERED_LIGHT });
    }

    void HandleAfterHit()
    {
        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetHitUnit();
        if (!player || !target || target == player ||
            !MysticEnchants::OneWithTheLight::IsStrike(MysticEnchants::OriginalOf(GetSpellInfo()->Id)))
            return;

        bool const first = !_landed;
        _landed = true;
        MysticEnchants::OneWithTheLight::OnStrikeHit(player, GetSpell(), target, first);
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_one_with_the_light_strike::HandleAfterHit);
    }

private:
    bool _landed = false;
};

// 14914 - Holy Fire, a binding beside the stock spell_pri_holy_word_engine. Load runs at the cast's start (in
// Spell::prepare, before the cast time is taken): it notes the stacks and Kindled Faith then. OnCast runs after the
// cast passed its last check, so a Holy Fire that fails at the end of its cast keeps the stacks; one Kindled Faith
// made instant from the start keeps them too, and one the stacks shortened spends them even if Kindled Faith procs
// during the cast (W6 review finding 2).
class spell_custom_one_with_the_light_holy_fire : public SpellScript
{
    PrepareSpellScript(spell_custom_one_with_the_light_holy_fire);

    bool Load() override
    {
        Unit* caster = GetCaster();
        if (!caster->IsPlayer())
            return false;

        Aura const* stacks = caster->GetAura(MysticEnchants::OneWithTheLight::SPELL_EMPOWERED_LIGHT);
        _stacksAtStart = stacks ? stacks->GetStackAmount() : 0;
        _kindledFaithAtStart = caster->HasAura(MysticEnchants::OneWithTheLight::SPELL_KINDLED_FAITH_BUFF);
        return true;
    }

    void HandleCast()
    {
        MysticEnchants::OneWithTheLight::OnHolyFireCast(GetCaster()->ToPlayer(), GetSpellInfo()->Id,
            GetSpell()->IsTriggered(), _stacksAtStart, _kindledFaithAtStart);
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_custom_one_with_the_light_holy_fire::HandleCast);
    }

    uint8 _stacksAtStart = 0;
    bool _kindledFaithAtStart = false;
};

void AddSC_custom_enchant_one_with_the_light()
{
    RegisterSpellScript(spell_custom_one_with_the_light_enchant);
    RegisterSpellScript(spell_custom_one_with_the_light_strike);
    RegisterSpellScript(spell_custom_one_with_the_light_holy_fire);
}
