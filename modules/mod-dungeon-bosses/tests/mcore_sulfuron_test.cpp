// Host tests for SulfuronLogic.h (D7, Sulfuron Harbinger). A stub by WP-S0: the slot it stands on. D7 owns it.
#include "../src/MoltenCore/SulfuronLogic.h"
#include "check.h"
#include <string>

using namespace McSulfuron;

namespace
{
    void TestSlot()
    {
        CHECK(kSlot == SLOT_SULFURON);
        CHECK(kBossEntries[kSlot] == NPC_SULFURON_HARBINGER);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
    }
}

int main()
{
    TestSlot();
    return Report("mcore_sulfuron_test");
}
