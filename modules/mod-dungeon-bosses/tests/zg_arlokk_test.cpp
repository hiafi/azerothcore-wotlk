// Host tests for ArlokkLogic.h (Zul'Gurub D5, High Priestess Arlokk). STUB by WP-S0: the slot, the entry, the key, the
// slice and the creature range against ZulGurubRework.h. WP-D5 owns this file from now on (rule 30's beat tables,
// counts at 10 / 20 / 30 / 40, growth caps, picks).
#include "../src/ZulGurub/ArlokkLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgArlokk::kSlot == DATA_ARLOKK);
    CHECK(ZgArlokk::kEntry == 14515u);
    CHECK(std::strcmp(ZgArlokk::kKey, kBossKeys[ZgArlokk::kSlot]) == 0);
    CHECK(ZgArlokk::kWave == kSlotWave[ZgArlokk::kSlot]);
    CHECK(ZgArlokk::kSpellSlice.first >= 215400u && ZgArlokk::kSpellSlice.last <= 216399u);
    CHECK(ZgArlokk::kSpellSlice.first <= ZgArlokk::kSpellSlice.last);
    CHECK(ZgArlokk::kCreatureRange.first >= 301400u && ZgArlokk::kCreatureRange.last <= 301519u);
    CHECK(!kCreaturesFramework.Contains(ZgArlokk::kCreatureRange.first));
    return Report("zg_arlokk_test");
}
