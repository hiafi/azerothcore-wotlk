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

#ifndef AZEROTHCORE_ENCHANT_ARUGAL_H
#define AZEROTHCORE_ENCHANT_ARUGAL_H

// Custom: classless enchants P1, Disciple of Arugal
// (.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md). The spells are
// apps/dbc-tools/source/world/mystic_enchants_arugal.py, the scripts
// src/server/scripts/Custom/custom_enchant_arugal.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantArugalTest.cpp).

#include "Define.h"
#include <algorithm>
#include <limits>

class Aura;
class Unit;

namespace MysticEnchants::Arugal
{
    // apps/dbc-tools/lib/mystic_enchants_p1/arugal.py
    enum Spells : uint32
    {
        SPELL_ARUGAL_AURA           = 226320,   // EFFECT_0: the percent more damage of a tick that spends a Taint
        SPELL_SHADOW_MISSILES       = 226321,   // taught: Arcane Missiles as Shadow
        SPELL_SHADOW_MISSILE        = 226322,   // one missile's damage
        SPELL_ARUGAL_BARRAGE_AURA   = 226323,   // clause 2's hidden aura: Shadow Bolt procs it
        SPELL_TAINT                 = 226324,   // the stacks on the target, per caster
        SPELL_ARCANE_MISSILES       = 5143,
        SPELL_MISSILE_BARRAGE       = 44401,    // the buff
        SPELL_SHADOW_BOLT           = 686,
        SPELL_UNSTABLE_AFFLICTION   = 30108,
        SPELL_BANE_OF_AGONY         = 980,
        SPELL_BANE_OF_DOOM          = 200825,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_SHADOW_MISSILES  = 1,    // teaches Shadow Missiles
        CLAUSE_MISSILE_BARRAGE  = 2,    // Shadow Bolt triggers Missile Barrage
        CLAUSE_TAINT            = 3,    // hits add Taints, DoT ticks spend them
    };

    // The damage over time effects whose ticks spend a Taint.
    constexpr bool SpendsTaint(uint32 spellId)
    {
        return spellId == SPELL_UNSTABLE_AFFLICTION || spellId == SPELL_BANE_OF_AGONY || spellId == SPELL_BANE_OF_DOOM;
    }

    // A tick that spends a Taint deals `bonusPct` percent more. A negative bonus counts as 0.
    constexpr uint32 TaintedTickDamage(uint32 damage, int32 bonusPct)
    {
        uint64 const raised = uint64(damage) * uint64(100 + std::max(bonusPct, 0)) / 100;
        return uint32(std::min<uint64>(raised, std::numeric_limits<uint32>::max()));
    }

    // The caster's missile channel: Arcane Missiles or Shadow Missiles, the one with more time left if both auras are
    // up (the old channel's aura may still be there when a new one starts). Null when it channels neither.
    Aura* GetMissilesChannel(Unit const* caster);

    // A Shadow Bolt or Shadow Missile hit `target`.
    void AddTaint(Unit* caster, Unit* target);

    // A periodic tick of `spellId` from `attacker` is about to deal `damage` to `target`.
    void OnPeriodicTick(Unit* target, Unit* attacker, uint32 spellId, uint32& damage);
}

#endif
