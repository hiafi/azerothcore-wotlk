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

#ifndef AZEROTHCORE_ENCHANT_BLEEDS_H
#define AZEROTHCORE_ENCHANT_BLEEDS_H

// Custom: classless enchants W4, "bleeds you applied"
// (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md section 1, decision 3 A;
// census-w4/WP1-REPORT.md): the one count every new enchant of the melee wave uses. Any aura on the target cast by the
// caster whose spell or any effect has MECHANIC_BLEED counts, of any family (Rend, Deep Wounds, Garrote, Rupture, the
// Doomblade and Hemorrhage bleeds, Disembowel, a druid's Rip or Lacerate), one per aura: the rule of
// Warrior::GetBloodthirstBleedMultiplier. The existing rogue talents keep Rogue::IsRogueBleed's exact list
// (Rogue::CountOwnBleeds); this count never replaces it. Pure rules unit tested in
// src/test/server/game/Entities/EnchantBleedsTest.cpp.

#include "Define.h"
#include "ObjectGuid.h"
#include "SharedDefines.h"

class Unit;

namespace MysticEnchants::Bleeds
{
    constexpr uint64 BLEED_MASK = 1ULL << MECHANIC_BLEED;

    // ---- pure rules ----

    // A spell's mechanics (SpellInfo::GetAllEffectsMechanicMask: the spell's own and every effect's) make it a bleed.
    constexpr bool IsBleedMask(uint64 mechanicMask)
    {
        return (mechanicMask & BLEED_MASK) != 0;
    }

    // One aura on the target counts: a bleed and applied by the caster asked about.
    constexpr bool Counts(uint64 mechanicMask, bool appliedByCaster)
    {
        return appliedByCaster && IsBleedMask(mechanicMask);
    }

    // ---- the world side (EnchantBleeds.cpp) ----

    // The bleeds `caster` applied on `target`, one per aura. 0 for a null target or an empty guid.
    uint32 CountOwn(Unit const* target, ObjectGuid caster);

    // Whether `caster` has at least one bleed on `target` (stops at the first).
    bool HasOwn(Unit const* target, ObjectGuid caster);
}

#endif
