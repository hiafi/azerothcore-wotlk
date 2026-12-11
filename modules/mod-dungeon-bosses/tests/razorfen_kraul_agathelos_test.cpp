// Host tests for AgathelosLogic.h (D6; WP-S0's stub test, D6 extends it): the slice, the slot, the
// normal health against the HealthModifier (built = ceil(basehp0 x modifier), within 5 of the table) and the heroic
// table.
#include "../src/RazorfenKraul/AgathelosLogic.h"
#include "check.h"
#include <cmath>

using namespace RazorfenKraulRework;

int main()
{
    CHECK(kSpellsReservation.Contains(RazorfenKraulAgathelos::kSpellSlice.first));
    CHECK(kSpellsReservation.Contains(RazorfenKraulAgathelos::kSpellSlice.last));
    CHECK(RazorfenKraulAgathelos::kSpellSlice.first == kSpellsAgathelos.first);
    CHECK(RazorfenKraulAgathelos::kSpellSlice.last == kSpellsAgathelos.last);
    CHECK(RazorfenKraulAgathelos::kSpellsUsed <= RazorfenKraulAgathelos::kSpellSlice.Size());
    CHECK(RazorfenKraulAgathelos::kSlot == BOSS_AGATHELOS);
    double const built = std::ceil(double(kBaseHealthWarrior27) * double(HealthModifier::kAgathelos));
    CHECK(std::fabs(built - double(Health::kAgathelos.normal)) <= 5.0);
    CHECK(Health::kAgathelos.heroic > Health::kAgathelos.normal);
    return Report("razorfen_kraul_agathelos_test");
}
