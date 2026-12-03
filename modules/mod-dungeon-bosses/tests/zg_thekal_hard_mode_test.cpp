// Host tests for ThekalHardModeLogic.h (Zul'Gurub D4H, Tigers). STUB by WP-S0: the boss slot, the kill slot,
// the key and the slice against ZulGurubRework.h. WP-D4H owns this file from now on.
#include "../src/ZulGurub/ThekalHardModeLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgThekalHardMode::kBossSlot == DATA_THEKAL);
    CHECK(ZgThekalHardMode::kKillSlot == HardModeKillSlot(DATA_THEKAL));
    CHECK(IsHardModeKillSlot(ZgThekalHardMode::kKillSlot));
    CHECK(HardModeBoss(ZgThekalHardMode::kKillSlot) == DATA_THEKAL);
    CHECK(std::strcmp(ZgThekalHardMode::kKey, kHardModeKeys[ZgThekalHardMode::kKillSlot - kHardModeSlotBase]) == 0);
    CHECK(ZgThekalHardMode::kSpellSlice.first >= 215400u && ZgThekalHardMode::kSpellSlice.last <= 216399u);
    return Report("zg_thekal_hard_mode_test");
}
