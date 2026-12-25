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

#ifndef AZEROTHCORE_ENCHANT_SNOWBLIND_H
#define AZEROTHCORE_ENCHANT_SNOWBLIND_H

// Custom: classless enchants W1, Snowblind (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section
// 4, Snowblind). The spells are apps/dbc-tools/source/world/mystic_enchants_snowblind.py, the scripts
// src/server/scripts/Custom/custom_enchant_snowblind.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantSnowblindTest.cpp).

#include "Define.h"

namespace MysticEnchants::Snowblind
{
    // apps/dbc-tools/lib/mystic_enchants_w1/snowblind.py
    enum Spells : uint32
    {
        SPELL_SNOWBLIND_AURA            = 226460,   // clause 1; its proc row is a Frostbolt or Cone of Cold hit
        SPELL_SNOWBLIND_SHATTER_AURA    = 226461,   // clause 2; its proc row is a direct Holy critical strike
        SPELL_ICE_PRISM                 = 226462,   // the damage over time, one per caster
        SPELL_ICE_PRISM_SHATTER         = 226463,   // Frost damage to every enemy near the prism

        SPELL_FROSTBOLT                 = 116,
        SPELL_CONE_OF_COLD              = 120,
        SPELL_SMITE                     = 585,
        SPELL_HOLY_FIRE                 = 14914,    // its direct hit; the ticks are periodic and never reach the row
        SPELL_PENANCE_DAMAGE            = 47666,    // the bolt the channel 47758 fires
        SPELL_EXORCISM                  = 879,
        SPELL_HOLY_SHOCK_DAMAGE         = 25912,    // what Holy Shock 20473 casts on an enemy
        SPELL_HOLY_WORD_CHASTISE        = 200223,
    };

    constexpr uint8 CLAUSE_PRISM = 1;
    constexpr uint8 CLAUSE_SHATTER = 2;

    // ---- pure rules ----

    // A hit of this spell (MysticEnchants::OriginalOf of it) puts the prism on.
    constexpr bool PlacesPrism(uint32 originalId)
    {
        return originalId == SPELL_FROSTBOLT || originalId == SPELL_CONE_OF_COLD;
    }

    // A direct critical strike of this spell shatters.
    constexpr bool IsShatterSpell(uint32 originalId)
    {
        return originalId == SPELL_SMITE || originalId == SPELL_HOLY_FIRE || originalId == SPELL_PENANCE_DAMAGE ||
            originalId == SPELL_EXORCISM || originalId == SPELL_HOLY_SHOCK_DAMAGE ||
            originalId == SPELL_HOLY_WORD_CHASTISE;
    }

    // `spellId` is the hit's spell, `originalId` OriginalOf(spellId), `taught` whether an enchant teaches it. The spell
    // itself and a taught spell that counts as it shatter; a helper spell (another enchant's copy of a hit) does not.
    constexpr bool Shatters(uint32 spellId, uint32 originalId, bool taught)
    {
        return IsShatterSpell(originalId) && (spellId == originalId || taught);
    }

    // A crit that kills its target removes the prism with the death (Unit::Kill) before the hit's proc runs. The
    // prism's removal by death is remembered per caster and enemy: the enemy and the game time it happened. The proc of
    // the same hit runs in the same world tick, so a match is the same enemy at the same game time.
    struct LostPrism
    {
        uint64 victim = 0;      // ObjectGuid raw value
        uint32 lostAtMs = 0;    // GameTime::GetGameTimeMS
    };

    constexpr bool IsSameKill(LostPrism const& lost, uint64 victim, uint32 nowMs)
    {
        return lost.victim && lost.victim == victim && lost.lostAtMs == nowMs;
    }

    // ---- the store (EnchantSnowblind.cpp; map threads share it, so it is locked) ----

    // The caster's prism on `victim` was removed by its death.
    void RememberLostPrism(uint64 caster, uint64 victim, uint32 nowMs);

    // Whether the killing hit on `victim` may still shatter the prism its death removed; `take` uses it up, so a
    // prism shatters once.
    bool FindLostPrism(uint64 caster, uint64 victim, uint32 nowMs, bool take);

    // The enchant went off: nothing is kept for the caster.
    void ForgetLostPrisms(uint64 caster);
}

#endif
