/*
 * mod-dungeon-bosses, Zul'Gurub D1H: High Priestess Jeklik's hard mode, The low flight (heroic only).
 * The pure, host-testable part (tests/zg_jeklik_hard_mode_test.cpp). STUB by WP-S0: WP-D1H owns this file from now
 * on.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md lines 546-783 ("Hard mode"); HANDOFF section 3.7.1, rule 32.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_JEKLIK_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_JEKLIK_HARD_MODE_LOGIC_H

#include "ZulGurubRework.h"
#include <cstdint>

namespace ZgJeklikHardMode
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kBossSlot = ZulGurubRework::DATA_JEKLIK;
    std::uint32_t constexpr kKillSlot = ZulGurubRework::HardModeKillSlot(kBossSlot);
    char constexpr kKey[] = "jeklikhm";

    // Every spell of this WP sits in this slice (ZulGurubRework.h); its new creatures sit at the top of the boss's
    // range (ZulGurubRework::kCreaturesJeklik).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsJeklikHardMode;
}

#endif
