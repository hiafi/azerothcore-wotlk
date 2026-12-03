/*
 * mod-dungeon-bosses, Zul'Gurub D1: High Priestess Jeklik (14517), the pure, host-testable part (no engine headers;
 * tests/zg_jeklik_test.cpp). STUB by WP-S0: WP-D1 owns this file from now on and fills it (the spell ids of its
 * slice, its creature ids, its registry tags, text groups and tuning, `namespace Tune`; HANDOFF section 3.5 rules 1-40,
 * rule 12: health per player and every percent as `static constexpr` here).
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md lines 546-783 (Build spec 756); HANDOFF section 3.7.1, sections
 * 3.5, 3.6, 3.8 and 7 with section 10.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_JEKLIK_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_JEKLIK_LOGIC_H

#include "ZulGurubRework.h"
#include <cstdint>

namespace ZgJeklik
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_JEKLIK;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_JEKLIK;
    char constexpr kKey[] = "jeklik";
    // The raid frame is bound in wave 1 (ZulGurubRework.h kSlotWave).
    std::uint32_t constexpr kWave = 1;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsJeklik;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesJeklik;
    // The hard mode (D1H, The low flight) keeps its own slice and ids in JeklikHardModeLogic.h.

    // TODO(WP-D1): the spec's health per player (normal, heroic); 0 leaves the template's health (the stub).
    std::uint32_t constexpr kHealthPerPlayer = 0;
    std::uint32_t constexpr kHeroicHealthPerPlayer = 0;
}

#endif
