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

#ifndef AZEROTHCORE_ENCHANT_LEGACY_OF_THE_ARCANIST_H
#define AZEROTHCORE_ENCHANT_LEGACY_OF_THE_ARCANIST_H

// Custom: classless enchants W3, Legacy of the Arcanist
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 5, Legacy of the Arcanist). The spells
// are apps/dbc-tools/source/world/mystic_enchants_legacy_of_the_arcanist.py, the scripts
// src/server/scripts/Custom/custom_enchant_legacy_of_the_arcanist.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantLegacyOfTheArcanistTest.cpp).
//
// A direct hit of the player's own Arcane, Fire, Frost or Nature spell calls a Meteor of each of those schools in the
// hit, on the target, once per 8 sec per school and caster (the last call per school lives in the player's
// CustomData). The proc is a family-0 row on the enchant aura (no ticks, no triggered spells); Arcane Missiles'
// triggered missile 7268 gets a second script instead.

#include "Define.h"
#include <array>
#include <cstddef>

class Player;
class Unit;

namespace MysticEnchants::LegacyOfTheArcanist
{
    // apps/dbc-tools/lib/mystic_enchants_w3/legacy_of_the_arcanist.py
    enum Spells : uint32
    {
        SPELL_LEGACY_OF_THE_ARCANIST_AURA = 226880,    // also the proc aura
        SPELL_ARCANE_METEOR               = 226881,
        SPELL_FIRE_METEOR                 = 226882,
        SPELL_FROST_METEOR                = 226883,
        SPELL_NATURE_METEOR               = 226884,

        // Stock spells
        SPELL_ARCANE_MISSILE              = 7268,      // Arcane Missiles' missile
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_METEORS = 1,
    };

    constexpr uint32 LIMIT_MS = 8000;       // [start] per school, per caster
    constexpr uint8 METEOR_NEARBY = 4;      // more enemies besides the target

    // The four schools, in the definitions' order; SpellSchoolMask values.
    constexpr std::size_t SCHOOL_COUNT = 4;
    // Arcane, Fire, Frost, Nature
    constexpr std::array<uint32, SCHOOL_COUNT> SCHOOL_MASKS = { 0x40, 0x04, 0x10, 0x08 };
    constexpr std::array<uint32, SCHOOL_COUNT> METEORS = { SPELL_ARCANE_METEOR, SPELL_FIRE_METEOR, SPELL_FROST_METEOR,
        SPELL_NATURE_METEOR };

    // ---- pure rules ----

    // A spell of this enchant: never calls a Meteor (they are triggered too; this guards a script path).
    constexpr bool IsOwnSpell(uint32 spellId)
    {
        return spellId >= SPELL_LEGACY_OF_THE_ARCANIST_AURA && spellId <= SPELL_NATURE_METEOR;
    }

    // Whether school `index` (into SCHOOL_MASKS) is in a hit of `schoolMask`: each school of a two-school spell counts.
    constexpr bool HasSchool(uint32 schoolMask, std::size_t index)
    {
        return index < SCHOOL_COUNT && (schoolMask & SCHOOL_MASKS[index]);
    }

    // Whether a school may call at `nowMs`: its first call, or at least LIMIT_MS after its last (game time in ms; the
    // unsigned difference survives a wrap).
    constexpr bool CanCall(bool calledBefore, uint32 lastCallMs, uint32 nowMs)
    {
        return !calledBefore || nowMs - lastCallMs >= LIMIT_MS;
    }

    // How many enemies the splash keeps, beside the target.
    constexpr std::size_t SplashLimit()
    {
        return METEOR_NEARBY;
    }

    // ---- the player side (EnchantLegacyOfTheArcanist.cpp) ----

    // Whether a hit of `spellId` and `schoolMask` could call a Meteor now: the clause is active, the spell is not the
    // enchant's own, and one of its schools is past its limit.
    bool CanCallAny(Player const* player, uint32 spellId, uint32 schoolMask);

    // Calls a Meteor on `target` for each school of `schoolMask` that is past its limit, and starts that limit.
    void Call(Player* player, Unit* target, uint32 spellId, uint32 schoolMask);
}

#endif
