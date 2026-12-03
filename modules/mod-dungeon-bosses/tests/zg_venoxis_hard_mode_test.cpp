// Host tests for VenoxisHardModeLogic.h (Zul'Gurub D2H, Serenity). STUB by WP-S0: the boss slot, the kill slot,
// the key and the slice against ZulGurubRework.h. WP-D2H owns this file from now on.
#include "../src/ZulGurub/VenoxisHardModeLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgVenoxisHardMode::kBossSlot == DATA_VENOXIS);
    CHECK(ZgVenoxisHardMode::kKillSlot == HardModeKillSlot(DATA_VENOXIS));
    CHECK(IsHardModeKillSlot(ZgVenoxisHardMode::kKillSlot));
    CHECK(HardModeBoss(ZgVenoxisHardMode::kKillSlot) == DATA_VENOXIS);
    CHECK(std::strcmp(ZgVenoxisHardMode::kKey, kHardModeKeys[ZgVenoxisHardMode::kKillSlot - kHardModeSlotBase]) == 0);
    CHECK(ZgVenoxisHardMode::kSpellSlice.first >= 215400u && ZgVenoxisHardMode::kSpellSlice.last <= 216399u);
    return Report("zg_venoxis_hard_mode_test");
}
