// Host tests for ArchaedasLogic.h (Uldaman D9, Archaedas (2748)). WP-S0's stub; WP-D9 owns it.
#include "../src/Uldaman/ArchaedasLogic.h"
#include "check.h"

int main()
{
    CHECK(UldamanArchaedas::kSpellsArchaedas.Size() >= 20);
    return Report("uldaman_archaedas_test");
}
