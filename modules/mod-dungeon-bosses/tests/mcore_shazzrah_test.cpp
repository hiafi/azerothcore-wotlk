// Host tests for ShazzrahLogic.h (D5, Shazzrah). A stub by WP-S0: the slot it stands on. D5 owns it.
#include "../src/MoltenCore/ShazzrahLogic.h"
#include "check.h"
#include <string>

using namespace McShazzrah;

namespace
{
    void TestSlot()
    {
        CHECK(kSlot == SLOT_SHAZZRAH);
        CHECK(kBossEntries[kSlot] == NPC_SHAZZRAH);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
    }
}

int main()
{
    TestSlot();
    return Report("mcore_shazzrah_test");
}
