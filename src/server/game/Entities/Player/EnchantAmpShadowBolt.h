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

#ifndef AZEROTHCORE_ENCHANT_AMP_SHADOW_BOLT_H
#define AZEROTHCORE_ENCHANT_AMP_SHADOW_BOLT_H

// Custom: classless enchants W1, Relentless Shadow (the Shadow Bolt amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3 (Shadow Bolt)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_shadow_bolt.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_shadow_bolt.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantAmpShadowBoltTest.cpp).

#include "Define.h"
#include <algorithm>

namespace MysticEnchants::AmpShadowBolt
{
    // apps/dbc-tools/lib/mystic_enchants_w1/amp_shadow_bolt.py
    enum Spells : uint32
    {
        SPELL_AMP_SHADOW_BOLT_AURA = 226900,
        SPELL_AMP_SHADOW_BOLT_BUFF = 226901,    // the visible stacks: 5, 30 s, renewed by each Shadow Bolt
        SPELL_SHADOW_BOLT          = 686,       // the player's; no copy of it exists (census W1-A section 9)
    };

    constexpr uint8 CLAUSE = 1;

    constexpr int32 PCT_PER_STACK = 5;
    constexpr uint8 MAX_STACKS = 5;

    // ---- pure rules ----

    // The bonus of a Shadow Bolt hitting `sameTarget` (the target of the caster's last Shadow Bolt) while the caster
    // holds `stacks`. A bolt on another target gets nothing: the stacks were for the old one.
    constexpr int32 BonusPct(uint8 stacks, bool sameTarget)
    {
        return sameTarget ? PCT_PER_STACK * int32(std::min(stacks, MAX_STACKS)) : 0;
    }

    // The stacks after that bolt has hit: one more on the same target, up to the cap; another target starts over with
    // this bolt as the first of its row.
    constexpr uint8 NextStacks(uint8 stacks, bool sameTarget)
    {
        return sameTarget ? std::min<uint8>(uint8(stacks + 1), MAX_STACKS) : 1;
    }
}

#endif
