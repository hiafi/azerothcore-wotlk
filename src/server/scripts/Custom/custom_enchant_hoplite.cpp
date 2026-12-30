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

// Custom: classless enchants W11, Hoplite: the scripts (EnchantHoplite.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "Chat.h"
#include "EnchantHoplite.h"
#include "Player.h"
#include "PlayerScript.h"
#include "RogueMechanics.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 228300 - Hoplite, the slotted enchant. Its owner is an energy user (Rogue::IsEnergyUser asks for this aura), so haste
// on the energy is decided again when it goes on or off. Phalanx Stance does not outlive it.
class spell_custom_hoplite : public AuraScript
{
    PrepareAuraScript(spell_custom_hoplite);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Rogue::EnsureEnergyHaste(GetTarget()->ToPlayer());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::Hoplite::Clear(GetTarget());
        // Not while the player object goes away; the next login decides again.
        if (GetTarget()->IsInWorld())
            Rogue::EnsureEnergyHaste(GetTarget()->ToPlayer());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_hoplite::HandleApply, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_hoplite::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 228301 Thrust, 228302 Shield Strike: what the row cannot ask for, the second item and the enchant itself. The core
// has checked the row's stance and its own item before this.
class spell_custom_hoplite_ability : public SpellScript
{
    PrepareSpellScript(spell_custom_hoplite_ability);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    SpellCastResult HandleCheckCast()
    {
        using MysticEnchants::Hoplite::Refusal;

        Player* player = GetCaster()->ToPlayer();
        bool const thrust = GetSpellInfo()->Id == MysticEnchants::Hoplite::SPELL_THRUST;
        switch (MysticEnchants::Hoplite::CheckCast(player, GetSpellInfo()->Id))
        {
            case Refusal::None:
                return SPELL_CAST_OK;
            case Refusal::OwnItem:
                return SPELL_FAILED_EQUIPPED_ITEM_CLASS;    // the client names the row's item
            case Refusal::OtherItem:
                ChatHandler(player->GetSession()).SendNotification(thrust ? "You must have a shield equipped" :
                    "You must have a polearm equipped");
                return SPELL_FAILED_DONT_REPORT;
            case Refusal::Unavailable:
                break;
        }

        return SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_hoplite_ability::HandleCheckCast);
    }
};

// 228302 - Shield Strike: Bloodrage. The points are read at the cast, as the damage does, and are gone when a melee
// finisher has landed. A miss, dodge, parry or immune target keeps them and cuts nothing.
class spell_custom_hoplite_shield_strike : public SpellScript
{
    PrepareSpellScript(spell_custom_hoplite_shield_strike);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleCast()
    {
        _points = GetSpell()->IsTriggered() ? 0 : GetCaster()->ToPlayer()->GetComboPoints();
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _landed = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        if (_landed && GetHitUnit())
            MysticEnchants::Hoplite::OnShieldStrikeHit(GetCaster()->ToPlayer(), _points);
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_custom_hoplite_shield_strike::HandleCast);
        BeforeHit += BeforeSpellHitFn(spell_custom_hoplite_shield_strike::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_hoplite_shield_strike::HandleAfterHit);
    }

    uint8 _points = 0;
    bool _landed = false;
};

// No hook tells about a broken, repaired, disarmed or swapped item, so the state is compared on every update.
class custom_enchant_hoplite_player : public PlayerScript
{
public:
    custom_enchant_hoplite_player()
        : PlayerScript("custom_enchant_hoplite_player", { PLAYERHOOK_ON_AFTER_UPDATE })
    {
    }

    void OnPlayerAfterUpdate(Player* player, uint32 /*diff*/) override
    {
        MysticEnchants::Hoplite::Sync(player);
    }
};

void AddSC_custom_enchant_hoplite()
{
    RegisterSpellScript(spell_custom_hoplite);
    RegisterSpellScript(spell_custom_hoplite_ability);
    RegisterSpellScript(spell_custom_hoplite_shield_strike);
    new custom_enchant_hoplite_player();
}
