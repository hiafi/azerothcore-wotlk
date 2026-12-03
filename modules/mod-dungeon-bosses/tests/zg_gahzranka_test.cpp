// Host tests for GahzrankaLogic.h (Zul'Gurub D7, Gahz'ranka). STUB by WP-S0: the slot, the entry, the key, the
// slice and the creature range against ZulGurubRework.h. WP-D7 owns this file from now on (rule 30's beat tables,
// counts at 10 / 20 / 30 / 40, growth caps, picks).
#include "../src/ZulGurub/GahzrankaLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgGahzranka::kSlot == DATA_GAHZRANKA);
    CHECK(ZgGahzranka::kEntry == 15114u);
    CHECK(std::strcmp(ZgGahzranka::kKey, kBossKeys[ZgGahzranka::kSlot]) == 0);
    CHECK(ZgGahzranka::kWave == kSlotWave[ZgGahzranka::kSlot]);
    CHECK(ZgGahzranka::kSpellSlice.first >= 215400u && ZgGahzranka::kSpellSlice.last <= 216399u);
    CHECK(ZgGahzranka::kSpellSlice.first <= ZgGahzranka::kSpellSlice.last);
    CHECK(ZgGahzranka::kCreatureRange.first >= 301400u && ZgGahzranka::kCreatureRange.last <= 301519u);
    CHECK(!kCreaturesFramework.Contains(ZgGahzranka::kCreatureRange.first));
    return Report("zg_gahzranka_test");
}
