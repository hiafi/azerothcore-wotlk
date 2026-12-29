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

#ifndef AZEROTHCORE_ENCHANT_DISCIPLE_OF_THE_TIDES_H
#define AZEROTHCORE_ENCHANT_DISCIPLE_OF_THE_TIDES_H

// Custom: classless enchants W9, Disciple of the Tides (Restoration Shaman)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_disciple_of_the_tides.py, the scripts
// src/server/scripts/Custom/custom_enchant_disciple_of_the_tides.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantDiscipleOfTheTidesTest.cpp).

#include "Define.h"
#include <algorithm>

class Player;
class Unit;

namespace MysticEnchants::DiscipleOfTheTides
{
    // apps/dbc-tools/lib/mystic_enchants_w9/disciple_of_the_tides.py
    enum Spells : uint32
    {
        SPELL_DISCIPLE_OF_THE_TIDES_AURA = 227940,  // the slotted enchant; its proc row sees Tidal Shield's heal
        SPELL_BLESSED_WAVES              = 227941,  // taught: the channel
        SPELL_BLESSED_WAVES_BOLT         = 227942,  // one bolt, with its jumps
        SPELL_TIDAL_SHIELD               = 227943,  // taught: counts as Lesser Healing Wave
        SPELL_TIDAL_SHIELD_ABSORB        = 227944,  // the absorb it leaves
        SPELL_TIDAL_SWELL                = 227945,  // the stacks Tidal Shield needs
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_BLESSED_WAVES = 1,
        CLAUSE_TIDAL_SHIELD  = 2,
    };

    // ---- pure rules ----

    // The absorb a heal leaves: `pct` of the whole heal, or `overhealPct` of it when none of it landed.
    constexpr int32 ShieldAmount(uint32 heal, uint32 effectiveHeal, int32 pct, int32 overhealPct)
    {
        return int32(uint64(heal) * uint32(std::max(effectiveHeal ? pct : overhealPct, 0)) / 100);
    }

    // A second Tidal Shield keeps the larger absorb: what is left of the old one, or the new one.
    constexpr int32 KeptShield(int32 fresh, int32 running)
    {
        return std::max(fresh, running);
    }

    // ---- hooks (EnchantDiscipleOfTheTides.cpp) ----

    // One tick of Blessed Waves: the bolt on `ally`, then a stack of Tidal Swell if it was cast.
    void SendWave(Player* player, Unit* ally);
    void SpendTidalSwell(Player* player);
    // Puts the absorb of a Tidal Shield heal on `ally`; the larger of the old and the new stays, for the full time.
    void Shield(Player* player, Unit* ally, int32 amount);
    // The enchant is gone: the stacks go, and the player's own shield.
    void Clear(Unit* unit);
}

#endif
