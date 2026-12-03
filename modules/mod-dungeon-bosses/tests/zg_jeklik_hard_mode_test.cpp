// Host tests for JeklikHardModeLogic.h (Zul'Gurub D1H, The low flight). STUB by WP-S0: the boss slot, the kill slot,
// the key and the slice against ZulGurubRework.h. WP-D1H owns this file from now on.
#include "../src/ZulGurub/JeklikHardModeLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgJeklikHardMode::kBossSlot == DATA_JEKLIK);
    CHECK(ZgJeklikHardMode::kKillSlot == HardModeKillSlot(DATA_JEKLIK));
    CHECK(IsHardModeKillSlot(ZgJeklikHardMode::kKillSlot));
    CHECK(HardModeBoss(ZgJeklikHardMode::kKillSlot) == DATA_JEKLIK);
    CHECK(std::strcmp(ZgJeklikHardMode::kKey, kHardModeKeys[ZgJeklikHardMode::kKillSlot - kHardModeSlotBase]) == 0);
    CHECK(ZgJeklikHardMode::kSpellSlice.first >= 215400u && ZgJeklikHardMode::kSpellSlice.last <= 216399u);
    return Report("zg_jeklik_hard_mode_test");
}
