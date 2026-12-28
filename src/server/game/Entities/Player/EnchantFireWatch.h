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

#ifndef AZEROTHCORE_ENCHANT_FIRE_WATCH_H
#define AZEROTHCORE_ENCHANT_FIRE_WATCH_H

// Custom: classless enchants W5, Fire Watch (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md section
// 4 batch 5, Fire Watch). The spells are apps/dbc-tools/source/world/mystic_enchants_fire_watch.py, the scripts
// src/server/scripts/Custom/custom_enchant_fire_watch.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantFireWatchTest.cpp).

#include "Define.h"
#include "SpellAuraDefines.h"

namespace MysticEnchants::FireWatch
{
    // apps/dbc-tools/lib/mystic_enchants_w5/fire_watch.py
    enum Spells : uint32
    {
        SPELL_FIRE_WATCH_AURA        = 227310,  // the slotted enchant (hidden); its removal takes the stacks away
        SPELL_EXPLOSIVE_CHARGE       = 227311,  // the charge on the enemy, 3 sec, one per caster
        SPELL_EXPLOSIVE_CHARGE_BLAST = 227312,  // the explosion at the charge's place
        SPELL_FIRE_WATCH_BUFF        = 227313,  // the hunter's trap stacks
        SPELL_LAVA_LASH              = 60103,   // Ice Lash 226361 counts as it (OriginalOf)
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_CHARGE = 1,  // Lava Lash leaves an Explosive Charge
        CLAUSE_STACKS = 2,  // trap damage stacks Fire Watch, each stack raises trap damage
    };

    constexpr uint8 STACK_MAX = 5;              // in the data too: 227313 CumulativeAura
    constexpr uint32 STACK_PCT = 5;             // in the data too: 227313 EFFECT_0
    constexpr int32 STACK_GAP_MS = 1000;        // at most one stack a second

    // ---- pure rules ----

    // Whether a landed hit of `original` (OriginalOf of its id) leaves a charge: Lava Lash and its twins.
    constexpr bool LeavesCharge(uint32 original)
    {
        return original == SPELL_LAVA_LASH;
    }

    // Whether the charge explodes when it is taken off this way: it expires or its target dies (or a spell steals it).
    // A new Lash explodes the old charge itself, then removes it with AURA_REMOVE_BY_DEFAULT; so do an evade, a
    // despawn and the target leaving the map, which never explode.
    constexpr bool Explodes(AuraRemoveMode mode)
    {
        return mode == AURA_REMOVE_BY_EXPIRE || mode == AURA_REMOVE_BY_ENEMY_SPELL || mode == AURA_REMOVE_BY_DEATH;
    }

    // Whether a trap hit or tick gives a stack. `hasBuff` with the buff's `durationMs` left of `maxDurationMs`: a buff
    // given or refreshed less than STACK_GAP_MS ago gives none, so one blast on a pack (or a blast and the first
    // ground fire tick together) gives one stack, not one per enemy.
    constexpr bool GrantsStack(bool hasBuff, int32 durationMs, int32 maxDurationMs)
    {
        return !hasBuff || durationMs <= maxDurationMs - STACK_GAP_MS;
    }

    // A trap hit or tick with `stacks` Fire Watch stacks: STACK_PCT percent more per stack (stacks above STACK_MAX
    // count as STACK_MAX).
    constexpr uint32 Boosted(uint32 damage, uint8 stacks)
    {
        uint32 const counted = stacks > STACK_MAX ? STACK_MAX : stacks;
        return uint32(uint64(damage) * (100 + STACK_PCT * counted) / 100);
    }
}

#endif
