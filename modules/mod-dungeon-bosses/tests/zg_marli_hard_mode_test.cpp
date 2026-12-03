// Host tests for MarliHardModeLogic.h (Zul'Gurub D3H, Two bodies). STUB by WP-S0: the boss slot, the kill slot,
// the key and the slice against ZulGurubRework.h. WP-D3H owns this file from now on.
#include "../src/ZulGurub/MarliHardModeLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgMarliHardMode::kBossSlot == DATA_MARLI);
    CHECK(ZgMarliHardMode::kKillSlot == HardModeKillSlot(DATA_MARLI));
    CHECK(IsHardModeKillSlot(ZgMarliHardMode::kKillSlot));
    CHECK(HardModeBoss(ZgMarliHardMode::kKillSlot) == DATA_MARLI);
    CHECK(std::strcmp(ZgMarliHardMode::kKey, kHardModeKeys[ZgMarliHardMode::kKillSlot - kHardModeSlotBase]) == 0);
    CHECK(ZgMarliHardMode::kSpellSlice.first >= 215400u && ZgMarliHardMode::kSpellSlice.last <= 216399u);
    return Report("zg_marli_hard_mode_test");
}
