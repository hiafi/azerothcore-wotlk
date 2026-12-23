// Host tests for GehennasLogic.h (D3, Gehennas). A stub by WP-S0: the slot it stands on. D3 owns it.
#include "../src/MoltenCore/GehennasLogic.h"
#include "check.h"
#include <string>

using namespace McGehennas;

namespace
{
    void TestSlot()
    {
        CHECK(kSlot == SLOT_GEHENNAS);
        CHECK(kBossEntries[kSlot] == NPC_GEHENNAS);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
    }
}

int main()
{
    TestSlot();
    return Report("mcore_gehennas_test");
}
