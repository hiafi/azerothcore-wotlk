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

#ifndef AZEROTHCORE_ENCHANT_ASTRAL_BOMBER_H
#define AZEROTHCORE_ENCHANT_ASTRAL_BOMBER_H

// Custom: classless enchants W2, Astral Bomber (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 4, Astral Bomber). The spells are apps/dbc-tools/source/world/mystic_enchants_astral_bomber.py, the scripts
// src/server/scripts/Custom/custom_enchant_astral_bomber.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantAstralBomberTest.cpp).

#include "Define.h"

class Player;

namespace MysticEnchants::AstralBomber
{
    // apps/dbc-tools/lib/mystic_enchants_w2/astral_bomber.py
    enum Spells : uint32
    {
        SPELL_ASTRAL_BOMBER_AURA        = 226600,   // the enchant
        SPELL_ASTRAL_FLARE              = 226601,   // taught: counts as Starfire
        SPELL_ASTRAL_PLASMA             = 226602,   // taught: counts as Starsurge, its own 10 s cooldown
        SPELL_ASTRAL_FLARE_CLEAVE       = 226603,   // cast by Astral Flare's hit; counts as Starfire's cleave
        SPELL_ASTRAL_BOMBER_LUNAR_AURA  = 226604,   // clause 3; its proc row is a direct Fire hit

        SPELL_FIREBALL                  = 133,
        SPELL_FIRE_BLAST                = 2136,
    };

    constexpr uint8 CLAUSE_FLARE = 1;   // Astral Flare (needs Starfire)
    constexpr uint8 CLAUSE_PLASMA = 2;  // Astral Plasma (needs Starsurge)
    constexpr uint8 CLAUSE_LUNAR = 3;   // Fireball and Fire Blast hits trigger Lunar Eclipse

    // ---- pure rules ----

    // A direct hit of this spell (MysticEnchants::OriginalOf of its first rank) triggers Lunar Eclipse.
    constexpr bool EntersLunar(uint32 originalId)
    {
        return originalId == SPELL_FIREBALL || originalId == SPELL_FIRE_BLAST;
    }

    // The clause a taught spell needs to be cast (0: not one of this enchant's taught spells).
    constexpr uint8 ClauseOfTaught(uint32 spellId)
    {
        switch (spellId)
        {
            case SPELL_ASTRAL_FLARE:
                return CLAUSE_FLARE;
            case SPELL_ASTRAL_PLASMA:
                return CLAUSE_PLASMA;
            default:
                return 0;
        }
    }

    // Fury of Elune halves the running Starsurge cooldown (spell_dru_fury_of_elune); Astral Plasma's alike.
    constexpr uint32 FuryOfEluneCut(uint32 remainingMs)
    {
        return remainingMs / 2;
    }

    // ---- the world side (EnchantAstralBomber.cpp) ----

    // Fury of Elune was cast: halves Astral Plasma's running cooldown, as it halves Starsurge's. Nothing while clause 2
    // is not active. Called from spell_dru_fury_of_elune (spell_druid_balance.cpp).
    void OnFuryOfElune(Player* caster);
}

#endif
