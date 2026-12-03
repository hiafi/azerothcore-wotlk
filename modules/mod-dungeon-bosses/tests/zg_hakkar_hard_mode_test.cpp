// Host tests for HakkarHardModeLogic.h (Zul'Gurub D10H, Aspects). STUB by WP-S0: the boss slot, the kill slot,
// the key and the slice against ZulGurubRework.h. WP-D10H owns this file from now on.
#include "../src/ZulGurub/HakkarHardModeLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgHakkarHardMode::kBossSlot == DATA_HAKKAR);
    CHECK(ZgHakkarHardMode::kKillSlot == HardModeKillSlot(DATA_HAKKAR));
    CHECK(IsHardModeKillSlot(ZgHakkarHardMode::kKillSlot));
    CHECK(HardModeBoss(ZgHakkarHardMode::kKillSlot) == DATA_HAKKAR);
    CHECK(std::strcmp(ZgHakkarHardMode::kKey, kHardModeKeys[ZgHakkarHardMode::kKillSlot - kHardModeSlotBase]) == 0);
    CHECK(ZgHakkarHardMode::kSpellSlice.first >= 215400u && ZgHakkarHardMode::kSpellSlice.last <= 216399u);
    return Report("zg_hakkar_hard_mode_test");
}
