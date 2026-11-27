// Host tests for StoneKeepersLogic.h (Uldaman D8, the Stone Keepers 4857 x4 and the trial controller 301250).
// WP-S0's stub; WP-D8 owns it.
#include "../src/Uldaman/StoneKeepersLogic.h"
#include "check.h"

int main()
{
    CHECK(UldamanKeepers::kSpellsStoneKeepers.Size() >= 20);
    return Report("uldaman_keepers_test");
}
