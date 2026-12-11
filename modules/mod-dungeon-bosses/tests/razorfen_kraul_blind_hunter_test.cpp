// Host tests for BlindHunterLogic.h (D7; WP-S0's stub test, D7 extends it): the slice, the slot, the
// normal health against the HealthModifier (built = ceil(basehp0 x modifier), within 5 of the table) and the heroic
// table.
#include "../src/RazorfenKraul/BlindHunterLogic.h"
#include "check.h"
#include <cmath>

using namespace RazorfenKraulRework;

int main()
{
    CHECK(kSpellsReservation.Contains(RazorfenKraulBlindHunter::kSpellSlice.first));
    CHECK(kSpellsReservation.Contains(RazorfenKraulBlindHunter::kSpellSlice.last));
    CHECK(RazorfenKraulBlindHunter::kSpellSlice.first == kSpellsBlindHunter.first);
    CHECK(RazorfenKraulBlindHunter::kSpellSlice.last == kSpellsBlindHunter.last);
    CHECK(RazorfenKraulBlindHunter::kSpellsUsed <= RazorfenKraulBlindHunter::kSpellSlice.Size());
    CHECK(RazorfenKraulBlindHunter::kSlot == BOSS_BLIND_HUNTER);
    double const built = std::ceil(double(kBaseHealthWarrior27) * double(HealthModifier::kBlindHunter));
    CHECK(std::fabs(built - double(Health::kBlindHunter.normal)) <= 5.0);
    CHECK(Health::kBlindHunter.heroic > Health::kBlindHunter.normal);
    return Report("razorfen_kraul_blind_hunter_test");
}
