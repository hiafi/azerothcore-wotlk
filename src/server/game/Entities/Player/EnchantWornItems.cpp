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

// Custom: classless enchants W11, what the enchants' clauses need from the worn items (EnchantWornItems.h).

#include "EnchantWornItems.h"
#include "Item.h"
#include "Player.h"

namespace MysticEnchants::WornItems
{
    bool HasPolearm(Player const* player)
    {
        Item const* weapon = player ? player->GetWeaponForAttack(BASE_ATTACK, true) : nullptr;
        return weapon && IsPolearm(weapon->GetTemplate()->Class, weapon->GetTemplate()->SubClass);
    }

    bool HasClothChest(Player const* player)
    {
        Item const* chest = player ? player->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_CHEST) : nullptr;
        return chest && !chest->IsBroken() && IsCloth(chest->GetTemplate()->Class, chest->GetTemplate()->SubClass);
    }

    // Player::GetShield accepts any armor in the off hand, so the subclass is checked here.
    bool HasShield(Player const* player)
    {
        Item const* shield = player ? player->GetShield(true) : nullptr;
        return shield && IsShield(shield->GetTemplate()->Class, shield->GetTemplate()->SubClass);
    }

    uint8 Worn(Player const* player)
    {
        uint8 worn = 0;
        if (player && player->haveOffhandWeapon())
            worn |= WORN_OFFHAND_WEAPON;

        if (HasShield(player))
            worn |= WORN_SHIELD;

        if (HasPolearm(player))
            worn |= WORN_POLEARM;

        if (HasClothChest(player))
            worn |= WORN_CLOTH_CHEST;

        return worn;
    }
}
