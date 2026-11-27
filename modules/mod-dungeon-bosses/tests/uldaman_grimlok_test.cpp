// Host tests for GrimlokLogic.h (Uldaman D7, Grimlok (4854) and his basilisk (301244)). WP-S0's stub; WP-D7 owns it.
#include "../src/Uldaman/GrimlokLogic.h"
#include "check.h"

int main()
{
    CHECK(UldamanGrimlok::kSpellsGrimlok.Size() >= 20);
    return Report("uldaman_grimlok_test");
}
