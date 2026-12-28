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

// Custom: classless enchants W5, Beast and Blade: the scripts (EnchantBeastAndBlade.h). Every effect is gated by
// MysticEnchants::IsClauseActive. The pet side (energy, Double Team) is a MysticEnchants::PetSpecials listener.

#include "EnchantBeastAndBlade.h"
#include "Player.h"
#include "PlayerScript.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

// 227290 - the enchant aura: going off (unslot, logout, or for any reason) takes Plan of Attack and Double Team off the
// player and the player's Blade Beast off its pet. Never saved, so a dismissed pet's stacks are gone already.
class spell_custom_beast_and_blade_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_beast_and_blade_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::BeastAndBlade::OnEnchantRemoved(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_beast_and_blade_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// Builders, finishers and Ambush: every spell a player presses. The body stops at one aura lookup for a player
// without the enchant.
class custom_enchant_beast_and_blade_cast : public PlayerScript
{
public:
    custom_enchant_beast_and_blade_cast()
        : PlayerScript("custom_enchant_beast_and_blade_cast", { PLAYERHOOK_ON_SPELL_CAST })
    {
    }

    void OnPlayerSpellCast(Player* player, Spell* spell, bool /*skipCheck*/) override
    {
        MysticEnchants::BeastAndBlade::OnPlayerCast(player, spell);
    }
};

void AddSC_custom_enchant_beast_and_blade()
{
    RegisterSpellScript(spell_custom_beast_and_blade_enchant);
    new custom_enchant_beast_and_blade_cast();
    MysticEnchants::BeastAndBlade::RegisterPetListener();
}
