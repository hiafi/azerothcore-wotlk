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

#ifndef AZEROTHCORE_ENCHANT_ORACLE_OF_THE_ECLIPSE_H
#define AZEROTHCORE_ENCHANT_ORACLE_OF_THE_ECLIPSE_H

// Custom: classless enchants W9, Oracle of the Eclipse (Holy Paladin x Restoration Shaman)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_oracle_of_the_eclipse.py, the scripts
// src/server/scripts/Custom/custom_enchant_oracle_of_the_eclipse.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantOracleOfTheEclipseTest.cpp).

//
// Holy Light opens Lunar Oracle (Tidal Waves charges) and Healing Wave opens Solar Oracle (Light's Grace). The rules are
// MysticEnchants::Eclipse's (one side at a time, each once per 30 s) with limits and auras of their own, so these sides
// and a druid's Eclipse never block each other, and no Balance talent is needed.

#include "Define.h"
#include "EnchantEclipse.h"
#include <optional>

class Player;
class Unit;

namespace MysticEnchants::OracleOfTheEclipse
{
    // apps/dbc-tools/lib/mystic_enchants_w9/oracle_of_the_eclipse.py
    enum Spells : uint32
    {
        SPELL_ORACLE_OF_THE_ECLIPSE_AURA = 227920,
        SPELL_LUNAR_ORACLE               = 227921,  // opened by Holy Light
        SPELL_SOLAR_ORACLE               = 227922,  // opened by Healing Wave
        SPELL_HOLY_LIGHT                 = 635,
        SPELL_HEALING_WAVE               = 331,
    };

    // Clauses (1-based, the order of ENCHANTS in oracle_of_the_eclipse.py).
    constexpr uint8 CLAUSE_ORACLE = 1;      // both sides (needs Holy Light and Healing Wave)

    constexpr uint8 TIDAL_WAVES_CHARGES = 3;    // [start] Lunar Oracle

    // ---- pure rules ----

    // The side a cast of `originalId` (OriginalOf of the cast) opens: Holy Light Lunar, Healing Wave Solar, any other
    // spell none.
    constexpr std::optional<Eclipse::Side> SideOf(uint32 originalId)
    {
        switch (originalId)
        {
            case SPELL_HOLY_LIGHT:
                return Eclipse::Side::Lunar;
            case SPELL_HEALING_WAVE:
                return Eclipse::Side::Solar;
            default:
                return std::nullopt;
        }
    }

    // Not "SpellOf": Eclipse::SpellOf is found through the argument too, and the call would be ambiguous.
    constexpr uint32 SideSpell(Eclipse::Side side)
    {
        return side == Eclipse::Side::Solar ? SPELL_SOLAR_ORACLE : SPELL_LUNAR_ORACLE;
    }

    // ---- the world side (EnchantOracleOfTheEclipse.cpp) ----

    // A finished, not triggered cast of `spellId`: opens its side when the clause is active and the rules allow it, and
    // gives what the side gives. Returns whether a side was opened.
    bool TryEnter(Player* player, uint32 spellId);

    // The enchant aura's removal: the open side goes, and what it gave with it. The 30 s limits stay, so slotting the
    // enchant again does not reset them.
    void Clear(Unit* unit);
}

#endif
