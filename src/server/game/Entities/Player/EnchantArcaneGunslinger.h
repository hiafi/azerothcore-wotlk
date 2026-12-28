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

#ifndef AZEROTHCORE_ENCHANT_ARCANE_GUNSLINGER_H
#define AZEROTHCORE_ENCHANT_ARCANE_GUNSLINGER_H

// Custom: classless enchants W5, Arcane Gunslinger (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 5, Arcane Gunslinger). The spells are
// apps/dbc-tools/source/world/mystic_enchants_arcane_gunslinger.py, the scripts
// src/server/scripts/Custom/custom_enchant_arcane_gunslinger.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantArcaneGunslingerTest.cpp).

#include "Define.h"

class Player;
class Unit;

namespace MysticEnchants::ArcaneGunslinger
{
    // apps/dbc-tools/lib/mystic_enchants_w5/arcane_gunslinger.py
    enum Spells : uint32
    {
        SPELL_ARCANE_GUNSLINGER_AURA = 227210,  // the slotted enchant; its proc row grants Gunslinger
        SPELL_ARCANE_BULLET          = 227211,  // taught: the Arcane weapon shot
        SPELL_GUNSLINGER             = 227212,  // the stacks, up to 5
        SPELL_AUTO_SHOT              = 75,      // by id: the Wild Quiver shot 53254 shares its family bit
        SPELL_WILD_QUIVER_AUTO_SHOT  = 53254,
        SPELL_ARCANE_SHOT            = 3044,    // its twins count through OriginalOf
        SPELL_ARCANE_SHOT_FREE       = 201933,  // Improved Aimed Shot's free Arcane Shot
        SPELL_ARCANE_BARRAGE         = 44425,
        SPELL_MISSILE_BARRAGE        = 44401,   // the buff: gaining it removes Gunslinger
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_GUNSLINGER    = 1,   // Gunslinger stacks (needs Arcane Shot)
        CLAUSE_ARCANE_BULLET = 2,   // teaches Arcane Bullet (needs Arcane Shot)
    };

    constexpr uint8 GUNSLINGER_MAX = 5;     // in the data too: 227212 CumulativeAura
    constexpr uint32 GUNSLINGER_PCT = 4;    // per stack; in the data too: 227212 EFFECT_0

    // ---- pure rules ----

    // Whether a landed hit of `spellId` (which counts as `originalId`, OriginalOf) grants a Gunslinger stack: Auto
    // Shot itself and Arcane Shot (its twins and its free echo).
    constexpr bool GrantsGunslinger(uint32 spellId, uint32 originalId)
    {
        return spellId == SPELL_AUTO_SHOT || originalId == SPELL_ARCANE_SHOT || spellId == SPELL_ARCANE_SHOT_FREE;
    }

    // The stacks after one more on `current`.
    constexpr uint8 StacksAfterGain(uint8 current)
    {
        return current < GUNSLINGER_MAX ? uint8(current + 1) : GUNSLINGER_MAX;
    }

    // Arcane Barrage's raise in percent with `stacks` Gunslinger up (Arcane Shot and Arcane Bullet take theirs from
    // the aura's spell modifier).
    constexpr uint32 BarrageBonusPct(uint8 stacks)
    {
        return GUNSLINGER_PCT * (stacks < GUNSLINGER_MAX ? stacks : GUNSLINGER_MAX);
    }

    // ---- the world side (EnchantArcaneGunslinger.cpp) ----

    // The Gunslinger stacks `unit` holds.
    uint8 Stacks(Unit const* unit);

    // `hunter` gains one stack (refreshing them) while clause 1 is active.
    void AddStack(Player* hunter);

    // `unit` gained Missile Barrage: with the enchant on, its Gunslinger stacks go. Nothing for anyone else.
    void OnMissileBarrageGained(Unit* unit);

    // The enchant came off: Gunslinger goes.
    void Clear(Unit* unit);
}

#endif
