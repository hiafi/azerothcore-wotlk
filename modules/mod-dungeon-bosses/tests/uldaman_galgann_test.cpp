// Host tests for GalgannLogic.h (Uldaman D6, Galgann Firehammer (7291)). WP-S0's stub; WP-D6 owns it.
#include "../src/Uldaman/GalgannLogic.h"
#include "check.h"

int main()
{
    CHECK(UldamanGalgann::kSpellsGalgann.Size() >= 20);
    return Report("uldaman_galgann_test");
}
