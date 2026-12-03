// Host tests for VenoxisLogic.h (Zul'Gurub D2, High Priest Venoxis). STUB by WP-S0: the slot, the entry, the key, the
// slice and the creature range against ZulGurubRework.h. WP-D2 owns this file from now on (rule 30's beat tables,
// counts at 10 / 20 / 30 / 40, growth caps, picks).
#include "../src/ZulGurub/VenoxisLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgVenoxis::kSlot == DATA_VENOXIS);
    CHECK(ZgVenoxis::kEntry == 14507u);
    CHECK(std::strcmp(ZgVenoxis::kKey, kBossKeys[ZgVenoxis::kSlot]) == 0);
    CHECK(ZgVenoxis::kWave == kSlotWave[ZgVenoxis::kSlot]);
    CHECK(ZgVenoxis::kSpellSlice.first >= 215400u && ZgVenoxis::kSpellSlice.last <= 216399u);
    CHECK(ZgVenoxis::kSpellSlice.first <= ZgVenoxis::kSpellSlice.last);
    CHECK(ZgVenoxis::kCreatureRange.first >= 301400u && ZgVenoxis::kCreatureRange.last <= 301519u);
    CHECK(!kCreaturesFramework.Contains(ZgVenoxis::kCreatureRange.first));
    return Report("zg_venoxis_test");
}
