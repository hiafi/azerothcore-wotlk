// Host tests for HakkarLogic.h (Zul'Gurub D10, Hakkar). STUB by WP-S0: the slot, the entry, the key, the
// slice and the creature range against ZulGurubRework.h. WP-D10 owns this file from now on (rule 30's beat tables,
// counts at 10 / 20 / 30 / 40, growth caps, picks).
#include "../src/ZulGurub/HakkarLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgHakkar::kSlot == DATA_HAKKAR);
    CHECK(ZgHakkar::kEntry == 14834u);
    CHECK(std::strcmp(ZgHakkar::kKey, kBossKeys[ZgHakkar::kSlot]) == 0);
    CHECK(ZgHakkar::kWave == kSlotWave[ZgHakkar::kSlot]);
    CHECK(ZgHakkar::kSpellSlice.first >= 215400u && ZgHakkar::kSpellSlice.last <= 216399u);
    CHECK(ZgHakkar::kSpellSlice.first <= ZgHakkar::kSpellSlice.last);
    CHECK(ZgHakkar::kCreatureRange.first >= 301400u && ZgHakkar::kCreatureRange.last <= 301519u);
    CHECK(!kCreaturesFramework.Contains(ZgHakkar::kCreatureRange.first));
    return Report("zg_hakkar_test");
}
