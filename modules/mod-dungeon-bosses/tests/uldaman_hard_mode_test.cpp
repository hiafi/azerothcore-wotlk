// Host tests for ArchaedasHardModeLogic.h (Uldaman D9H, The Makers' Lights). WP-S0's stub; WP-D9H owns it.
#include "../src/Uldaman/ArchaedasHardModeLogic.h"
#include "check.h"

int main()
{
    CHECK(UldamanMakers::kSpellsHardMode.Size() >= 20);
    return Report("uldaman_hard_mode_test");
}
