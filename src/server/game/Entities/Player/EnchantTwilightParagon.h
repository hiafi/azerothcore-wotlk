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

#ifndef AZEROTHCORE_ENCHANT_TWILIGHT_PARAGON_H
#define AZEROTHCORE_ENCHANT_TWILIGHT_PARAGON_H

// Custom: classless enchants W2, Twilight Paragon (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 4, Twilight Paragon). The spells are apps/dbc-tools/source/world/mystic_enchants_twilight_paragon.py, the
// scripts src/server/scripts/Custom/custom_enchant_twilight_paragon.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantTwilightParagonTest.cpp).

#include "Define.h"
#include <algorithm>

class Unit;

namespace MysticEnchants::TwilightParagon
{
    // apps/dbc-tools/lib/mystic_enchants_w2/twilight_paragon.py
    enum Spells : uint32
    {
        SPELL_TWILIGHT_PARAGON_AURA = 226680,   // the slotted enchant; its removal takes both buffs away
        SPELL_PARAGON_ENGINE_AURA   = 226681,   // clause 1: the builders' and Exorcism's proc
        SPELL_PARAGON_OF_LIGHT      = 226682,   // the visible stacks
        SPELL_PARAGON_OF_DARKNESS   = 226683,   // clause 2: the visible window
        SPELL_TWILIGHT_EXORCISM     = 226684,   // Exorcism's extra Shadow + Holy hit; effect 2's value = stacks spent
        SPELL_TWILIGHT_FLAY         = 226685,   // a Mind Flay tick's extra Shadow + Holy hit
        SPELL_TWILIGHT_SEAR         = 226686,   // a Mind Sear tick's extra Shadow + Holy hit
        SPELL_SMITE                 = 585,
        SPELL_HOLY_FIRE             = 14914,
        SPELL_PENANCE_BOLT          = 47666,    // Penance's damage bolt (the cast is 47540)
        SPELL_EXORCISM              = 879,
        SPELL_MIND_FLAY_TICK        = 58381,    // Mind Flay's damage tick (the channel is 15407)
        SPELL_MIND_SEAR_TICK        = 49821,    // Mind Sear's damage tick (the channel is 48045)
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_LIGHT    = 1,    // the builders stack Paragon of Light; Exorcism spends it for extra damage
        CLAUSE_DARKNESS = 2,    // the spend also opens Paragon of Darkness for the Mind Flay and Mind Sear ticks
    };

    constexpr uint8 LIGHT_MAX_STACKS = 10;
    constexpr uint32 DARKNESS_MS_PER_STACK = 1000;
    constexpr uint32 DARKNESS_BONUS_PCT = 30;   // in the data: the extra hits' potency is 30% of the tick's

    // ---- pure rules ----

    // Whether a direct hit of `spellId` (already mapped through OriginalOf) adds a stack of Paragon of Light.
    constexpr bool BuildsLight(uint32 spellId)
    {
        return spellId == SPELL_SMITE || spellId == SPELL_HOLY_FIRE || spellId == SPELL_PENANCE_BOLT;
    }

    // Whether a hit of `spellId` (already mapped through OriginalOf) spends the stacks.
    constexpr bool SpendsLight(uint32 spellId)
    {
        return spellId == SPELL_EXORCISM;
    }

    // Whether a hit of `spellId` (already mapped through OriginalOf) counts though its cast was triggered. Only
    // Penance's bolt, which the channel always triggers; a triggered copy of the other spells counts for nothing.
    constexpr bool CountsWhenTriggered(uint32 spellId)
    {
        return spellId == SPELL_PENANCE_BOLT;
    }

    // Whether a hit of `spellId` (mapped through OriginalOf) with a triggered cast (`triggered`) builds or spends.
    constexpr bool Counts(uint32 spellId, bool triggered)
    {
        return (BuildsLight(spellId) || SpendsLight(spellId)) && (!triggered || CountsWhenTriggered(spellId));
    }

    // The stacks Twilight Exorcism multiplies its hit by, from the value passed in its effect 2 (at least 1, at most
    // LIGHT_MAX_STACKS).
    constexpr uint8 SpentStacks(int32 passed)
    {
        return uint8(std::clamp<int32>(passed, 1, LIGHT_MAX_STACKS));
    }

    // Paragon of Darkness's time left after a spend of `stacks` while `remainingMs` of it is left: 1 sec per stack,
    // never shorter than what is left.
    constexpr uint32 DarknessDurationMs(uint8 stacks, uint32 remainingMs)
    {
        return std::max(DARKNESS_MS_PER_STACK * std::min<uint32>(stacks, LIGHT_MAX_STACKS), remainingMs);
    }

    // The extra hit a tick of `spellId` (mapped through OriginalOf) casts during Paragon of Darkness, or 0.
    constexpr uint32 DarknessHitOf(uint32 spellId)
    {
        switch (spellId)
        {
            case SPELL_MIND_FLAY_TICK:
                return SPELL_TWILIGHT_FLAY;
            case SPELL_MIND_SEAR_TICK:
                return SPELL_TWILIGHT_SEAR;
            default:
                return 0;
        }
    }

    // Whether a tick of `spellId` (mapped through OriginalOf) gives its extra hit only to the one enemy it hits that is
    // nearest the channel target, not to each enemy it hits. Mind Sear: it never hits its channel target, so its "main
    // target" is the nearest enemy to it, one extra hit per tick. Mind Flay's tick hits only its target anyway.
    constexpr bool DarknessHitsNearestOnly(uint32 spellId)
    {
        return spellId == SPELL_MIND_SEAR_TICK;
    }

    // ---- the world side (EnchantTwilightParagon.cpp) ----

    // A Smite, Holy Fire or Penance direct hit of `caster`: one more stack of Paragon of Light.
    void AddLight(Unit* caster);

    // An Exorcism of `caster` hit `target`: spends every stack, for the extra hit (clause 1) and Paragon of Darkness
    // (clause 2).
    void SpendLight(Unit* caster, Unit* target);

    // A tick of `tickSpellId` (mapped through OriginalOf) of `caster` hit `target`: the extra hit during Paragon of
    // Darkness.
    void OnDarknessTick(Unit* caster, Unit* target, uint32 tickSpellId);

    // The enchant came off: both buffs go.
    void Clear(Unit* unit);
}

#endif
