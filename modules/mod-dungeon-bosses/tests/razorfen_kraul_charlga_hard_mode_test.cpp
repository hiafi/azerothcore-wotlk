// Host tests for CharlgaHardModeLogic.h (D8H; WP-S0's stub test, D8H extends it): the slice, the slot, the stages and
// the hard mode health against Charlga's heroic (a hard mode matches or exceeds its heroic).
#include "../src/RazorfenKraul/CharlgaHardModeLogic.h"
#include "check.h"

using namespace RazorfenKraulRework;

int main()
{
    CHECK(kSpellsReservation.Contains(RazorfenKraulAllies::kSpellSlice.first));
    CHECK(kSpellsReservation.Contains(RazorfenKraulAllies::kSpellSlice.last));
    CHECK(RazorfenKraulAllies::kSpellSlice.first == kSpellsOurNewAllies.first);
    CHECK(RazorfenKraulAllies::kSpellSlice.last == kSpellsOurNewAllies.last);
    CHECK(RazorfenKraulAllies::kSpellsUsed <= RazorfenKraulAllies::kSpellSlice.Size());
    CHECK(RazorfenKraulAllies::kSlot == BOSS_OUR_NEW_ALLIES);
    CHECK(RazorfenKraulAllies::kStageFirst == 1 && RazorfenKraulAllies::kStageLast == 3);
    CHECK(Health::kOurNewAllies >= Health::kCharlga.heroic);
    CHECK(Health::kRisenCrone > 0);
    return Report("razorfen_kraul_charlga_hard_mode_test");
}
