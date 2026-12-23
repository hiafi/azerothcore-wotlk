// Host tests for GeddonLogic.h (D6, Baron Geddon). A stub by WP-S0: the slot it stands on. D6 owns it.
#include "../src/MoltenCore/GeddonLogic.h"
#include "check.h"
#include <string>

using namespace McGeddon;

namespace
{
    void TestSlot()
    {
        CHECK(kSlot == SLOT_GEDDON);
        CHECK(kBossEntries[kSlot] == NPC_BARON_GEDDON);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
    }
}

int main()
{
    TestSlot();
    return Report("mcore_geddon_test");
}
