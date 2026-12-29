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

// Custom: classless enchants W7, "while in Bear Form or Dire Bear Form": the world side (EnchantBearGate.h).

#include "EnchantBearGate.h"
#include "Log.h"
#include "Player.h"
#include <vector>

namespace MysticEnchants::BearGate
{
    // Filled at startup by the enchants' AddSC_ functions, read only afterwards (the map threads never write).
    static std::vector<Listener>& Listeners()
    {
        static std::vector<Listener> listeners;
        return listeners;
    }

    bool InTankBear(Unit const* unit)
    {
        return unit && IsTankBear(unit->GetShapeshiftForm());
    }

    void Register(Listener const& listener)
    {
        if (!IsValid(listener))
        {
            LOG_ERROR("spells", "MysticEnchants::BearGate: the listener of aura {} is incomplete, skipped",
                listener.enchantAura);
            return;
        }

        Listeners().push_back(listener);
    }

    void Sync(Player* player, uint32 removedEnchantAura)
    {
        if (!player)
            return;

        for (Listener const& listener : Listeners())
        {
            bool const removed = listener.enchantAura == removedEnchantAura;
            if (!removed && !player->HasAura(listener.enchantAura))
                continue;

            if (!removed && InTankBear(player) && listener.isActive(player))
            {
                if (listener.formAura && !player->HasAura(listener.formAura))
                    player->AddAura(listener.formAura, player);

                continue;
            }

            if (listener.formAura)
                player->RemoveAurasDueToSpell(listener.formAura);

            if (listener.onClose)
                listener.onClose(player);
        }
    }
}
