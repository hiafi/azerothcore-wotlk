// Host tests for ThekalLogic.h (Zul'Gurub D4, High Priest Thekal). STUB by WP-S0: the slot, the entry, the key, the
// slice and the creature range against ZulGurubRework.h. WP-D4 owns this file from now on (rule 30's beat tables,
// counts at 10 / 20 / 30 / 40, growth caps, picks).
#include "../src/ZulGurub/ThekalLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgThekal::kSlot == DATA_THEKAL);
    CHECK(ZgThekal::kEntry == 14509u);
    CHECK(std::strcmp(ZgThekal::kKey, kBossKeys[ZgThekal::kSlot]) == 0);
    CHECK(ZgThekal::kWave == kSlotWave[ZgThekal::kSlot]);
    CHECK(ZgThekal::kSpellSlice.first >= 215400u && ZgThekal::kSpellSlice.last <= 216399u);
    CHECK(ZgThekal::kSpellSlice.first <= ZgThekal::kSpellSlice.last);
    CHECK(ZgThekal::kCreatureRange.first >= 301400u && ZgThekal::kCreatureRange.last <= 301519u);
    CHECK(!kCreaturesFramework.Contains(ZgThekal::kCreatureRange.first));
    return Report("zg_thekal_test");
}
