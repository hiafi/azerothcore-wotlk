// Host tests for MagmadarLogic.h (D2, Magmadar). A stub by WP-S0: the slot it stands on. D2 owns it.
#include "../src/MoltenCore/MagmadarLogic.h"
#include "check.h"
#include <string>

using namespace McMagmadar;

namespace
{
    void TestSlot()
    {
        CHECK(kSlot == SLOT_MAGMADAR);
        CHECK(kBossEntries[kSlot] == NPC_MAGMADAR);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
    }
}

int main()
{
    TestSlot();
    return Report("mcore_magmadar_test");
}
