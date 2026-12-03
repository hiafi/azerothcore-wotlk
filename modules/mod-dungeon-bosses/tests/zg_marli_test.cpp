// Host tests for MarliLogic.h (Zul'Gurub D3, High Priestess Mar'li). STUB by WP-S0: the slot, the entry, the key, the
// slice and the creature range against ZulGurubRework.h. WP-D3 owns this file from now on (rule 30's beat tables,
// counts at 10 / 20 / 30 / 40, growth caps, picks).
#include "../src/ZulGurub/MarliLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgMarli::kSlot == DATA_MARLI);
    CHECK(ZgMarli::kEntry == 14510u);
    CHECK(std::strcmp(ZgMarli::kKey, kBossKeys[ZgMarli::kSlot]) == 0);
    CHECK(ZgMarli::kWave == kSlotWave[ZgMarli::kSlot]);
    CHECK(ZgMarli::kSpellSlice.first >= 215400u && ZgMarli::kSpellSlice.last <= 216399u);
    CHECK(ZgMarli::kSpellSlice.first <= ZgMarli::kSpellSlice.last);
    CHECK(ZgMarli::kCreatureRange.first >= 301400u && ZgMarli::kCreatureRange.last <= 301519u);
    CHECK(!kCreaturesFramework.Contains(ZgMarli::kCreatureRange.first));
    return Report("zg_marli_test");
}
