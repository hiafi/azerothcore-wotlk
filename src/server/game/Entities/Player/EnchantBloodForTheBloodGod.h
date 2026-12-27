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

#ifndef AZEROTHCORE_ENCHANT_BLOOD_FOR_THE_BLOOD_GOD_H
#define AZEROTHCORE_ENCHANT_BLOOD_FOR_THE_BLOOD_GOD_H

// Custom: classless enchants W4, Blood for the Blood God
// (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md section 4 batch 4, Blood for the Blood God). The
// spells are apps/dbc-tools/source/world/mystic_enchants_blood_for_the_blood_god.py, the scripts
// src/server/scripts/Custom/custom_enchant_blood_for_the_blood_god.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantBloodForTheBloodGodTest.cpp).

#include "Define.h"

namespace MysticEnchants::BloodForTheBloodGod
{
    // apps/dbc-tools/lib/mystic_enchants_w4/blood_for_the_blood_god.py
    enum Spells : uint32
    {
        SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA  = 227150,   // the enchant
        SPELL_BATHE_IN_BLOOD                = 227151,   // the visible stacks
        SPELL_FAVOUR_OF_THE_SOULFLAYER      = 227152,   // the hit; EFFECT_1 carries the stacks spent

        SPELL_EVISCERATE                    = 2098,
        SPELL_ENVENOM                       = 32645,
        SPELL_DEADLY_THROW                  = 26679,
        SPELL_HUNGER_FOR_BLOOD              = 51662,
    };

    // One clause: Hunger for Blood, then Eviscerate, Envenom or Deadly Throw.
    constexpr uint8 CLAUSE_BATHE_IN_BLOOD = 1;

    constexpr uint32 CHANCE_PCT_PER_POINT = 20;
    constexpr uint8 MAX_STACKS = 30;
    constexpr uint8 MAX_COMBO_POINTS = 5;

    // ---- pure rules ----

    // The finishers that give Bathe in Blood, by original id (a twin counts through MysticEnchants::OriginalOf).
    constexpr bool GivesBatheInBlood(uint32 originalId)
    {
        return originalId == SPELL_EVISCERATE || originalId == SPELL_ENVENOM || originalId == SPELL_DEADLY_THROW;
    }

    // The base chance of a landed finisher: 20% per combo point spent (5 points: 100%). The Proc Chance stat is
    // applied on top by Rogue::RollProcChance.
    constexpr float GainChancePct(uint8 points)
    {
        uint8 const spent = points > MAX_COMBO_POINTS ? MAX_COMBO_POINTS : points;
        return float(CHANCE_PCT_PER_POINT * spent);
    }

    // The stacks after a gain of `bleeds` (one per bleed of the caster's on the target), capped at 30. At 30 nothing
    // is added.
    constexpr uint8 StacksAfterGain(uint8 current, uint32 bleeds)
    {
        if (current >= MAX_STACKS)
            return current;

        uint32 const total = uint32(current) + bleeds;
        return total > MAX_STACKS ? MAX_STACKS : uint8(total);
    }

    // Whether a gain refreshes the duration: any gain while below 30. At 30 the stacks can no longer be refreshed, so
    // they run out 60 sec after the gain that reached 30 unless Hunger for Blood spends them.
    constexpr bool GainRefreshes(uint8 current, uint32 bleeds)
    {
        return bleeds > 0 && current < MAX_STACKS;
    }

    // Favour of the Soulflayer's hit: its potency is one stack's worth, times the stacks spent (1 to 30). A cast
    // without the cast value (a GM's) counts as 1.
    constexpr int32 FavourDamage(int32 oneStack, int32 stacks)
    {
        int32 const spent = stacks < 1 ? 1 : (stacks > MAX_STACKS ? MAX_STACKS : stacks);
        return oneStack * spent;
    }
}

#endif
