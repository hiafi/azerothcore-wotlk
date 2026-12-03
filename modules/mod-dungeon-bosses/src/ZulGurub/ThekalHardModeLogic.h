/*
 * mod-dungeon-bosses, Zul'Gurub D4H: High Priest Thekal's hard mode, Tigers (heroic only).
 * The pure, host-testable part (tests/zg_thekal_hard_mode_test.cpp). STUB by WP-S0: WP-D4H owns this file from now
 * on.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md lines 1273-1531 ("Hard mode"); HANDOFF section 3.7.4, rule 32.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_THEKAL_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_THEKAL_HARD_MODE_LOGIC_H

#include "ZulGurubRework.h"
#include <cstdint>

namespace ZgThekalHardMode
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kBossSlot = ZulGurubRework::DATA_THEKAL;
    std::uint32_t constexpr kKillSlot = ZulGurubRework::HardModeKillSlot(kBossSlot);
    char constexpr kKey[] = "thekalhm";

    // Every spell of this WP sits in this slice (ZulGurubRework.h); its new creatures sit at the top of the boss's
    // range (ZulGurubRework::kCreaturesThekal).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsThekalHardMode;
}

#endif
