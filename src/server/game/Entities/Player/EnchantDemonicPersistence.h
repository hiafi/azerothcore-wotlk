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

#ifndef AZEROTHCORE_ENCHANT_DEMONIC_PERSISTENCE_H
#define AZEROTHCORE_ENCHANT_DEMONIC_PERSISTENCE_H

// Custom: classless enchants W3, Demonic Persistence
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 5, Demonic Persistence). The spells are
// apps/dbc-tools/source/world/mystic_enchants_demonic_persistence.py, the scripts
// src/server/scripts/Custom/custom_enchant_demonic_persistence.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantDemonicPersistenceTest.cpp).
//
// Clause 1: a Wild Imp's critical spell hit takes 1 sec off Hand of Gul'dan's cooldown, at most once per second (the
// time of the last cut lives in the player's CustomData). Clause 2: an Incinerate or Mind Blast hit sacrifices the Wild
// Imp with the fewest casts left: a Fire hit on the target, a Molten Core roll as an Implosion's, and a damage stack on
// the main demon.

#include "Define.h"
#include <cstddef>
#include <span>

class Player;
class Unit;

namespace MysticEnchants::DemonicPersistence
{
    // apps/dbc-tools/lib/mystic_enchants_w3/demonic_persistence.py
    enum Spells : uint32
    {
        SPELL_DEMONIC_PERSISTENCE_AURA = 226860,    // also the sacrifice's proc aura
        SPELL_DEMONIC_SACRIFICE        = 226861,    // the sacrifice's Fire hit on the target
        SPELL_DEMONIC_PERSISTENCE_BUFF = 226862,    // the main demon's damage stacks

        // Stock spells
        SPELL_HAND_OF_GULDAN           = 200820,
        SPELL_FEL_FIREBOLT             = 200824,    // the Wild Imps' bolt
        SPELL_INCINERATE               = 29722,
        SPELL_MIND_BLAST               = 8092,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_CUT       = 1,   // imp crits cut Hand of Gul'dan
        CLAUSE_SACRIFICE = 2,   // Incinerate and Mind Blast sacrifice an imp
    };

    constexpr uint32 CUT_MS = 1000;         // [start]
    constexpr uint32 CUT_LIMIT_MS = 1000;   // once per second
    constexpr uint8 MAX_STACKS = 4;         // [start]

    // ---- pure rules ----

    // An Incinerate or Mind Blast (`original` is OriginalOf of the hit's id, so a twin counts).
    constexpr bool IsSacrificeTrigger(uint32 original)
    {
        return original == SPELL_INCINERATE || original == SPELL_MIND_BLAST;
    }

    // Whether an imp crit at `nowMs` may cut: the first one, or at least CUT_LIMIT_MS after the last cut (game time
    // in ms; the unsigned difference survives a wrap).
    constexpr bool CanCut(bool cutBefore, uint32 lastCutMs, uint32 nowMs)
    {
        return !cutBefore || nowMs - lastCutMs >= CUT_LIMIT_MS;
    }

    // The imp to sacrifice: the index of the one with the least energy (fewest casts left), the first of equals (the
    // oldest, m_Controlled's order). `energies` must not be empty.
    constexpr std::size_t WeakestIndex(std::span<uint32 const> energies)
    {
        std::size_t weakest = 0;
        for (std::size_t i = 1; i < energies.size(); ++i)
            if (energies[i] < energies[weakest])
                weakest = i;
        return weakest;
    }

    // ---- the player side (EnchantDemonicPersistence.cpp) ----

    // A spell hit of `attacker` (any unit) was a crit: if it is the player's Wild Imp and clause 1 is active, takes
    // CUT_MS off Hand of Gul'dan's running cooldown (after the GCD), once per CUT_LIMIT_MS.
    void OnImpSpellCrit(Unit* attacker);

    // Whether clause 2 can sacrifice now: the clause is active and the player has a Wild Imp.
    bool CanSacrifice(Player const* player);

    // Clause 2: sacrifices the weakest Wild Imp for a Fire hit on `target`, a Molten Core roll as an Implosion's and a
    // stack on the main demon (the pet, when it is a demon).
    void Sacrifice(Player* player, Unit* target);

    // The enchant is gone: takes the stacks from the main demon.
    void OnRemove(Player* player);
}

#endif
