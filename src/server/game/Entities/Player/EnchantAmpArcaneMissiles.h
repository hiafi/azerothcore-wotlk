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

#ifndef AZEROTHCORE_ENCHANT_AMP_ARCANE_MISSILES_H
#define AZEROTHCORE_ENCHANT_AMP_ARCANE_MISSILES_H

// Custom: classless enchants W1, Focused Barrage (the Arcane Missiles amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3 (Arcane Missiles)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_arcane_missiles.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_arcane_missiles.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantAmpArcaneMissilesTest.cpp).

#include "Define.h"
#include <algorithm>

namespace MysticEnchants::AmpArcaneMissiles
{
    // apps/dbc-tools/lib/mystic_enchants_w1/amp_arcane_missiles.py
    enum Spells : uint32
    {
        SPELL_AMP_ARCANE_MISSILES_AURA = 226910,
        SPELL_AMP_ARCANE_MISSILES_BUFF = 226911,    // the visible stacks: +10% missile crit chance each
        SPELL_ARCANE_MISSILES          = 5143,      // the channel; Shadow Missiles 226321 counts as it
    };

    constexpr uint8 CLAUSE = 1;

    // A channel fires five missiles (also under Missile Barrage), so the last one has four before it.
    constexpr uint8 MAX_STACKS = 4;

    // The stacks a missile launches with: one per missile the same channel fired before it, up to MAX_STACKS. The
    // first missile has none.
    constexpr uint8 StacksBeforeMissile(uint32 missilesFired)
    {
        return uint8(std::min<uint32>(missilesFired, MAX_STACKS));
    }
}

#endif
