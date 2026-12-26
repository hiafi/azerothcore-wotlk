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

#ifndef AZEROTHCORE_ENCHANT_ECHOING_LIGHT_H
#define AZEROTHCORE_ENCHANT_ECHOING_LIGHT_H

// Custom: classless enchants W3, Surging Echoes (Smite Priest x Elemental; the stem keeps the working name Echoing
// Light) (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 5, Smite Priest x Elemental). The
// spells are apps/dbc-tools/source/world/mystic_enchants_echoing_light.py, the scripts
// src/server/scripts/Custom/custom_enchant_echoing_light.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantEchoingLightTest.cpp).
//
// Clause 1: each Lightning Overload copy that crits rolls the player's own Surge of Light chance for a stack of Surge
// of Light, as the talent itself procs only on spell crits. The copies are triggered casts, which the talent's row
// never sees, so the enchant aura has its own HIT-phase row on critical hits that triggered spells may proc (family 0;
// the script keeps only the three copies) and calls OnOverloadCrit. Clause 2: a Smite cast with Surge of Light grants
// 2 Echo (Shaman::AddEcho, as the Booming Echoes capstone does per copy).

#include "Define.h"
#include <algorithm>

class Player;

namespace MysticEnchants::EchoingLight
{
    // apps/dbc-tools/lib/mystic_enchants_w3/echoing_light.py
    enum Spells : uint32
    {
        SPELL_ECHOING_LIGHT_AURA = 226840,

        // Stock spells
        SPELL_SURGE_OF_LIGHT_R1  = 33150,   // the talent: 10% (its spell_proc row)
        SPELL_SURGE_OF_LIGHT_R2  = 33154,   // the talent: 20%
        SPELL_SURGE_OF_LIGHT     = 33151,   // the buff, 2 stacks
        SPELL_SMITE              = 585,
        SPELL_BOOMING_ECHOES_R3  = 202535,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_SURGE = 1,   // Lightning Overload copies that crit roll Surge of Light
        CLAUSE_ECHO  = 2,   // Surge of Light Smites grant Echo
    };

    constexpr uint8 ECHO_PER_SURGE_SMITE = 2;   // [start]

    // ---- pure rules ----

    // The chance one overload copy grants Surge of Light: the talent rank's own chance times Proc Chance (as the talent
    // rolls it natively), at most 100. No rank: 0.
    constexpr float SurgeChancePct(uint32 rankChancePct, float procChancePct)
    {
        return std::min(float(rankChancePct) * (1.0f + std::max(procChancePct, 0.0f) / 100.0f), 100.0f);
    }

    // A hit rolls Surge of Light when it is a Lightning Overload copy's (Shaman::IsOverloadCopy) and it crit.
    constexpr bool RollsSurge(bool overloadCopy, bool crit)
    {
        return overloadCopy && crit;
    }

    // A Smite grants Echo when Surge of Light was on it at the cast and the cast is the player's own (the stock
    // consume's test: a triggered Smite neither spends nor counts).
    constexpr bool GrantsEcho(bool hadSurge, bool triggered)
    {
        return hadSurge && !triggered;
    }

    // ---- the player side (EnchantEchoingLight.cpp) ----

    // Called by the enchant aura's proc on an overload copy's critical hit. Clause 1: rolls the Surge of Light chance
    // of the rank the player holds and grants a stack (refreshing the buff). Nothing without the clause, so Classic
    // shamans and characters without the enchant see no change.
    void OnOverloadCrit(Player* player);
}

#endif
