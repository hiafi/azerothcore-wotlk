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

// Custom: classless enchants W7, the shared "you blocked" hook: the listeners (EnchantBlockHook.h).

#include "EnchantBlockHook.h"
#include "Log.h"
#include <algorithm>
#include <vector>

namespace MysticEnchants::BlockHook
{
    // Filled at startup by the enchants' AddSC_ functions, read only afterwards (the map threads never write).
    static std::vector<Listener>& Listeners()
    {
        static std::vector<Listener> listeners;
        return listeners;
    }

    void Register(Listener const& listener)
    {
        if (!IsValid(listener) || Find(listener.aura))
        {
            LOG_ERROR("spells", "MysticEnchants::BlockHook: the listener of aura {} is incomplete or registered twice, "
                "skipped", listener.aura);
            return;
        }

        Listeners().push_back(listener);
    }

    Listener const* Find(uint32 aura)
    {
        std::vector<Listener> const& listeners = Listeners();
        auto const itr = std::find_if(listeners.begin(), listeners.end(),
            [aura](Listener const& listener) { return listener.aura == aura; });
        return itr != listeners.end() ? &*itr : nullptr;
    }
}
