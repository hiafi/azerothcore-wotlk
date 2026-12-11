// Host tests for AggemLogic.h (D3; WP-S0's stub test, D3 extends it): the slice, the slot, the
// normal health against the HealthModifier (built = ceil(basehp0 x modifier), within 5 of the table) and the heroic
// table.
#include "../src/RazorfenKraul/AggemLogic.h"
#include "check.h"
#include <cmath>

using namespace RazorfenKraulRework;

int main()
{
    CHECK(kSpellsReservation.Contains(RazorfenKraulAggem::kSpellSlice.first));
    CHECK(kSpellsReservation.Contains(RazorfenKraulAggem::kSpellSlice.last));
    CHECK(RazorfenKraulAggem::kSpellSlice.first == kSpellsAggem.first);
    CHECK(RazorfenKraulAggem::kSpellSlice.last == kSpellsAggem.last);
    CHECK(RazorfenKraulAggem::kSpellsUsed <= RazorfenKraulAggem::kSpellSlice.Size());
    CHECK(RazorfenKraulAggem::kSlot == BOSS_AGGEM);
    double const built = std::ceil(double(kBaseHealthPaladin27) * double(HealthModifier::kAggem));
    CHECK(std::fabs(built - double(Health::kAggem.normal)) <= 5.0);
    CHECK(Health::kAggem.heroic > Health::kAggem.normal);
    return Report("razorfen_kraul_aggem_test");
}
