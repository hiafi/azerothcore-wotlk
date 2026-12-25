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

#ifndef AZEROTHCORE_ENCHANT_ATONEMENT_H
#define AZEROTHCORE_ENCHANT_ATONEMENT_H

// Custom: classless enchants P1, Atonement (.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md). The
// spells are apps/dbc-tools/source/world/mystic_enchants_atonement.py, the scripts
// src/server/scripts/Custom/custom_enchant_atonement.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantAtonementTest.cpp).

//
// While the enchant is on, every Grace of the priest stays up and stays registered as a single-target aura
// (Unit::GetSingleCastAuras). That registry is the list of the Graces: the heal reads it instead of the raid, a map
// change or a logout of either side still removes them as stock does, and the unslot trims them to one.

#include "Define.h"
#include <algorithm>
#include <cstddef>
#include <span>

class Aura;
class Unit;

namespace MysticEnchants::Atonement
{
    // The clauses (1-based, the order of the definitions).
    enum Clauses : uint8
    {
        CLAUSE_GRACE    = 1,    // no target limit; Renew, Prayer of Healing and Circle of Healing apply it
        CLAUSE_HEAL     = 2,    // Smite, Holy Fire and Penance damage heals the allies with Grace
    };

    // apps/dbc-tools/lib/mystic_enchants_p1/atonement.py and the priest spells the enchant reads
    enum Spells : uint32
    {
        SPELL_ATONEMENT_AURA    = 226380,   // EFFECT_0 = heal percent, EFFECT_1 = allies healed in full
        SPELL_ATONEMENT_HEAL    = 226381,   // names the heal in the combat log, never cast
        SPELL_GRACE_R1          = 47516,    // the talent's ranks, each triggers its own buff
        SPELL_GRACE_R2          = 47517,
        SPELL_GRACE_R3          = 200163,
        SPELL_GRACE_BUFF_R1     = 200164,
        SPELL_GRACE_BUFF_R2     = 200165,
        SPELL_GRACE_BUFF_R3     = 47930,
        SPELL_SMITE             = 585,
        SPELL_HOLY_FIRE         = 14914,    // the hit and its damage over time
        SPELL_PENANCE_BOLT      = 47666,    // the damage bolt
    };

    constexpr float HEAL_RANGE = 40.0f;

    constexpr bool IsGraceBuff(uint32 spellId)
    {
        return spellId == SPELL_GRACE_BUFF_R1 || spellId == SPELL_GRACE_BUFF_R2 || spellId == SPELL_GRACE_BUFF_R3;
    }

    constexpr bool IsAtoningSpell(uint32 spellId)
    {
        return spellId == SPELL_SMITE || spellId == SPELL_HOLY_FIRE || spellId == SPELL_PENANCE_BOLT;
    }

    // The heal of each of `allies`: `percent` of the damage up to `fullAllies` of them; past that they share evenly
    // what `fullAllies` would get. Rounded down.
    constexpr uint32 HealPerAlly(uint32 damage, int32 percent, uint32 fullAllies, uint32 allies)
    {
        if (!allies || percent <= 0)
            return 0;

        uint64 const full = uint64(damage) * uint64(percent);
        return uint32(allies <= fullAllies ? full / 100 : full * fullAllies / (uint64(100) * allies));
    }

    // Which Grace the unslot keeps: the one with the most time left, the first of equals. `durations` is not empty.
    inline std::size_t KeptGrace(std::span<int32 const> durations)
    {
        return std::size_t(std::max_element(durations.begin(), durations.end()) - durations.begin());
    }

    // ---- the world side (EnchantAtonement.cpp) ----

    // Unit::_AddAura: `aura` is a Grace of `caster` that leaves the caster's other Graces up. False for every other
    // aura, and for Grace without the enchant.
    bool LiftsGraceLimit(Unit const* caster, Aura const* aura);

    // Renew, Prayer of Healing or Circle of Healing on `target`: one roll of the Grace talent.
    void RollGrace(Unit* caster, Unit* target);

    // Heals every friendly unit (the caster included, group or not) with the caster's Grace in range for its share.
    void HealGraced(Unit* caster, uint32 damage, int32 percent, uint32 fullAllies);

    // Back to the stock limit: at most one Grace of `caster` stays.
    void TrimGraces(Unit* caster);
}

#endif
