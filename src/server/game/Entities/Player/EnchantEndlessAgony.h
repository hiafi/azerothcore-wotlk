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

#ifndef AZEROTHCORE_ENCHANT_ENDLESS_AGONY_H
#define AZEROTHCORE_ENCHANT_ENDLESS_AGONY_H

// Custom: classless enchants W2, Endless Agony (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 5, Endless Agony). The spells are apps/dbc-tools/source/world/mystic_enchants_endless_agony.py, the scripts
// src/server/scripts/Custom/custom_enchant_endless_agony.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantEndlessAgonyTest.cpp).

#include "Define.h"
#include <algorithm>

class SpellInfo;
class Unit;

namespace MysticEnchants::EndlessAgony
{
    // apps/dbc-tools/lib/mystic_enchants_w2/endless_agony.py
    enum Spells : uint32
    {
        SPELL_ENDLESS_AGONY_AURA    = 226720,   // the slotted enchant
        SPELL_ENDLESS_AGONY_STACK   = 226721,   // the stacks on the target, per caster
        SPELL_BANE_OF_AGONY         = 980,
        SPELL_BANE_OF_DOOM          = 200825,
        SPELL_MIND_FLAY_TICK        = 58381,    // Mind Flay's damage tick (the channel is 15407)
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_AGONY    = 1,    // Mind Flay ticks stack it; the banes deal more per stack
    };

    constexpr uint8 MAX_STACKS = 5;
    constexpr uint32 BANE_TAKEN_PCT_PER_STACK = 5;

    // ---- pure rules ----

    // Whether a hit of `spellId` (already mapped through OriginalOf) adds a stack.
    constexpr bool BuildsStack(uint32 spellId)
    {
        return spellId == SPELL_MIND_FLAY_TICK;
    }

    // Whether damage of `spellId` (already mapped through OriginalOf) is a bane's. Warlock::IsBane takes exact ids,
    // which a taught twin would miss.
    constexpr bool IsBane(uint32 spellId)
    {
        return spellId == SPELL_BANE_OF_AGONY || spellId == SPELL_BANE_OF_DOOM;
    }

    // The percent more bane damage taken from the caster at `stacks` (capped at MAX_STACKS).
    constexpr uint32 BaneTakenPct(uint8 stacks)
    {
        return BANE_TAKEN_PCT_PER_STACK * std::min<uint32>(stacks, MAX_STACKS);
    }

    // ---- the world side (EnchantEndlessAgony.cpp) ----

    // A Mind Flay tick of `caster` hit `target`: one more stack.
    void AddStack(Unit* caster, Unit* target);

    // Unit::SpellDamageBonusTaken: `victim` takes damage of `spellInfo` from `caster`. Raises `takenMod` by the
    // caster's stacks when the damage is a bane's and the clause is active.
    void ApplyBaneTaken(Unit const* victim, Unit const* caster, SpellInfo const* spellInfo, float& takenMod);
}

#endif
