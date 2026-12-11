// Host tests for CharlgaLogic.h (D8; WP-S0's stub test, D8 extends it): the slice, the slot, the
// normal health against the HealthModifier (built = ceil(basehp0 x modifier), within 5 of the table) and the heroic
// table.
#include "../src/RazorfenKraul/CharlgaLogic.h"
#include "check.h"
#include <cmath>

using namespace RazorfenKraulRework;

int main()
{
    CHECK(kSpellsReservation.Contains(RazorfenKraulCharlga::kSpellSlice.first));
    CHECK(kSpellsReservation.Contains(RazorfenKraulCharlga::kSpellSlice.last));
    CHECK(RazorfenKraulCharlga::kSpellSlice.first == kSpellsCharlga.first);
    CHECK(RazorfenKraulCharlga::kSpellSlice.last == kSpellsCharlga.last);
    CHECK(RazorfenKraulCharlga::kSpellsUsed <= RazorfenKraulCharlga::kSpellSlice.Size());
    CHECK(RazorfenKraulCharlga::kSlot == BOSS_CHARLGA);
    double const built = std::ceil(double(kBaseHealthPaladin27) * double(HealthModifier::kCharlga));
    CHECK(std::fabs(built - double(Health::kCharlga.normal)) <= 5.0);
    CHECK(Health::kCharlga.heroic > Health::kCharlga.normal);
    return Report("razorfen_kraul_charlga_test");
}
