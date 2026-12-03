/*
 * mod-dungeon-bosses, Zul'Gurub D10H: Hakkar's hard mode, Aspects (heroic only).
 * The pure, host-testable part (tests/zg_hakkar_hard_mode_test.cpp). STUB by WP-S0: WP-D10H owns this file from now
 * on.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md lines 2593-2852 ("Hard mode"); HANDOFF section 3.7.10, rule 32.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_HAKKAR_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_HAKKAR_HARD_MODE_LOGIC_H

#include "ZulGurubRework.h"
#include <cstdint>

namespace ZgHakkarHardMode
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kBossSlot = ZulGurubRework::DATA_HAKKAR;
    std::uint32_t constexpr kKillSlot = ZulGurubRework::HardModeKillSlot(kBossSlot);
    char constexpr kKey[] = "hakkarhm";

    // Every spell of this WP sits in this slice (ZulGurubRework.h); its new creatures sit at the top of the boss's
    // range (ZulGurubRework::kCreaturesHakkar).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsHakkarHardMode;
}

#endif
