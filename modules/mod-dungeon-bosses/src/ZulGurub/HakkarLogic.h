/*
 * mod-dungeon-bosses, Zul'Gurub D10: Hakkar (14834), the pure, host-testable part (no engine headers;
 * tests/zg_hakkar_test.cpp). STUB by WP-S0: WP-D10 owns this file from now on and fills it (the spell ids of its
 * slice, its creature ids, its registry tags, text groups and tuning, `namespace Tune`; HANDOFF section 3.5 rules 1-40,
 * rule 12: health per player and every percent as `static constexpr` here).
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md lines 2593-2852 (Build spec 2819); HANDOFF section 3.7.10, sections
 * 3.5, 3.6, 3.8 and 7 with section 10.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_HAKKAR_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_HAKKAR_LOGIC_H

#include "ZulGurubRework.h"
#include <cstdint>

namespace ZgHakkar
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_HAKKAR;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_HAKKAR;
    char constexpr kKey[] = "hakkar";
    // The raid frame is bound in wave 2 (ZulGurubRework.h kSlotWave, behind kWave2Bound).
    std::uint32_t constexpr kWave = 2;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsHakkar;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesHakkar;
    // The hard mode (D10H, Aspects) keeps its own slice and ids in HakkarHardModeLogic.h.

    // TODO(WP-D10): the spec's health per player (normal, heroic); 0 leaves the template's health (the stub).
    std::uint32_t constexpr kHealthPerPlayer = 0;
    std::uint32_t constexpr kHeroicHealthPerPlayer = 0;
}

#endif
