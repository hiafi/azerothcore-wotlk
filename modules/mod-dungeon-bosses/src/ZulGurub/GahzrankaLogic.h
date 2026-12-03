/*
 * mod-dungeon-bosses, Zul'Gurub D7: Gahz'ranka (15114), the pure, host-testable part (no engine headers;
 * tests/zg_gahzranka_test.cpp). STUB by WP-S0: WP-D7 owns this file from now on and fills it (the spell ids of its
 * slice, its creature ids, its registry tags, text groups and tuning, `namespace Tune`; HANDOFF section 3.5 rules 1-40,
 * rule 12: health per player and every percent as `static constexpr` here).
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md lines 1997-2188 (Build spec 2164); HANDOFF section 3.7.7, sections
 * 3.5, 3.6, 3.8 and 7 with section 10.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_GAHZRANKA_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_GAHZRANKA_LOGIC_H

#include "ZulGurubRework.h"
#include <cstdint>

namespace ZgGahzranka
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_GAHZRANKA;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_GAHZRANKA;
    char constexpr kKey[] = "gahzranka";
    // The raid frame is bound in wave 2 (ZulGurubRework.h kSlotWave, behind kWave2Bound).
    std::uint32_t constexpr kWave = 2;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsGahzranka;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesGahzranka;

    // TODO(WP-D7): the spec's health per player (normal, heroic); 0 leaves the template's health (the stub).
    std::uint32_t constexpr kHealthPerPlayer = 0;
    std::uint32_t constexpr kHeroicHealthPerPlayer = 0;
}

#endif
