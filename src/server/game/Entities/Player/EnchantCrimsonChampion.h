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

#ifndef AZEROTHCORE_ENCHANT_CRIMSON_CHAMPION_H
#define AZEROTHCORE_ENCHANT_CRIMSON_CHAMPION_H

// Custom: classless enchants W7, Crimson Champion (Protection Warrior or Protection Paladin x Power Word: Shield)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_crimson_champion.py, the scripts
// src/server/scripts/Custom/custom_enchant_crimson_champion.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantCrimsonChampionTest.cpp).

#include "Define.h"

class Player;
class Unit;

namespace MysticEnchants::BlockHook
{
    struct Blocked;
}

namespace MysticEnchants::CrimsonChampion
{
    // apps/dbc-tools/lib/mystic_enchants_w7/crimson_champion.py
    enum Spells : uint32
    {
        SPELL_CRIMSON_CHAMPION_AURA = 227720,
        SPELL_BLOCK_DAMAGE          = 227721,
        SPELL_CHARGE                = 227722,
        SPELL_CRIMSON_BURST         = 227723,

        // The spenders. Single rank each: no other id of either can be known.
        SPELL_SHIELD_SLAM               = 23922,
        SPELL_SHIELD_OF_RIGHTEOUSNESS   = 53600,
    };

    // Clause numbers, 1-based (IsClauseActive refuses 0)
    enum Clauses : uint8
    {
        CLAUSE_BLOCK            = 1,    // the damage to the attacker and the charge
        CLAUSE_CRIMSON_BURST    = 2,
    };

    constexpr uint8 CHARGES = 3;    // the most the player holds, and what a spender takes

    // Pure: the spells that spend the charges for Crimson Burst.
    constexpr bool IsBurstSpender(uint32 originalSpellId)
    {
        return originalSpellId == SPELL_SHIELD_SLAM || originalSpellId == SPELL_SHIELD_OF_RIGHTEOUSNESS;
    }

    // Pure: a spender needs every charge.
    constexpr bool CanSpend(uint8 charges)
    {
        return charges >= CHARGES;
    }

    // The BlockHook listener (registered for the enchant aura by AddSC_custom_enchant_crimson_champion).
    bool IsBlockClauseActive(Player const* player);
    void OnBlock(BlockHook::Blocked const& blocked);

    // Takes the charges if the player has all of them. False, and nothing taken, with fewer. The caller checks its own
    // clause first: every spender, a later amplifier's included, goes through here, so the first cast gets them.
    bool TrySpendCharges(Player* player);

    // Crimson Burst's own cost: a cast of `originalSpellId` by the player. True when it spent the charges.
    bool OnSpenderCast(Player* player, uint32 originalSpellId, bool triggered);

    void Clear(Unit* unit);
}

#endif
