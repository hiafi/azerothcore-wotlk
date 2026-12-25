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

// Custom: classless enchants P1, Pure Shadow and its three amplifiers: the player side (EnchantPureShadow.h).

#include "EnchantPureShadow.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuras.h"
#include "SpellHistory.h"
#include <array>
#include <utility>

namespace MysticEnchants::PureShadow
{
    // The amplifiers with a buff of their own: the enchant and the buff.
    static constexpr std::array<std::pair<uint32, uint32>, 2> AMPLIFIERS =
    { {
        { ENCHANT_DEEPENING_SHADOW, SPELL_DEEPENING_SHADOW_STACKS },
        { ENCHANT_PIERCING_SHADOW, SPELL_PIERCING_SHADOW_STACKS },
    } };

    void AddStack(Player* player)
    {
        if (!IsClauseActive(player, ENCHANT_PURE_SHADOW, CLAUSE))
            return;

        player->CastSpell(player, SPELL_PURE_SHADOW_STACKS, true);
        SyncAmplifiers(player);
    }

    void SyncAmplifiers(Player* player)
    {
        Aura const* stacks = player->GetAura(SPELL_PURE_SHADOW_STACKS);
        for (auto const& [enchant, buff] : AMPLIFIERS)
        {
            if (!stacks || !IsClauseActive(player, enchant, CLAUSE))
            {
                player->RemoveAurasDueToSpell(buff);
                continue;
            }

            Aura* aura = player->GetAura(buff);
            if (!aura)
                aura = player->AddAura(buff, player);

            if (!aura)
                continue;

            // The amounts follow the stack count (AuraEffect::CalculateAmount).
            aura->SetStackAmount(stacks->GetStackAmount());
            aura->SetDuration(stacks->GetDuration());
        }
    }

    void RemoveAmplifierStacks(Player* player)
    {
        for (auto const& [enchant, buff] : AMPLIFIERS)
            player->RemoveAurasDueToSpell(buff);
    }

    void OnShadowfury(Player* player, float x, float y, float z)
    {
        if (!CanSpend(player->GetAuraCount(SPELL_PURE_SHADOW_STACKS)) ||
            !IsClauseActive(player, ENCHANT_PURE_SHADOW, CLAUSE))
            return;

        // The stacks go after the burst, so the amplifiers raise it too. It is instant: its damage and crit are rolled
        // inside this call.
        player->CastSpell(x, y, z, SPELL_SHADOW_CRASH, true);
        player->RemoveAurasDueToSpell(SPELL_PURE_SHADOW_STACKS);
    }

    void OnShadowburnDamage(Player* player)
    {
        if (IsClauseActive(player, ENCHANT_QUICKENED_FURY, CLAUSE))
            player->GetSpellHistory()->ModifyCooldown(SPELL_SHADOWFURY, -SHADOWFURY_REDUCTION_MS);
    }
}
