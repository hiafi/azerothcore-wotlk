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
#include <algorithm>

class SpellInfo;
class Unit;

namespace MysticEnchants::SeedOfLife
{
    // apps/dbc-tools/lib/mystic_enchants_w9/seed_of_life.py
    enum Spells : uint32
    {
        SPELL_SEED_OF_LIFE_AURA = 227960,
        SPELL_SEED_OF_LIFE_HOT  = 227961,   // the seed on an ally, up to 8 stacks
    };

    constexpr uint8 CLAUSE_PLANT = 1;   // ticks of Rejuvenation, Germination and Regrowth plant a seed
    constexpr uint8 CLAUSE_BLOOM = 2;   // Bloom takes allies with your seeds and spends them

    // How far the seeds are looked for when the enchant comes off: the range of an update around a player.
    constexpr float CLEAR_RANGE = 100.0f;

    // ---- pure rules ----

    // Bloom's heal on a target with `seeds` of the druid's seeds: `pctPerSeed` percent more for each.
    constexpr int32 BloomHeal(int32 heal, uint8 seeds, int32 pctPerSeed)
    {
        if (heal <= 0 || pctPerSeed <= 0)
            return heal;

        return int32(std::min<int64>(int64(heal) * (100 + int64(seeds) * pctPerSeed) / 100, 0x7FFFFFFF));
    }

    // What the seeds spent on one target take off Bloom's cooldown. No cap (user ruling).
    constexpr uint32 CooldownCutMs(uint8 seeds, int32 secondsPerSeed)
    {
        return secondsPerSeed > 0 ? uint32(seeds) * uint32(secondsPerSeed) * 1000 : 0;
    }

    // ---- the world side (EnchantSeedOfLife.cpp) ----

    // Whether `target` has a Seed of Life of `druid`'s that Bloom may use: the seed is there and the Bloom clause is
    // active. Asked by Druid::IsBloomCarrier, for Bloom's own target and for each jump.
    bool IsBloomCarrier(Unit const* druid, Unit const* target);

    // The seeds of `druid`'s that a Bloom landing on `target` may use now, 0 without the Bloom clause.
    uint8 SeedsForBloom(Unit const* druid, Unit const* target);

    // `heal` of `druid`'s Bloom raised for `seeds`.
    int32 RaiseBloom(Unit const* druid, int32 heal, uint8 seeds);

    // Takes `druid`'s seeds off `target` and the `seeds` counted at the hit off Bloom's cooldown.
    void SpendSeeds(Unit* druid, Unit* target, uint8 seeds);

    // The enchant came off: no seed of `druid`'s stays on those nearby. One further away runs out by itself.
    void RemoveSeeds(Unit* druid);

    // Whose Harmony a direct heal gets, for spell_dru_harmony_direct: `caster`, except for a Bloom jump. An ally
    // launches that one for the druid (`originalCaster`), so without this it asks the ally. Only while the druid's
    // Bloom clause is active: everyone else's jumps stay as they are.
    Unit* HarmonyCaster(SpellInfo const* spellInfo, Unit* caster, Unit* originalCaster);
}

#endif
