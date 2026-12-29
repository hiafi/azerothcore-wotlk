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

// Custom: classless enchants W7, Carnage Incarnate: the world side (EnchantCarnageIncarnate.h).

#include "EnchantCarnageIncarnate.h"
#include "EnchantBearGate.h"
#include "EnchantSelfHeal.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuras.h"

namespace MysticEnchants::CarnageIncarnate
{
    bool IsActiveInForm(Unit const* unit, uint8 clause)
    {
        return BearGate::InTankBear(unit) && IsClauseActive(unit, ENCHANT_CARNAGE_INCARNATE, clause);
    }

    void Empower(Player* player)
    {
        player->CastSpell(player, SPELL_EMPOWERED_SWIPE, TRIGGERED_FULL_MASK);
    }

    void OnEmpoweredSwipe(Player* player, uint32 hits)
    {
        if (!hits || !player->IsAlive())
            return;

        Aura* blood = player->GetAura(SPELL_BLOOD, player->GetGUID());
        BloodGain const gain = GainBlood(blood ? blood->GetStackAmount() : 0, hits);
        if (gain.becomes)
        {
            player->RemoveAurasDueToSpell(SPELL_BLOOD);
            player->CastSpell(player, SPELL_CARNAGE_INCARNATE, TRIGGERED_FULL_MASK);
            return;
        }

        if (!blood)
        {
            player->CastSpell(player, SPELL_BLOOD, TRIGGERED_FULL_MASK);
            blood = player->GetAura(SPELL_BLOOD, player->GetGUID());
            if (!blood || blood->GetStackAmount() >= gain.stacks)
                return;
        }

        blood->ModStackAmount(int32(gain.stacks) - int32(blood->GetStackAmount()));
    }

    void OnTick(Player* player, int32 healPct)
    {
        SelfHeal::HealFromMaxHealth(player, SPELL_CARNAGE_HEAL, healPct);
        player->CastSpell(player, SPELL_CARNAGE_PULSE, TRIGGERED_FULL_MASK);
    }

    void OnGateClosed(Player* player)
    {
        // The enchant itself is gone (unslotted, a build swap, the logout).
        if (!player->HasAura(SPELL_CARNAGE_INCARNATE_AURA))
        {
            for (uint32 spell : { SPELL_EMPOWERED_SWIPE, SPELL_BLOOD, SPELL_CARNAGE_INCARNATE })
                player->RemoveAurasDueToSpell(spell);

            return;
        }

        if (!player->HasAura(SPELL_EMPOWERED_SWIPE) && !player->HasAura(SPELL_CARNAGE_INCARNATE))
            return;

        // Bear Form to Dire Bear Form closes the gate and opens it again within one cast, so look at the next update.
        // The event dies with the player.
        player->m_Events.AddEventAtOffset([player]()
        {
            if (BearGate::InTankBear(player))
                return;

            player->RemoveAurasDueToSpell(SPELL_EMPOWERED_SWIPE);
            player->RemoveAurasDueToSpell(SPELL_CARNAGE_INCARNATE);
        }, 1ms);
    }
}
