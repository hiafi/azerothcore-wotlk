// Host tests for TaintedBloodLogic.h (D9; WP-S0's stub test, D9 extends it): the slice, the slot, the
// normal health against the HealthModifier (built = ceil(basehp0 x modifier), within 5 of the table) and the heroic
// table.
#include "../src/RazorfenKraul/TaintedBloodLogic.h"
#include "check.h"
#include <cmath>

using namespace RazorfenKraulRework;

int main()
{
    CHECK(kSpellsReservation.Contains(RazorfenKraulTaintedBlood::kSpellSlice.first));
    CHECK(kSpellsReservation.Contains(RazorfenKraulTaintedBlood::kSpellSlice.last));
    CHECK(RazorfenKraulTaintedBlood::kSpellSlice.first == kSpellsTaintedBlood.first);
    CHECK(RazorfenKraulTaintedBlood::kSpellSlice.last == kSpellsTaintedBlood.last);
    CHECK(RazorfenKraulTaintedBlood::kSpellsUsed <= RazorfenKraulTaintedBlood::kSpellSlice.Size());
    CHECK(RazorfenKraulTaintedBlood::kSlot == BOSS_TAINTED_BLOOD);
    double const built = std::ceil(double(kBaseHealthWarrior27) * double(HealthModifier::kTaintedBlood));
    CHECK(std::fabs(built - double(Health::kTaintedBlood.normal)) <= 5.0);
    CHECK(Health::kTaintedBlood.heroic > Health::kTaintedBlood.normal);
    return Report("razorfen_kraul_tainted_blood_test");
}
