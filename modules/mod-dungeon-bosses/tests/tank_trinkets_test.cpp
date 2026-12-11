// Host tests for TankTrinketsLogic.h (tank trinket effects stage 1): the ids sit in the Gnomeregan item reservation and
// the Ringside Bell rings only for a living wearer below the threshold with no lockout up.
#include "../src/TankTrinkets/TankTrinketsLogic.h"
#include "check.h"

using namespace TankTrinkets;

namespace
{
    BellState Ringable()
    {
        BellState s;
        s.wearerAlive = true;
        s.belowThreshold = true;
        return s;
    }

    void TestIds()
    {
        CHECK(SPELL_RINGSIDE_BELL >= 214240 && SPELL_RINGING_EARS <= 214279);
        CHECK(SPELL_SAVED_BY_THE_BELL == SPELL_RINGSIDE_BELL + 1);
        CHECK(SPELL_RINGING_EARS == SPELL_RINGSIDE_BELL + 2);
        // The lockout is one spell for every tier: no copies, so the base id comes back.
        CHECK(ItemSpellCopies::Resolve(SPELL_RINGSIDE_BELL, SPELL_RINGING_EARS) == SPELL_RINGING_EARS);
    }

    void TestBell()
    {
        CHECK(BellRings(Ringable()));
        BellState s = Ringable();
        s.wearerAlive = false;              // a killing blow never rings it
        CHECK(!BellRings(s));
        s = Ringable();
        s.belowThreshold = false;           // still above 35% after the hit
        CHECK(!BellRings(s));
        s = Ringable();
        s.ringingEars = true;               // the 60 sec lockout
        CHECK(!BellRings(s));
        CHECK(!BellRings(BellState{}));
    }
}

int main()
{
    TestIds();
    TestBell();
    return Report("tank_trinkets_test");
}
