// Host tests for ObsidianSentinelLogic.h (Uldaman D4, the Obsidian Sentinel (7023)). WP-S0's stub; WP-D4 owns it.
#include "../src/Uldaman/ObsidianSentinelLogic.h"
#include "check.h"

int main()
{
    CHECK(UldamanSentinel::kSpellsSentinel.Size() >= 20);
    return Report("uldaman_sentinel_test");
}
