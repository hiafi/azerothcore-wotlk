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

#ifndef AZEROTHCORE_ENCHANT_MM_RET_H
#define AZEROTHCORE_ENCHANT_MM_RET_H

// Custom: classless enchants W5, Marked for Judgement
// (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md section 5, Marksmanship x Retribution (epic), and
// decision 9). The spells are apps/dbc-tools/source/world/mystic_enchants_mm_ret.py, the scripts
// src/server/scripts/Custom/custom_enchant_mm_ret.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantMmRetTest.cpp).

#include "Define.h"
#include <algorithm>

class Player;
class Spell;

namespace Hunter
{
    struct MarkSnapshot;
}

namespace MysticEnchants::MmRet
{
    // apps/dbc-tools/lib/mystic_enchants_w5/mm_ret.py
    enum Spells : uint32
    {
        SPELL_MM_RET_AURA = 227330,
        SPELL_AIMED_SHOT  = 19434,
        SPELL_JUDGEMENT   = 201060,
    };

    // Clauses (1-based, the order of ENCHANTS in mm_ret.py).
    constexpr uint8 CLAUSE_SEALS = 1;       // Aimed Shot's spent mark stacks give seal stacks
    constexpr uint8 CLAUSE_JUDGEMENT = 2;   // Judgement is a favored action for every Marksmanship mark

    constexpr uint8 MARK_STACKS_PER_SEAL_STACK = 2;     // [start]
    constexpr uint8 JUDGEMENT_MARK_GAIN = 2;            // decision 9: the favored part, no base stack (family 10)

    // Seal stacks an Aimed Shot gives for the mark stacks it spent on its primary target: 1 per 2, rounded down.
    constexpr uint8 SealStacksForMarksSpent(uint32 markStacksSpent)
    {
        return uint8(std::min<uint32>(255u, markStacksSpent / MARK_STACKS_PER_SEAL_STACK));
    }

    // Mark stacks a Judgement adds to one of your marks on its target: 2 when that mark is there, else nothing.
    constexpr uint8 JudgementMarkGain(bool targetHasYourMark)
    {
        return targetHasYourMark ? JUDGEMENT_MARK_GAIN : 0;
    }

    // From spell_hun_aimed_shot_mm::HandleAfterHit, right after the primary's marks are consumed (spellId = the
    // script's spell, counted through OriginalOf). Clause 1: seal stacks through Paladin::AddSealStacks (an active seal
    // or nothing); Improved Judgements' +1 marker is neither spent nor made by these stacks.
    void OnAimedShotMarksSpent(Player* player, uint32 spellId, Hunter::MarkSnapshot const& spent);

    // From the enchant's PlayerScript cast hook, every spell a player casts. Clause 2: Judgement (twins through
    // OriginalOf), not triggered, at a hostile unit target: 2 stacks to each of your Marksmanship marks on it.
    void OnPlayerSpellCast(Player* player, Spell const* spell);
}

#endif
