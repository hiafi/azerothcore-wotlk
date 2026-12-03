/*
 * mod-dungeon-bosses, Zul'Gurub D5H: High Priestess Arlokk's hard mode, Bethekk (heroic only).
 * The pure, host-testable part (tests/zg_arlokk_hard_mode_test.cpp). STUB by WP-S0: WP-D5H owns this file from now
 * on.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md lines 1532-1777 ("Hard mode"); HANDOFF section 3.7.5, rule 32.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_ARLOKK_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_ARLOKK_HARD_MODE_LOGIC_H

#include "ZulGurubRework.h"
#include <cstdint>

namespace ZgArlokkHardMode
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kBossSlot = ZulGurubRework::DATA_ARLOKK;
    std::uint32_t constexpr kKillSlot = ZulGurubRework::HardModeKillSlot(kBossSlot);
    char constexpr kKey[] = "arlokkhm";

    // Every spell of this WP sits in this slice (ZulGurubRework.h); its new creatures sit at the top of the boss's
    // range (ZulGurubRework::kCreaturesArlokk).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsArlokkHardMode;
}

#endif
