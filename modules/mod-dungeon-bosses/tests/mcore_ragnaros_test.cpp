// Host tests for RagnarosLogic.h (D10, Ragnaros). A stub by WP-S0: the slot it stands on. D10 owns it.
#include "../src/MoltenCore/RagnarosLogic.h"
#include "check.h"
#include <string>

using namespace McRagnaros;

namespace
{
    void TestSlot()
    {
        CHECK(kSlot == SLOT_RAGNAROS);
        CHECK(kBossEntries[kSlot] == NPC_RAGNAROS);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
    }
}

int main()
{
    TestSlot();
    return Report("mcore_ragnaros_test");
}
