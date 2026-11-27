// Host tests for the shared dungeon kit's swap rotation (Uldaman WP-KT-U, F9, F10; SP LD1 Switch Viking):
// DungeonKitSwapLogic.h (SwapClock). HandOverThreat and SwapRotation are engine code (syn.sh compiles them; the swap
// itself is a playtest item).
#include "DungeonKitSwapLogic.h"
#include "check.h"
#include <cstdint>
#include <vector>

using namespace DungeonKit;

namespace
{
    // LD1: order Olaf (0), Baelog (1), Eric (2); a swap every 20 s, the call 2 s ahead.
    void TestOrderAndTimer()
    {
        SwapClock c(3, 20000, 0, 2000);
        CHECK(c.Count() == 3 && c.Active() == 0 && c.Next() == 1);
        CHECK(c.LeftMs() == 20000 && c.Swaps() == 0 && !c.SwapDue());
        CHECK(c.Advance(17999) == 0);
        CHECK(c.Advance(1) == SwapClock::kCall && c.Called() && !c.SwapDue());   // 2 s ahead
        CHECK(c.Advance(1999) == 0);
        CHECK(c.Advance(1) == SwapClock::kSwap && c.SwapDue() && c.OverdueMs() == 0);
        CHECK(c.Commit() == 0);
        CHECK(c.Active() == 1 && c.Next() == 2 && c.Swaps() == 1 && c.LeftMs() == 20000 && !c.Called());
        // around the order: Olaf, Baelog, Eric, Olaf
        std::vector<std::uint8_t> seen{ c.Active() };
        for (int k = 0; k < 3; ++k)
        {
            std::uint8_t ev = 0;
            for (int t = 0; t < 20000 / 50; ++t)
                ev |= c.Advance(50);
            CHECK(ev == (SwapClock::kCall | SwapClock::kSwap));
            c.Commit();
            seen.push_back(c.Active());
        }
        CHECK((seen == std::vector<std::uint8_t>{ 1, 2, 0, 1 }));
        CHECK(c.Swaps() == 4);
    }

    // The newcomer leaves its spot to the outgoing one; the member that stays out back never moves.
    void TestSpots()
    {
        SwapClock c(3, 20000);
        CHECK(c.SpotOf(0) == SwapClock::kNoSpot && c.SpotOf(1) == 0 && c.SpotOf(2) == 1);
        CHECK(c.OnSpot(0) == 1 && c.OnSpot(1) == 2 && c.OnSpot(5) == SwapClock::kNoSpot);
        CHECK((c.OutBack() == std::vector<std::uint8_t>{ 1, 2 }));
        c.Commit();                                                     // Baelog in from spot 0, Olaf out to it
        CHECK(c.SpotOf(1) == SwapClock::kNoSpot && c.SpotOf(0) == 0 && c.SpotOf(2) == 1);
        c.Commit();                                                     // Eric in from spot 1, Baelog out to it
        CHECK(c.SpotOf(2) == SwapClock::kNoSpot && c.SpotOf(1) == 1 && c.SpotOf(0) == 0);
        CHECK((c.OutBack() == std::vector<std::uint8_t>{ 0, 1 }));
        // every spot always held by exactly one out-back member
        for (int k = 0; k < 7; ++k)
        {
            c.Commit();
            CHECK(c.OnSpot(0) != SwapClock::kNoSpot && c.OnSpot(1) != SwapClock::kNoSpot);
            CHECK(c.OnSpot(0) != c.OnSpot(1) && c.SpotOf(c.Active()) == SwapClock::kNoSpot);
        }
        CHECK(c.SpotOf(9) == SwapClock::kNoSpot);
    }

    // A held swap stays due (no second kSwap) and counts how late it is; a chosen newcomer skips a dead one.
    void TestHoldAndSkip()
    {
        SwapClock c(3, 15000);
        CHECK(c.Advance(15000) == (SwapClock::kCall | SwapClock::kSwap));       // call ahead 0: with the swap
        CHECK(c.Advance(1000) == 0 && c.SwapDue() && c.OverdueMs() == 1000);
        CHECK(c.Advance(2500) == 0 && c.OverdueMs() == 3500);
        CHECK(c.Commit(2) == 0);                                         // Baelog dead: Eric comes in
        CHECK(c.Active() == 2 && c.SpotOf(0) == 1 && c.SpotOf(1) == 0 && c.OverdueMs() == 0);
        CHECK(c.Commit(2) == 2 && c.Swaps() == 1);                       // the active one: refused
        CHECK(c.Commit(7) == 2 && c.Swaps() == 1);                       // out of range: refused
        // a big tick past the due time: due once, overdue carries the rest
        SwapClock d(3, 20000);
        CHECK(d.Advance(23000) == (SwapClock::kCall | SwapClock::kSwap) && d.OverdueMs() == 3000);
    }

    void TestPeriodDelayFirst()
    {
        SwapClock c(3, 20000, 5000);                                    // first swap early
        CHECK(c.LeftMs() == 5000);
        c.SetPeriod(15000);                                             // from the next wait
        CHECK(c.LeftMs() == 5000);
        CHECK(c.Advance(5000) & SwapClock::kSwap);
        c.Commit();
        CHECK(c.LeftMs() == 15000);
        c.Delay(4000);
        CHECK(c.LeftMs() == 4000 && !c.SwapDue());
        CHECK(c.Advance(4000) & SwapClock::kSwap);
        c.Delay(1000);                                                  // a held swap pushed back: due again later
        CHECK(!c.SwapDue() && c.Advance(999) == 0 && (c.Advance(1) & SwapClock::kSwap));
        // a single member never swaps; the forced Commit is refused
        SwapClock one(1, 1000);
        CHECK(one.Advance(5000) == 0 && one.Commit() == 0 && one.Swaps() == 0);
        // two members: the spot passes back and forth
        SwapClock two(2, 1000);
        CHECK(two.SpotOf(1) == 0);
        two.Commit();
        CHECK(two.Active() == 1 && two.SpotOf(0) == 0);
        two.Commit();
        CHECK(two.Active() == 0 && two.SpotOf(1) == 0);
    }
}

int main()
{
    TestOrderAndTimer();
    TestSpots();
    TestHoldAndSkip();
    TestPeriodDelayFirst();
    return Report("kit_swap_test");
}
