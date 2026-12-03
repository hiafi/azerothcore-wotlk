/*
 * mod-dungeon-bosses, Zul'Gurub D9: Jin'do the Hexxer (11380), the pure, host-testable part (no engine headers;
 * tests/zg_jindo_test.cpp). STUB by WP-S0: WP-D9 owns this file from now on and fills it (the spell ids of its
 * slice, its creature ids, its registry tags, text groups and tuning, `namespace Tune`; HANDOFF section 3.5 rules 1-40,
 * rule 12: health per player and every percent as `static constexpr` here).
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md lines 2399-2592 (Build spec 2567); HANDOFF section 3.7.9, sections
 * 3.5, 3.6, 3.8 and 7 with section 10.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_JINDO_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_JINDO_LOGIC_H

#include "ZulGurubRework.h"
#include <cstdint>

namespace ZgJindo
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_JINDO;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_JINDO;
    char constexpr kKey[] = "jindo";
    // The raid frame is bound in wave 2 (ZulGurubRework.h kSlotWave, behind kWave2Bound).
    std::uint32_t constexpr kWave = 2;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsJindo;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesJindo;

    // TODO(WP-D9): the spec's health per player (normal, heroic); 0 leaves the template's health (the stub).
    std::uint32_t constexpr kHealthPerPlayer = 0;
    std::uint32_t constexpr kHeroicHealthPerPlayer = 0;
}

#endif
