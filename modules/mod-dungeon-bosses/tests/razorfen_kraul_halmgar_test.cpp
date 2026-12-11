// Host tests for HalmgarLogic.h (D5; WP-S0's stub test, D5 extends it): the slice, the slot, the
// normal health against the HealthModifier (built = ceil(basehp0 x modifier), within 5 of the table) and the heroic
// table.
#include "../src/RazorfenKraul/HalmgarLogic.h"
#include "check.h"
#include <cmath>

using namespace RazorfenKraulRework;

int main()
{
    CHECK(kSpellsReservation.Contains(RazorfenKraulHalmgar::kSpellSlice.first));
    CHECK(kSpellsReservation.Contains(RazorfenKraulHalmgar::kSpellSlice.last));
    CHECK(RazorfenKraulHalmgar::kSpellSlice.first == kSpellsHalmgar.first);
    CHECK(RazorfenKraulHalmgar::kSpellSlice.last == kSpellsHalmgar.last);
    CHECK(RazorfenKraulHalmgar::kSpellsUsed <= RazorfenKraulHalmgar::kSpellSlice.Size());
    CHECK(RazorfenKraulHalmgar::kSlot == BOSS_HALMGAR);
    double const built = std::ceil(double(kBaseHealthPaladin27) * double(HealthModifier::kHalmgar));
    CHECK(std::fabs(built - double(Health::kHalmgar.normal)) <= 5.0);
    CHECK(Health::kHalmgar.heroic > Health::kHalmgar.normal);
    return Report("razorfen_kraul_halmgar_test");
}
