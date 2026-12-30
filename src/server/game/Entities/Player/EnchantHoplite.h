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

#ifndef AZEROTHCORE_ENCHANT_HOPLITE_H
#define AZEROTHCORE_ENCHANT_HOPLITE_H

// Custom: classless enchants W11, Hoplite (warrior with spear and shield)
// (.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_hoplite.py, the scripts
// src/server/scripts/Custom/custom_enchant_hoplite.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantHopliteTest.cpp).

#include "EnchantWornItems.h"

class Player;
struct ItemTemplate;

namespace MysticEnchants::Hoplite
{
    // apps/dbc-tools/lib/mystic_enchants_w11/hoplite.py
    enum Spells : uint32
    {
        SPELL_HOPLITE_AURA   = 228300,
        SPELL_THRUST         = 228301,  // taught; knowing it is what allows a shield beside a polearm (KeepsShield)
        SPELL_SHIELD_STRIKE  = 228302,  // taught
        SPELL_PHALANX_STANCE = 228303,  // the stance's aura
    };

    // The clauses, 1-based (IsClauseActive).
    enum Clauses : uint8
    {
        CLAUSE_PHALANX = 1,    // Phalanx Stance, Thrust and Shield Strike
    };

    // Pure: whether a polearm in the main hand and a shield in the off hand may be worn together. Only this pair: no
    // staff, fishing pole or other two-hander, and no weapon or held item beside the polearm. Titan's Grip and dual
    // wield change nothing.
    constexpr bool KeepsShield(bool knowsThrust, uint32 mainClass, uint32 mainSubClass, uint32 offClass,
        uint32 offSubClass)
    {
        return knowsThrust && WornItems::IsPolearm(mainClass, mainSubClass) &&
            WornItems::IsShield(offClass, offSubClass);
    }

    // The pair for the core's equip checks (FindEquipSlot, CanEquipItem twice, AutoUnequipOffhandIfNeed). They ask for
    // the taught spell, not for the enchant's aura: at login the items are loaded after the spells and before the
    // auras of the enchants. Player::IsTwoHandUsed stays as it is.
    //
    // The off hand item beside the worn main hand weapon.
    bool PairsOffhand(Player const* player, ItemTemplate const* offhand);

    // The main hand weapon beside the worn off hand item. False without one.
    bool PairsMainhand(Player const* player, ItemTemplate const* mainhand);

    // Hoplite is on: its abilities cost energy, so it is an energy user (Rogue::IsEnergyUser). Null is not.
    bool IsHoplite(Player const* player);
}

#endif
