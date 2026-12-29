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

// Custom: classless enchants W7, Stormhammer: the scripts (EnchantStormhammer.h). Every effect is gated by
// MysticEnchants::IsClauseActive. The shared cooldown is MysticEnchants::Stormhammer::OnCooldownStarted
// (Player::ApplyCustomCooldownRules).

#include "EnchantStormhammer.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

// 227700 - Stormhammer, the slotted enchant. Charged Air does not outlive it.
class spell_custom_stormhammer_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_stormhammer_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::Stormhammer::SPELL_CHARGED_AIR);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_stormhammer_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 6343 - Thunder Clap (beside spell_warr_thunder_clap): a cast that damages an enemy opens the window. Thunderstruck's
// echo 200065 is another spell and never does.
class spell_custom_stormhammer_thunder_clap : public SpellScript
{
    PrepareSpellScript(spell_custom_stormhammer_thunder_clap);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::Stormhammer::SPELL_CHARGED_AIR });
    }

    void HandleAfterHit()
    {
        if (!MysticEnchants::Stormhammer::OpensWindow(GetHitDamage(), _opened))
            return;

        _opened = true;
        MysticEnchants::Stormhammer::OpenWindow(GetCaster());
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_stormhammer_thunder_clap::HandleAfterHit);
    }

    bool _opened = false;
};

// 227702 - Stormhammer (counts as Concussion Blow). Cast only while clause 2 is usable.
class spell_custom_stormhammer : public SpellScript
{
    PrepareSpellScript(spell_custom_stormhammer);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::Stormhammer::IsHammerActive(GetCaster()) ? SPELL_CAST_OK :
            SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_stormhammer::HandleCheckCast);
    }
};

void AddSC_custom_enchant_stormhammer()
{
    RegisterSpellScript(spell_custom_stormhammer_enchant);
    RegisterSpellScript(spell_custom_stormhammer_thunder_clap);
    RegisterSpellScript(spell_custom_stormhammer);
}
