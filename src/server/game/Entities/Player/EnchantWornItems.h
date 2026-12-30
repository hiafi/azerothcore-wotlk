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

#ifndef AZEROTHCORE_ENCHANT_WORN_ITEMS_H
#define AZEROTHCORE_ENCHANT_WORN_ITEMS_H

// Custom: classless enchants W11, what the enchants' clauses need from the worn items (MysticEnchants.h, the
// requirement kinds OffhandWeapon, Shield, Polearm and ClothChest).
//
// Every function reads the items now: a clause follows an item that goes on, comes off, breaks, is repaired or is
// disarmed at the next IsClauseActive, and at login the items are loaded before any enchant aura goes on. No core hook
// tells about all of these, so what must act on a change compares Worn() on the player's update
// (custom_mystic_enchants.cpp sends the clause masks that way).

#include "Define.h"
#include "ItemTemplate.h"

class Player;

namespace MysticEnchants::WornItems
{
    enum WornMask : uint8
    {
        WORN_OFFHAND_WEAPON = 0x1,
        WORN_SHIELD         = 0x2,
        WORN_POLEARM        = 0x4,
        WORN_CLOTH_CHEST    = 0x8,
    };

    // Pure.
    constexpr bool IsPolearm(uint32 itemClass, uint32 subClass)
    {
        return itemClass == ITEM_CLASS_WEAPON && subClass == ITEM_SUBCLASS_WEAPON_POLEARM;
    }

    // Cloth armor in any slot; every cloak is cloth too.
    constexpr bool IsCloth(uint32 itemClass, uint32 subClass)
    {
        return itemClass == ITEM_CLASS_ARMOR && subClass == ITEM_SUBCLASS_ARMOR_CLOTH;
    }

    // A held book or orb is not one.
    constexpr bool IsShield(uint32 itemClass, uint32 subClass)
    {
        return itemClass == ITEM_CLASS_ARMOR && subClass == ITEM_SUBCLASS_ARMOR_SHIELD;
    }

    // A polearm in the main hand, one- or two-handed: not broken, not disarmed, no feral form.
    bool HasPolearm(Player const* player);

    // A cloth chest piece (a robe too), not broken.
    bool HasClothChest(Player const* player);

    // A shield in the off hand, not broken or disarmed.
    bool HasShield(Player const* player);

    // Which of the four the player meets now (WornMask).
    uint8 Worn(Player const* player);
}

#endif
