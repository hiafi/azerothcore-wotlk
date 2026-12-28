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

#ifndef AZEROTHCORE_ENCHANT_FLASHPOINT_OPERATIVE_H
#define AZEROTHCORE_ENCHANT_FLASHPOINT_OPERATIVE_H

// Custom: classless enchants W5, Flashpoint Operative
// (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md section 4 batch 5, Flashpoint Operative). The
// spells are apps/dbc-tools/source/world/mystic_enchants_flashpoint_operative.py, the scripts
// src/server/scripts/Custom/custom_enchant_flashpoint_operative.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantFlashpointOperativeTest.cpp).

#include "Define.h"

class Player;
class Unit;

namespace MysticEnchants::FlashpointOperative
{
    // apps/dbc-tools/lib/mystic_enchants_w5/flashpoint_operative.py
    enum Spells : uint32
    {
        SPELL_FLASHPOINT_OPERATIVE_AURA = 227230,   // the slotted enchant
        SPELL_BURST_SHOT                = 227231,   // 50% ranged weapon damage as Fire, a hunter shot (d0 b31)
        SPELL_POWDER_BURN               = 227232,   // the stacks, one per landed Burst Shot
        SPELL_FLASHPOINT_HUNTER         = 227233,   // the buff on the ranged hunter abilities (family 9, visible)
        SPELL_FLASHPOINT_MAGE           = 227234,   // the buff on Living Bomb (family 3, hidden)
        SPELL_EXPLOSIVE_SHOT            = 53301,
        SPELL_AIMED_SHOT                = 19434,
        SPELL_PYROBLAST                 = 11366,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_BURST_SHOT  = 1,     // Explosive Shot and Aimed Shot casts fire a Burst Shot
        CLAUSE_POWDER_BURN = 2,     // Burst Shot hits stack Powder Burn; a Pyroblast spends them for the buff
    };

    constexpr uint8 POWDER_BURN_MAX_STACKS = 5;     // in the data too: 227232 CumulativeAura
    constexpr int32 POWDER_BURN_PCT = 10;           // in the data too: 227232 EFFECT_0

    // ---- pure rules ----

    // Whether a cast of `original` (OriginalOf of its id) fires a Burst Shot: an Explosive Shot or an Aimed Shot that
    // is not triggered (no copy chain), never a tick (the binding is a SpellScript on the cast).
    constexpr bool FiresBurstShot(uint32 original, bool triggered)
    {
        return !triggered && (original == SPELL_EXPLOSIVE_SHOT || original == SPELL_AIMED_SHOT);
    }

    // Whether a cast of `original` spends Powder Burn: a Pyroblast that is not triggered, with at least one stack.
    constexpr bool SpendsPowderBurn(uint32 original, bool triggered, uint8 stacks)
    {
        return !triggered && original == SPELL_PYROBLAST && stacks > 0;
    }

    // The Pyroblast raise for `stacks` spent, a percent: 10 per stack, never more than the 5 the aura can hold.
    constexpr int32 PyroblastBonusPct(uint8 stacks)
    {
        return POWDER_BURN_PCT * int32(stacks < POWDER_BURN_MAX_STACKS ? stacks : POWDER_BURN_MAX_STACKS);
    }

    // `amount` raised by `pct` percent (an int, never negative).
    constexpr int32 Raised(int32 amount, int32 pct)
    {
        return amount <= 0 || pct <= 0 ? (amount < 0 ? 0 : amount) : int32(int64(amount) * (100 + pct) / 100);
    }

    // ---- the world side (EnchantFlashpointOperative.cpp) ----

    // An Explosive Shot or Aimed Shot cast of `player` at `target`: Burst Shot (clause 1).
    void OnTriggerCast(Player* player, Unit* target, uint32 original, bool triggered);

    // A landed Burst Shot: a Powder Burn stack (clause 2).
    void OnBurstShotHit(Player* player);

    // A Pyroblast cast: when it spends Powder Burn (clause 2), the stacks go, the buff comes fresh, and the spent count
    // is returned (0: nothing spent) for the cast's own hit and burn.
    uint8 OnPyroblastCast(Player* player, uint32 original, bool triggered);

    // The buff's hunter half went: its Living Bomb half goes with it.
    void OnBuffRemoved(Unit* unit);

    // The enchant came off: the stacks and both buff halves go.
    void Clear(Unit* unit);
}

#endif
