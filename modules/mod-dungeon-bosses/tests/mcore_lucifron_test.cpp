// Host tests for LucifronLogic.h (D1, Lucifron). A stub by WP-S0: the slot it stands on. D1 owns it.
#include "../src/MoltenCore/LucifronLogic.h"
#include "check.h"
#include <string>

using namespace McLucifron;

namespace
{
    void TestSlot()
    {
        CHECK(kSlot == SLOT_LUCIFRON);
        CHECK(kBossEntries[kSlot] == NPC_LUCIFRON);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
    }
}

int main()
{
    TestSlot();
    return Report("mcore_lucifron_test");
}
