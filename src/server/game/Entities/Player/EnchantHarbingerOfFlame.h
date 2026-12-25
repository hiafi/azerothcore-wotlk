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

#ifndef AZEROTHCORE_ENCHANT_HARBINGER_OF_FLAME_H
#define AZEROTHCORE_ENCHANT_HARBINGER_OF_FLAME_H

// Custom: classless enchants W1, Harbinger of Flame
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 5). The spells are
// apps/dbc-tools/source/world/mystic_enchants_harbinger_of_flame.py, the scripts
// src/server/scripts/Custom/custom_enchant_harbinger_of_flame.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantHarbingerOfFlameTest.cpp).
//
// Any damaging spell or ability, melee and ranged attacks included, has a chance to ignite the target, once per
// 4 sec per target and caster. The proc is a family-0 spell_proc row on the enchant aura (no periodic ticks, no
// triggered spells); the script checks the clause, the enchant's own spells and the target's mark.

#include "Define.h"

namespace MysticEnchants::HarbingerOfFlame
{
    // apps/dbc-tools/lib/mystic_enchants_w1/harbinger_of_flame.py
    enum Spells : uint32
    {
        SPELL_HARBINGER_OF_FLAME_AURA   = 226580,   // also the proc aura
        SPELL_HARBINGER_IGNITE          = 226581,   // the Fire hit and DoT
        SPELL_HARBINGER_KINDLE          = 226582,   // the visible buff: more Fire damage
        SPELL_HARBINGER_MARK            = 226583,   // hidden, on the target, per caster: the 4 sec limit
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_IGNITE = 1,
    };

    // ---- pure rules ----

    // A spell of this enchant: it never sets off another ignite.
    constexpr bool IsOwnSpell(uint32 spellId)
    {
        return spellId >= SPELL_HARBINGER_OF_FLAME_AURA && spellId <= SPELL_HARBINGER_MARK;
    }

    // Whether a hit may ignite: not the enchant's own fire, and the target holds no mark from this caster.
    constexpr bool CanIgnite(uint32 spellId, bool targetMarked)
    {
        return !IsOwnSpell(spellId) && !targetMarked;
    }
}

#endif
