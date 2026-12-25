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

#ifndef AZEROTHCORE_ENCHANT_WARDEN_H
#define AZEROTHCORE_ENCHANT_WARDEN_H

// Custom: classless enchants W1, Warden of Demonreach
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 4, Warden of Demonreach). The spells are
// apps/dbc-tools/source/world/mystic_enchants_warden.py, the scripts
// src/server/scripts/Custom/custom_enchant_warden.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantWardenTest.cpp).
//
// Arctis and Fuego are new spells of family 0 that count as no other spell. Casting one grants the empower buff of
// the other; that buff's spell modifiers (damage, crit, cost) sit on a mage class bit nothing holds, and the
// WardenEmpowerScope global script makes each buff's modifiers match its own bolt alone. The DoT's share of the
// damage bonus is added by the bolt's script, since the damage modifier reaches direct damage only.

#include "Define.h"
#include <algorithm>
#include <limits>

class Unit;

namespace MysticEnchants::Warden
{
    // apps/dbc-tools/lib/mystic_enchants_w1/warden.py
    enum Spells : uint32
    {
        SPELL_WARDEN_AURA       = 226440,
        SPELL_ARCTIS            = 226441,   // taught: the Frost bolt
        SPELL_FUEGO             = 226442,   // taught: the Fire bolt
        SPELL_EMPOWERED_ARCTIS  = 226443,   // granted by Fuego, raises Arctis; EFFECT_0: the damage percent
        SPELL_EMPOWERED_FUEGO   = 226444,   // granted by Arctis, raises Fuego; EFFECT_0: the damage percent
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_BOLTS            = 1,    // teaches Arctis and Fuego, each empowers the other
        // While this clause is active, Heating Up and Hot Streak cannot be gained (EnchantHotStreak.h GainBlocked).
        CLAUSE_NO_HOT_STREAK    = 2,
    };

    // ---- pure rules ----

    // The empower buff that raises `bolt` (Arctis or Fuego); 0 for any other spell.
    constexpr uint32 EmpowerOf(uint32 bolt)
    {
        switch (bolt)
        {
            case SPELL_ARCTIS:  return SPELL_EMPOWERED_ARCTIS;
            case SPELL_FUEGO:   return SPELL_EMPOWERED_FUEGO;
            default:            return 0;
        }
    }

    // The empower buff a cast of `bolt` grants: the other bolt's. 0 for any other spell.
    constexpr uint32 EmpowerGrantedBy(uint32 bolt)
    {
        switch (bolt)
        {
            case SPELL_ARCTIS:  return SPELL_EMPOWERED_FUEGO;
            case SPELL_FUEGO:   return SPELL_EMPOWERED_ARCTIS;
            default:            return 0;
        }
    }

    // Whether the spell modifier of the aura `modAura` must reach `spell`: an empower buff reaches its own bolt.
    constexpr bool EmpowerReaches(uint32 modAura, uint32 spell)
    {
        return modAura != 0 && EmpowerOf(spell) == modAura;
    }

    // A DoT amount raised by `pct` percent (a negative percent counts as 0), at most the largest int32.
    constexpr int32 RaisedDot(int32 amount, int32 pct)
    {
        if (amount <= 0 || pct <= 0)
            return amount;
        int64 const raised = int64(amount) * (100 + int64(pct)) / 100;
        return int32(std::min<int64>(raised, std::numeric_limits<int32>::max()));
    }

    // ---- the world side (EnchantWarden.cpp) ----

    // Removes Heating Up and Hot Streak from `player` if the Hot Streak clause is active (the enchant came on).
    void StripHotStreak(Unit* player);

    // Removes both empower buffs (the enchant went off).
    void RemoveEmpowers(Unit* player);
}

#endif
