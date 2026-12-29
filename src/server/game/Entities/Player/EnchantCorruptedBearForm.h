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

#ifndef AZEROTHCORE_ENCHANT_CORRUPTED_BEAR_FORM_H
#define AZEROTHCORE_ENCHANT_CORRUPTED_BEAR_FORM_H

// Custom: classless enchants W7, Corrupted Bear Form (Bear x Affliction)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_corrupted_bear_form.py, the scripts
// src/server/scripts/Custom/custom_enchant_corrupted_bear_form.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantCorruptedBearFormTest.cpp).
//
// In Bear Form or Dire Bear Form (form 8, MysticEnchants::BearGate; never Bestial Fury) the hidden aura 227741 takes
// 30% off the player's Physical damage, and each landed auto attack, Maul and Mangle (Bear) adds a Corrupted Strike
// (MysticEnchants::StrikeHit, Shadow). A landed Maul or Mangle (Bear) can apply the player's own Corruption 172.

#include "Define.h"

class Player;
class Spell;
class Unit;

namespace MysticEnchants::CorruptedBearForm
{
    // apps/dbc-tools/lib/mystic_enchants_w7/corrupted_bear_form.py
    enum Spells : uint32
    {
        SPELL_CORRUPTED_BEAR_FORM_AURA  = 227740,   // the slotted enchant; its proc row sees the auto attacks
        SPELL_CORRUPTED_BEAR_FORM_FORM  = 227741,   // -30% Physical damage, on only in form 8 (BearGate)
        SPELL_CORRUPTED_STRIKE          = 227742,   // the Shadow hit (a StrikeHit helper)

        SPELL_CORRUPTION                = 172,      // one rank in this fork (no spell_ranks row)
        SPELL_MAUL                      = 6807,     // one rank each
        SPELL_MANGLE_BEAR               = 33878,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_STRIKE       = 1,    // the damage penalty and the Corrupted Strike (needs a bear form)
        CLAUSE_CORRUPTION   = 2,    // Maul and Mangle (Bear) apply Corruption (needs Corruption and a bear form)
    };

    constexpr float CORRUPTION_CHANCE_PCT = 30.0f;  // [start], raised by Proc Chance

    // ---- the world side (EnchantCorruptedBearForm.cpp) ----

    // Clause 1 is usable: the bear gate's check.
    bool IsStrikeActive(Player const* player);

    // Clause 1 is usable and the player is in form 8 now.
    bool StrikesNow(Unit const* unit);

    // A landed auto attack (the enchant aura's proc): one Corrupted Strike, critical if the swing was.
    void OnSwing(Player* player, Unit* target, bool crit);

    // A Maul or Mangle (Bear) hit on `target` (`landed`: its BeforeHit result): one Corrupted Strike with the ability's
    // crit on that target, then the Corruption roll.
    void OnAbilityHit(Player* player, Spell* ability, Unit* target, bool landed);
}

#endif
