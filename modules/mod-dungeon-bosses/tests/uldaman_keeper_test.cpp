// Host tests for AncientStoneKeeperLogic.h (Uldaman D5, the Ancient Stone Keeper (7206)). WP-S0's stub; WP-D5 owns it.
#include "../src/Uldaman/AncientStoneKeeperLogic.h"
#include "check.h"

int main()
{
    CHECK(UldamanStoneKeeper::kSpellsStoneKeeper.Size() >= 20);
    return Report("uldaman_keeper_test");
}
