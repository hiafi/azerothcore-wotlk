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

#ifndef AZEROTHCORE_ENCHANT_SEED_OF_LIFE_H
#define AZEROTHCORE_ENCHANT_SEED_OF_LIFE_H

// Custom: classless enchants W9, Seed of Life (Restoration Druid)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 4; binding: WP5 of
// classless-fusions.STAGE-W9-HANDOFF.md). The spells are apps/dbc-tools/source/world/mystic_enchants_seed_of_life.py,
// the scripts src/server/scripts/Custom/custom_enchant_seed_of_life.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantSeedOfLifeTest.cpp).

#include "Define.h"

class Unit;

namespace MysticEnchants::SeedOfLife
{
    // apps/dbc-tools/lib/mystic_enchants_w9/seed_of_life.py
    enum Spells : uint32
    {
        SPELL_SEED_OF_LIFE_AURA = 227960,
        SPELL_SEED_OF_LIFE_HOT  = 227961,   // the seed on an ally, up to 8 stacks (WP5 declares the row)
    };

    constexpr uint8 CLAUSE_PLANT = 1;   // ticks of Rejuvenation, Germination and Regrowth plant a seed
    constexpr uint8 CLAUSE_BLOOM = 2;   // Bloom takes allies with your seeds and spends them

    // Whether `target` has a Seed of Life of `druid`'s that Bloom may use: the seed is there and the Bloom clause is
    // active. Asked by Druid::IsBloomCarrier, for Bloom's own target and for each jump.
    bool IsBloomCarrier(Unit const* druid, Unit const* target);
}

#endif
