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

// Custom: classless enchants W11, a form an enchant teaches and what is on only in it (EnchantFormGate.h).

#include "EnchantFormGate.h"
#include "Log.h"
#include "Player.h"
#include <algorithm>
#include <vector>

namespace MysticEnchants::FormGate
{
    // Filled at startup by the enchants' AddSC_ functions, read only afterwards (the map threads never write).
    static std::vector<Listener>& Listeners()
    {
        static std::vector<Listener> listeners;
        return listeners;
    }

    bool InForm(Unit const* unit, uint32 formSpell)
    {
        return unit && formSpell && unit->HasAura(formSpell);
    }

    void Register(Listener const& listener)
    {
        if (!IsValid(listener))
        {
            LOG_ERROR("spells", "MysticEnchants::FormGate: the listener of aura {} is incomplete, skipped",
                listener.enchantAura);
            return;
        }

        Listeners().push_back(listener);
    }

    bool CanEnter(Player const* player, uint32 formSpell)
    {
        std::vector<Listener> const& listeners = Listeners();
        auto const itr = std::find_if(listeners.begin(), listeners.end(),
            [formSpell](Listener const& listener) { return listener.formSpell == formSpell; });
        return player && itr != listeners.end() && itr->isActive(player);
    }

    void Sync(Player* player, uint32 removedEnchantAura)
    {
        if (!player)
            return;

        for (Listener const& listener : Listeners())
        {
            bool const removed = listener.enchantAura == removedEnchantAura;
            bool const enchantOn = !removed && player->HasAura(listener.enchantAura);
            if (IsOpen(enchantOn, InForm(player, listener.formSpell), enchantOn && listener.isActive(player)))
            {
                if (listener.formAura && !player->HasAura(listener.formAura))
                    player->AddAura(listener.formAura, player);

                continue;
            }

            // Another enchant's player, with nothing left over.
            if (!removed && !enchantOn && !(listener.formAura && player->HasAura(listener.formAura)))
                continue;

            if (listener.formAura)
                player->RemoveAurasDueToSpell(listener.formAura);

            if (listener.onClose)
                listener.onClose(player);

            // The taught form spell goes next, and its aura with it; here the player still counts as a druid, so the
            // shift out ends as every other does.
            if (removed)
                player->RemoveAurasDueToSpell(listener.formSpell);
        }
    }

    void EndLostForms(Player* player)
    {
        if (!player)
            return;

        // The form's aura calls Sync as it goes, which closes the gate.
        for (Listener const& listener : Listeners())
            if (LosesForm(player->HasAura(listener.enchantAura), InForm(player, listener.formSpell),
                CanEnter(player, listener.formSpell)))
                player->RemoveAurasDueToSpell(listener.formSpell);
    }

    bool InAnyForm(Player const* player)
    {
        std::vector<Listener> const& listeners = Listeners();
        return std::any_of(listeners.begin(), listeners.end(),
            [player](Listener const& listener) { return InForm(player, listener.formSpell); });
    }

    void DropUnknownForms(Player* player)
    {
        for (Listener const& listener : Listeners())
            if (InForm(player, listener.formSpell) && !player->HasSpell(listener.formSpell))
                player->RemoveAurasDueToSpell(listener.formSpell);
    }
}
