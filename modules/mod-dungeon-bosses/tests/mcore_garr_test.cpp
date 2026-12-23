// Host tests for GarrLogic.h (D4, Garr). A stub by WP-S0: the slot it stands on. D4 owns it.
#include "../src/MoltenCore/GarrLogic.h"
#include "check.h"
#include <string>

using namespace McGarr;

namespace
{
    void TestSlot()
    {
        CHECK(kSlot == SLOT_GARR);
        CHECK(kBossEntries[kSlot] == NPC_GARR);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
    }
}

int main()
{
    TestSlot();
    return Report("mcore_garr_test");
}
