// Host tests for ArlokkHardModeLogic.h (Zul'Gurub D5H, Bethekk). STUB by WP-S0: the boss slot, the kill slot,
// the key and the slice against ZulGurubRework.h. WP-D5H owns this file from now on.
#include "../src/ZulGurub/ArlokkHardModeLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgArlokkHardMode::kBossSlot == DATA_ARLOKK);
    CHECK(ZgArlokkHardMode::kKillSlot == HardModeKillSlot(DATA_ARLOKK));
    CHECK(IsHardModeKillSlot(ZgArlokkHardMode::kKillSlot));
    CHECK(HardModeBoss(ZgArlokkHardMode::kKillSlot) == DATA_ARLOKK);
    CHECK(std::strcmp(ZgArlokkHardMode::kKey, kHardModeKeys[ZgArlokkHardMode::kKillSlot - kHardModeSlotBase]) == 0);
    CHECK(ZgArlokkHardMode::kSpellSlice.first >= 215400u && ZgArlokkHardMode::kSpellSlice.last <= 216399u);
    return Report("zg_arlokk_hard_mode_test");
}
