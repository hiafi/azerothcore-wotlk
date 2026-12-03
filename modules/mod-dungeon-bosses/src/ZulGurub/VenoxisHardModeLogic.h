/*
 * mod-dungeon-bosses, Zul'Gurub D2H: High Priest Venoxis's hard mode, Serenity (heroic only).
 * The pure, host-testable part (tests/zg_venoxis_hard_mode_test.cpp). STUB by WP-S0: WP-D2H owns this file from now
 * on.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md lines 784-1026 ("Hard mode"); HANDOFF section 3.7.2, rule 32.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_VENOXIS_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_VENOXIS_HARD_MODE_LOGIC_H

#include "ZulGurubRework.h"
#include <cstdint>

namespace ZgVenoxisHardMode
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kBossSlot = ZulGurubRework::DATA_VENOXIS;
    std::uint32_t constexpr kKillSlot = ZulGurubRework::HardModeKillSlot(kBossSlot);
    char constexpr kKey[] = "venoxishm";

    // Every spell of this WP sits in this slice (ZulGurubRework.h); its new creatures sit at the top of the boss's
    // range (ZulGurubRework::kCreaturesVenoxis).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsVenoxisHardMode;
}

#endif
