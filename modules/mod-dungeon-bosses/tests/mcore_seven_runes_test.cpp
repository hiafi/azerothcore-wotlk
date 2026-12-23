// Host tests for SevenRunesLogic.h (D10H, the seven runes). A stub by WP-S0: when the phase is armed. D10H owns it.
#include "../src/MoltenCore/SevenRunesLogic.h"
#include "check.h"

using namespace McSevenRunes;

namespace
{
    void TestArming()
    {
        CHECK(kSlot == SLOT_RAGNAROS);
        CHECK(HardModeArmed(true, kBrandMaskAll));
        CHECK(!HardModeArmed(false, kBrandMaskAll));
        CHECK(!HardModeArmed(true, kBrandMaskAll & ~BrandBit(BRAND_MOHN)));
    }
}

int main()
{
    TestArming();
    return Report("mcore_seven_runes_test");
}
