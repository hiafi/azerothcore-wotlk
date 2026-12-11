// Host tests for JargbaLogic.h (D2; WP-S0's stub test, D2 extends it): the slice, the slot, the
// normal health against the HealthModifier (built = ceil(basehp0 x modifier), within 5 of the table) and the heroic
// table.
#include "../src/RazorfenKraul/JargbaLogic.h"
#include "check.h"
#include <cmath>

using namespace RazorfenKraulRework;

int main()
{
    CHECK(kSpellsReservation.Contains(RazorfenKraulJargba::kSpellSlice.first));
    CHECK(kSpellsReservation.Contains(RazorfenKraulJargba::kSpellSlice.last));
    CHECK(RazorfenKraulJargba::kSpellSlice.first == kSpellsJargba.first);
    CHECK(RazorfenKraulJargba::kSpellSlice.last == kSpellsJargba.last);
    CHECK(RazorfenKraulJargba::kSpellsUsed <= RazorfenKraulJargba::kSpellSlice.Size());
    CHECK(RazorfenKraulJargba::kSlot == BOSS_JARGBA);
    double const built = std::ceil(double(kBaseHealthPaladin27) * double(HealthModifier::kJargba));
    CHECK(std::fabs(built - double(Health::kJargba.normal)) <= 5.0);
    CHECK(Health::kJargba.heroic > Health::kJargba.normal);
    return Report("razorfen_kraul_jargba_test");
}
