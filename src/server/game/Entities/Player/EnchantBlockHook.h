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

#ifndef AZEROTHCORE_ENCHANT_BLOCK_HOOK_H
#define AZEROTHCORE_ENCHANT_BLOCK_HOOK_H

// Custom: classless enchants W7, the shared "you blocked" hook (census-w7/WP1-REPORT.md "Shared pieces"). The aura of
// an enchant or of one of its clauses gets the block proc row and the script spell_custom_enchant_block_hook with
// mystic_enchants_kit.block_hook (apps/dbc-tools), and the enchant registers a Listener for that aura from its AddSC_
// function. Blocks are taken melee and ranged swings and abilities, partly or fully blocked (HitMask 0x40), at most
// once per the row's cooldown (1 s). The cooldown belongs to the aura, so two listeners on two auras do not share it,
// and a block while the listener's clause is off does not start it.

#include "Define.h"

class Player;
class SpellInfo;
class Unit;

namespace MysticEnchants::BlockHook
{
    struct Blocked
    {
        Player* blocker = nullptr;
        Unit* attacker = nullptr;           // never the blocker; alive when the listener is called
        uint32 amount = 0;                  // what the block took off the hit
        bool full = false;                  // nothing got through the block
        SpellInfo const* spell = nullptr;   // the blocked ability, null for an auto attack
    };

    struct Listener
    {
        uint32 aura = 0;                                    // the aura mystic_enchants_kit.block_hook was given
        bool (*isActive)(Player const* blocker) = nullptr;  // the listener's own clause (IsClauseActive), required
        void (*onBlock)(Blocked const& blocked) = nullptr;
    };

    // Pure: a listener that can never run or never checks its clause is refused.
    constexpr bool IsValid(Listener const& listener)
    {
        return listener.aura && listener.isActive && listener.onBlock;
    }

    // Call from an AddSC_ function (startup, single thread), one listener per aura. Listeners are never removed.
    void Register(Listener const& listener);

    // The listener of an aura, null without one.
    Listener const* Find(uint32 aura);
}

#endif
