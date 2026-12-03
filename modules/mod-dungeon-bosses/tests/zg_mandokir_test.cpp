// Host tests for MandokirLogic.h (Zul'Gurub D6, Bloodlord Mandokir). STUB by WP-S0: the slot, the entry, the key, the
// slice and the creature range against ZulGurubRework.h. WP-D6 owns this file from now on (rule 30's beat tables,
// counts at 10 / 20 / 30 / 40, growth caps, picks).
#include "../src/ZulGurub/MandokirLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgMandokir::kSlot == DATA_MANDOKIR);
    CHECK(ZgMandokir::kEntry == 11382u);
    CHECK(std::strcmp(ZgMandokir::kKey, kBossKeys[ZgMandokir::kSlot]) == 0);
    CHECK(ZgMandokir::kWave == kSlotWave[ZgMandokir::kSlot]);
    CHECK(ZgMandokir::kSpellSlice.first >= 215400u && ZgMandokir::kSpellSlice.last <= 216399u);
    CHECK(ZgMandokir::kSpellSlice.first <= ZgMandokir::kSpellSlice.last);
    CHECK(ZgMandokir::kCreatureRange.first >= 301400u && ZgMandokir::kCreatureRange.last <= 301519u);
    CHECK(!kCreaturesFramework.Contains(ZgMandokir::kCreatureRange.first));
    return Report("zg_mandokir_test");
}
