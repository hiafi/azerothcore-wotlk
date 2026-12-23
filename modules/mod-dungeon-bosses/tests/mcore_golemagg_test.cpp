// Host tests for GolemaggLogic.h (D8, Golemagg). A stub by WP-S0: the slot it stands on. D8 owns it.
#include "../src/MoltenCore/GolemaggLogic.h"
#include "check.h"
#include <string>

using namespace McGolemagg;

namespace
{
    void TestSlot()
    {
        CHECK(kSlot == SLOT_GOLEMAGG);
        CHECK(kBossEntries[kSlot] == NPC_GOLEMAGG);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
    }
}

int main()
{
    TestSlot();
    return Report("mcore_golemagg_test");
}
