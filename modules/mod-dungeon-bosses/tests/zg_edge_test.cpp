// Host tests for EdgeOfMadnessLogic.h (Zul'Gurub D8, The Edge of Madness). STUB by WP-S0: the slot, the entry, the
// key, the slice and the creature range against ZulGurubRework.h. WP-D8 owns this file from now on (rule 30's beat
// tables, counts at 10 / 20 / 30 / 40, growth caps, picks).
#include "../src/ZulGurub/EdgeOfMadnessLogic.h"
#include "check.h"
#include <cstring>

using namespace ZulGurubRework;

int main()
{
    CHECK(ZgEdge::kSlot == DATA_EDGE_OF_MADNESS);
    CHECK(ZgEdge::kEntry == 15082u);
    CHECK(std::strcmp(ZgEdge::kKey, kBossKeys[ZgEdge::kSlot]) == 0);
    CHECK(ZgEdge::kWave == kSlotWave[ZgEdge::kSlot]);
    CHECK(ZgEdge::kSpellSlice.first >= 215400u && ZgEdge::kSpellSlice.last <= 216399u);
    CHECK(ZgEdge::kSpellSlice.first <= ZgEdge::kSpellSlice.last);
    CHECK(ZgEdge::kCreatureRange.first >= 301400u && ZgEdge::kCreatureRange.last <= 301519u);
    CHECK(!kCreaturesFramework.Contains(ZgEdge::kCreatureRange.first));
    return Report("zg_edge_test");
}
