/*
 * mod-dungeon-bosses, Zul'Gurub D2: High Priest Venoxis (14507), the pure, host-testable part (no engine headers;
 * tests/zg_venoxis_test.cpp). STUB by WP-S0: WP-D2 owns this file from now on and fills it (the spell ids of its
 * slice, its creature ids, its registry tags, text groups and tuning, `namespace Tune`; HANDOFF section 3.5 rules 1-40,
 * rule 12: health per player and every percent as `static constexpr` here).
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md lines 784-1026 (Build spec 999); HANDOFF section 3.7.2, sections
 * 3.5, 3.6, 3.8 and 7 with section 10.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_VENOXIS_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_VENOXIS_LOGIC_H

#include "ZulGurubRework.h"
#include <cstdint>

namespace ZgVenoxis
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_VENOXIS;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_VENOXIS;
    char constexpr kKey[] = "venoxis";
    // The raid frame is bound in wave 1 (ZulGurubRework.h kSlotWave).
    std::uint32_t constexpr kWave = 1;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsVenoxis;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesVenoxis;
    // The hard mode (D2H, Serenity) keeps its own slice and ids in VenoxisHardModeLogic.h.

    // TODO(WP-D2): the spec's health per player (normal, heroic); 0 leaves the template's health (the stub).
    std::uint32_t constexpr kHealthPerPlayer = 0;
    std::uint32_t constexpr kHeroicHealthPerPlayer = 0;
}

#endif
