// Host tests for MajordomoLogic.h (D9, Majordomo Executus). A stub by WP-S0: the slot it stands on. D9 owns it.
#include "../src/MoltenCore/MajordomoLogic.h"
#include "check.h"
#include <string>

using namespace McMajordomo;

namespace
{
    void TestSlot()
    {
        CHECK(kSlot == SLOT_MAJORDOMO);
        CHECK(kBossEntries[kSlot] == NPC_MAJORDOMO_EXECUTUS);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
    }
}

int main()
{
    TestSlot();
    return Report("mcore_majordomo_test");
}
