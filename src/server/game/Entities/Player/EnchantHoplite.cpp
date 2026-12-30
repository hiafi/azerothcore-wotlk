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

// Custom: classless enchants W11, Hoplite: the hook functions called from other files (EnchantHoplite.h).

#include "EnchantHoplite.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Player.h"

namespace MysticEnchants::Hoplite
{
    static bool IsPair(Player const* player, ItemTemplate const* mainhand, ItemTemplate const* offhand)
    {
        return mainhand && offhand && KeepsShield(player->HasSpell(SPELL_THRUST), mainhand->Class, mainhand->SubClass,
            offhand->Class, offhand->SubClass);
    }

    static ItemTemplate const* WornIn(Player const* player, uint8 slot)
    {
        Item const* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        return item ? item->GetTemplate() : nullptr;
    }

    bool PairsOffhand(Player const* player, ItemTemplate const* offhand)
    {
        return IsPair(player, WornIn(player, EQUIPMENT_SLOT_MAINHAND), offhand);
    }

    bool PairsMainhand(Player const* player, ItemTemplate const* mainhand)
    {
        return IsPair(player, mainhand, WornIn(player, EQUIPMENT_SLOT_OFFHAND));
    }

    bool IsHoplite(Player const* player)
    {
        return player && player->HasAura(SPELL_HOPLITE_AURA);
    }
}
