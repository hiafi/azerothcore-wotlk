// Host tests for RamtuskLogic.h (D4; WP-S0's stub test, D4 extends it): the slice, the slot, the
// normal health against the HealthModifier (built = ceil(basehp0 x modifier), within 5 of the table) and the heroic
// table.
#include "../src/RazorfenKraul/RamtuskLogic.h"
#include "check.h"
#include <cmath>

using namespace RazorfenKraulRework;

int main()
{
    CHECK(kSpellsReservation.Contains(RazorfenKraulRamtusk::kSpellSlice.first));
    CHECK(kSpellsReservation.Contains(RazorfenKraulRamtusk::kSpellSlice.last));
    CHECK(RazorfenKraulRamtusk::kSpellSlice.first == kSpellsRamtusk.first);
    CHECK(RazorfenKraulRamtusk::kSpellSlice.last == kSpellsRamtusk.last);
    CHECK(RazorfenKraulRamtusk::kSpellsUsed <= RazorfenKraulRamtusk::kSpellSlice.Size());
    CHECK(RazorfenKraulRamtusk::kSlot == BOSS_RAMTUSK);
    double const built = std::ceil(double(kBaseHealthWarrior27) * double(HealthModifier::kRamtusk));
    CHECK(std::fabs(built - double(Health::kRamtusk.normal)) <= 5.0);
    CHECK(Health::kRamtusk.heroic > Health::kRamtusk.normal);
    return Report("razorfen_kraul_ramtusk_test");
}
