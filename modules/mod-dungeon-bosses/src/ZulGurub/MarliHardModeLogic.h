/*
 * mod-dungeon-bosses, Zul'Gurub D3H: High Priestess Mar'li's hard mode, Two bodies (heroic only).
 * The pure, host-testable part (tests/zg_marli_hard_mode_test.cpp). STUB by WP-S0: WP-D3H owns this file from now
 * on.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md lines 1027-1272 ("Hard mode"); HANDOFF section 3.7.3, rule 32.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_MARLI_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_MARLI_HARD_MODE_LOGIC_H

#include "ZulGurubRework.h"
#include <cstdint>

namespace ZgMarliHardMode
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kBossSlot = ZulGurubRework::DATA_MARLI;
    std::uint32_t constexpr kKillSlot = ZulGurubRework::HardModeKillSlot(kBossSlot);
    char constexpr kKey[] = "marlihm";

    // Every spell of this WP sits in this slice (ZulGurubRework.h); its new creatures sit at the top of the boss's
    // range (ZulGurubRework::kCreaturesMarli).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsMarliHardMode;
}

#endif
