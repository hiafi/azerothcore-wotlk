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

#ifndef AZEROTHCORE_ENCHANT_DARK_SURGEON_H
#define AZEROTHCORE_ENCHANT_DARK_SURGEON_H

// Custom: classless enchants W8, Dark Surgeon (Assassination x Holy Priest)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_dark_surgeon.py, the scripts
// src/server/scripts/Custom/custom_enchant_dark_surgeon.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantDarkSurgeonTest.cpp).

#include "Define.h"

class Player;
class Unit;

namespace MysticEnchants::DarkSurgeon
{
    // apps/dbc-tools/lib/mystic_enchants_w8/dark_surgeon.py
    enum Spells : uint32
    {
        SPELL_DARK_SURGEON_AURA     = 227860,   // the slotted enchant; its proc row sees Mutilate's hits
        SPELL_DARK_SURGEON_FOCUS    = 227861,   // clause 1's hidden aura: on while the Hero has Spirit Focus
        SPELL_DARK_SURGEON_BUFF     = 227862,   // attack power to healing power
        SPELL_DARK_TRANSFUSION      = 227863,   // taught: counts as Holy Nova
        SPELL_DARK_TRANSFUSION_HEAL = 227864,   // counts as Holy Nova's heal
        SPELL_TRANSFUSION           = 227865,   // the stacks Dark Transfusion needs
        SPELL_TRANSFUSION_TIMER     = 227866,   // while it is up, no new stack
        SPELL_MUTILATE_MAIN_HAND    = 203827,   // Titanic Mutilate's strike counts as it
        SPELL_MUTILATE_OFF_HAND     = 203828,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_CONVERSION       = 1,    // the Dark Surgeon buff (needs Spirit Focus)
        CLAUSE_DARK_TRANSFUSION = 2,    // teaches Dark Transfusion; the Transfusion stacks
    };

    constexpr uint8 TRANSFUSION_MAX = 3;            // in the data too: 227865 CumulativeAura
    constexpr uint32 HEAL_ALLIES = 6;
    constexpr int32 ENERGY = 10;
    constexpr float COMBO_POINT_RANGE = 30.0f;

    // ---- pure rules ----

    // Whether a hit of `originalSpellId` (after OriginalOf) is one of Mutilate's hands.
    constexpr bool IsMutilateHand(uint32 originalSpellId)
    {
        return originalSpellId == SPELL_MUTILATE_MAIN_HAND || originalSpellId == SPELL_MUTILATE_OFF_HAND;
    }

    // Whether a Mutilate hit adds a stack to the `held` ones. The timer starts with each stack, so the second hand of a
    // press adds none; at the maximum nothing is added and the timer does not start.
    constexpr bool GainsStack(uint8 held, bool timerRunning)
    {
        return held < TRANSFUSION_MAX && !timerRunning;
    }

    // ---- the world side (EnchantDarkSurgeon.cpp) ----

    // A Mutilate hand landed: the buff (clause 1) and a stack of Transfusion (clause 2); held stacks last longer.
    void OnMutilateHit(Player* player);

    // Dark Transfusion was cast: one stack goes.
    void SpendTransfusion(Player* player);

    // After Dark Transfusion's damage: its heal, the energy and the combo point.
    void FinishDarkTransfusion(Player* player);

    // The enchant came off: the buff, the stacks and the timer go.
    void Clear(Unit* unit);
}

#endif
