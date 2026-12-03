// Host tests for JeklikLogic.h (Zul'Gurub D1, High Priestess Jeklik). STUB by WP-S0: the slot, the entry, the key, the
// slice and the creature range against ZulGurubRework.h. WP-D1 owns this file from now on (rule 30's beat tables,
// counts at 10 / 20 / 30 / 40, growth caps, picks).
#include "../src/ZulGurub/JeklikLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgJeklik::kSlot == DATA_JEKLIK);
    CHECK(ZgJeklik::kEntry == 14517u);
    CHECK(std::strcmp(ZgJeklik::kKey, kBossKeys[ZgJeklik::kSlot]) == 0);
    CHECK(ZgJeklik::kWave == kSlotWave[ZgJeklik::kSlot]);
    CHECK(ZgJeklik::kSpellSlice.first >= 215400u && ZgJeklik::kSpellSlice.last <= 216399u);
    CHECK(ZgJeklik::kSpellSlice.first <= ZgJeklik::kSpellSlice.last);
    CHECK(ZgJeklik::kCreatureRange.first >= 301400u && ZgJeklik::kCreatureRange.last <= 301519u);
    CHECK(!kCreaturesFramework.Contains(ZgJeklik::kCreatureRange.first));
    return Report("zg_jeklik_test");
}
