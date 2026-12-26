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

#ifndef AZEROTHCORE_ENCHANT_RIGHTEOUS_FLAMES_H
#define AZEROTHCORE_ENCHANT_RIGHTEOUS_FLAMES_H

// Custom: classless enchants W3, Righteous Flames (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 4, Righteous Flames). The spells are apps/dbc-tools/source/world/mystic_enchants_righteous_flames.py, the
// scripts src/server/scripts/Custom/custom_enchant_righteous_flames.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantRighteousFlamesTest.cpp).

#include "Define.h"
#include <algorithm>
#include <cstddef>

class Unit;

namespace MysticEnchants::RighteousFlames
{
    // apps/dbc-tools/lib/mystic_enchants_w3/righteous_flames.py
    enum Spells : uint32
    {
        SPELL_RIGHTEOUS_FLAMES_AURA = 226800,   // the slotted enchant; its proc row is every finished Fire or Holy cast
        SPELL_RIGHTEOUS_FLAMES_BUFF = 226801,   // the visible stacks
        SPELL_RIGHTEOUS_BLAZE       = 226802,   // the spend: Fire + Holy damage, 80% of spell power
        SPELL_HOLY_FIRE             = 14914,
        SPELL_FUEGO                 = 226442,   // Warden of Demonreach's taught Fire bolt (family 0)
    };

    constexpr uint8 CLAUSE = 1;

    constexpr uint8 MAX_STACKS = 5;
    constexpr int32 EXTEND_MS = 1000;           // per Fire cast, no cap (STAGE-W3: a recast of Holy Fire resets it)
    constexpr float BLAZE_RADIUS = 8.0f;
    constexpr std::size_t BLAZE_EXTRA_TARGETS = 5;

    // SpellFamilyNames and SPELL_SCHOOL_MASK_FIRE (SharedDefines.h), kept plain so the rules need no world headers.
    constexpr uint32 FAMILY_MAGE = 3;
    constexpr uint32 FAMILY_WARLOCK = 5;
    constexpr uint32 SCHOOL_MASK_FIRE = 0x4;

    // ---- pure rules ----

    // Whether a finished, non-triggered cast of `spellId` builds: a mage or warlock spell (or Fuego, taught by Warden of
    // Demonreach) with Fire in its school (Chaos Bolt and Hand of Gul'dan count), a base cast time in its Spell.dbc row
    // and no channel. The base cast time, not the cast's own: a Pyroblast Hot Streak made instant, a Backlash Immolate
    // or a Molten Core Soul Fire still counts (Fire and Brimstone's rule); an instant spell (Fire Blast, Living Bomb,
    // Conflagrate) never does.
    constexpr bool IsFireBuilder(uint32 spellId, uint32 family, uint32 schoolMask, int32 baseCastMs, bool channeled)
    {
        return (schoolMask & SCHOOL_MASK_FIRE) && baseCastMs > 0 && !channeled &&
               (family == FAMILY_MAGE || family == FAMILY_WARLOCK || spellId == SPELL_FUEGO);
    }

    // Whether a Holy Fire cast (`original` is OriginalOf of its id) with `stacks` of Righteous Flames spends them.
    constexpr bool Spends(uint32 original, uint8 stacks)
    {
        return original == SPELL_HOLY_FIRE && stacks >= MAX_STACKS;
    }

    // Holy Fire's duration and maximum after one extension.
    constexpr int32 Extended(int32 ms)
    {
        return std::max(ms, 0) + EXTEND_MS;
    }

    // How many of the `found` enemies near the target the blaze also hits.
    constexpr std::size_t BlazeExtraCount(std::size_t found)
    {
        return std::min(found, BLAZE_EXTRA_TARGETS);
    }

    // ---- the world side (EnchantRighteousFlames.cpp) ----

    // The enchant came off: the stacks go.
    void Clear(Unit* unit);
}

#endif
