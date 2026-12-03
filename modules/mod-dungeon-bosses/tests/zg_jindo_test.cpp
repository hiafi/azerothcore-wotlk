// Host tests for JindoLogic.h (Zul'Gurub D9, Jin'do the Hexxer). STUB by WP-S0: the slot, the entry, the key, the
// slice and the creature range against ZulGurubRework.h. WP-D9 owns this file from now on (rule 30's beat tables,
// counts at 10 / 20 / 30 / 40, growth caps, picks).
#include "../src/ZulGurub/JindoLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgJindo::kSlot == DATA_JINDO);
    CHECK(ZgJindo::kEntry == 11380u);
    CHECK(std::strcmp(ZgJindo::kKey, kBossKeys[ZgJindo::kSlot]) == 0);
    CHECK(ZgJindo::kWave == kSlotWave[ZgJindo::kSlot]);
    CHECK(ZgJindo::kSpellSlice.first >= 215400u && ZgJindo::kSpellSlice.last <= 216399u);
    CHECK(ZgJindo::kSpellSlice.first <= ZgJindo::kSpellSlice.last);
    CHECK(ZgJindo::kCreatureRange.first >= 301400u && ZgJindo::kCreatureRange.last <= 301519u);
    CHECK(!kCreaturesFramework.Contains(ZgJindo::kCreatureRange.first));
    return Report("zg_jindo_test");
}
