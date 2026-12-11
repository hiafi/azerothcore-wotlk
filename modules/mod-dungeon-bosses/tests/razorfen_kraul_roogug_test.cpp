// Host tests for RoogugLogic.h (D1; WP-S0's stub test, D1 extends it): the slice, the slot, the
// normal health against the HealthModifier (built = ceil(basehp0 x modifier), within 5 of the table) and the heroic
// table.
#include "../src/RazorfenKraul/RoogugLogic.h"
#include "check.h"
#include <cmath>

using namespace RazorfenKraulRework;

int main()
{
    CHECK(kSpellsReservation.Contains(RazorfenKraulRoogug::kSpellSlice.first));
    CHECK(kSpellsReservation.Contains(RazorfenKraulRoogug::kSpellSlice.last));
    CHECK(RazorfenKraulRoogug::kSpellSlice.first == kSpellsRoogug.first);
    CHECK(RazorfenKraulRoogug::kSpellSlice.last == kSpellsRoogug.last);
    CHECK(RazorfenKraulRoogug::kSpellsUsed <= RazorfenKraulRoogug::kSpellSlice.Size());
    CHECK(RazorfenKraulRoogug::kSlot == BOSS_ROOGUG);
    double const built = std::ceil(double(kBaseHealthPaladin26) * double(HealthModifier::kRoogug));
    CHECK(std::fabs(built - double(Health::kRoogug.normal)) <= 5.0);
    CHECK(Health::kRoogug.heroic > Health::kRoogug.normal);
    return Report("razorfen_kraul_roogug_test");
}
