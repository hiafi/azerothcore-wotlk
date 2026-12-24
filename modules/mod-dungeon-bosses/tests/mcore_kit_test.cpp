// Host tests for the shared Molten Core kit (WP KT-MC): MoltenCoreKitLogic.h, MoltenCoreKitIds.h and the two generic
// kit headers it brought (Kit/DungeonKitFlightLogic.h, Kit/DungeonKitCrossingLogic.h).
#include "../src/Kit/DungeonKitCrossingLogic.h"
#include "../src/Kit/DungeonKitFlightLogic.h"
#include "../src/MoltenCore/MoltenCoreKitIds.h"
#include "../src/MoltenCore/MoltenCoreKitLogic.h"
#include "../src/MoltenCore/MoltenCoreRework.h"
#include "check.h"
#include <cmath>
#include <numeric>

using namespace MoltenCoreKit;
using DungeonKit::Vec2;

namespace
{
    bool Near(float a, float b, float slack = 0.01f)
    {
        return std::fabs(a - b) <= slack;
    }

    void TestIds()
    {
        // Above S0's part of the shared slice, inside the slice.
        CHECK(kKitSpellFirst >= 224820 && kKitSpellLast <= 224899);
        CHECK(kKitNpcFirst >= 302254 && kKitNpcLast <= 302264);
        CHECK(kKitTagFirst >= 1600 && kKitTagLast <= 1619);
        CHECK(kDisplayPortalBlue >= 90500 && kDisplayPortalGold <= 90519);      // minted, never the effect ids
    }

    // Touched: a 5 s channel, then the big burst.
    void TestMarchTouched()
    {
        MarchClock c;
        CHECK(c.Step() == MarchStep::Marching);
        CHECK(!c.Update(60000));                    // it may march for ever
        CHECK(c.Touch());
        CHECK(!c.Touch());
        CHECK(!c.Kill());                           // a kill after the touch changes nothing
        CHECK(c.Step() == MarchStep::Channel);
        CHECK(!c.Killed());
        CHECK(!c.Update(4999));
        CHECK(c.LeftMs() == 1);
        CHECK(c.Update(1));
        CHECK(c.Step() == MarchStep::Burst);
        CHECK(!c.Killed());
        CHECK(!c.Update(1000));                     // once
    }

    // Killed first: a 3 s kneel, then the small one.
    void TestMarchKilled()
    {
        MarchClock c(MarchTiming{ 5000, 3000 });
        CHECK(c.Kill());
        CHECK(!c.Kill());
        CHECK(!c.Touch());
        CHECK(c.Step() == MarchStep::Kneel);
        CHECK(c.LeftMs() == 3000);
        CHECK(!c.Update(2999));
        CHECK(c.Update(500));
        CHECK(c.Killed());
        CHECK(c.LeftMs() == 0);
    }

    void TestSplitHealth()
    {
        std::vector<std::uint32_t> const even = SplitHealth(900000, { 1.f, 1.f, 1.f });
        CHECK(even == (std::vector<std::uint32_t>{ 300000, 300000, 300000 }));
        std::vector<std::uint32_t> const odd = SplitHealth(1000000, { 1.f, 1.f, 1.f });
        CHECK(std::accumulate(odd.begin(), odd.end(), std::uint64_t(0)) == 1000000);
        std::vector<std::uint32_t> const heavy = SplitHealth(1000000, { 3.f, 1.f, 0.f });
        CHECK(heavy == (std::vector<std::uint32_t>{ 750000, 250000, 1 }));
        CHECK(SplitHealth(1000, {}).empty());
        CHECK(SplitHealth(1000, { 0.f, 0.f }) == (std::vector<std::uint32_t>{ 1, 1 }));
        CHECK(SplitHealth(1000, { -4.f, 1.f }) == (std::vector<std::uint32_t>{ 1, 1000 }));
    }

    // The damage hook only counts; the owner's update takes the stacks.
    void TestBurn()
    {
        BurnQueue q;
        CHECK(q.Empty());
        q.Note(7);
        q.Note(3);
        q.Note(7);
        auto const hits = q.Drain();
        CHECK(hits.size() == 2 && hits[0].first == 3 && hits[0].second == 1);
        CHECK(hits[1].first == 7 && hits[1].second == 2);
        CHECK(q.Empty() && q.Drain().empty());
        CHECK(BurnedDown(5, 2, 1) == 3);
        CHECK(BurnedDown(2, 1, 3) == 0);            // Gehennas' own fire takes three
        CHECK(BurnedDown(10, 1000, 4000000) == 0);
    }

    void TestPoolsReached()
    {
        std::vector<PoolSpot> const all{ { 1, { 0.f, 0.f }, 4.f }, { 2, { 9.f, 0.f }, 4.f },
            { 3, { 18.f, 0.f }, 4.f } };
        CHECK(PoolsReached(all, all[0], 10.f, { 1 }) == (std::vector<std::uint32_t>{ 2 }));
        CHECK(PoolsReached(all, all[1], 10.f, { 1, 2 }) == (std::vector<std::uint32_t>{ 3 }));
        CHECK(PoolsReached(all, all[1], 10.f, { 1, 2, 3 }).empty());
        CHECK(PoolsReached(all, all[0], 0.f, {}).empty());
    }

    // The straight flight: away from the boss, short of the wall, one entry a pool.
    void TestFlight()
    {
        using namespace DungeonKit;
        CHECK(Near(FlightBearing({ 0.f, 0.f }, { 10.f, 0.f }, 1.f), 0.f));
        CHECK(Near(FlightBearing({ 5.f, 5.f }, { 5.f, 5.f }, 1.f), 1.f));       // on top of him: their own facing
        CHECK(Near(FlightYards(24.f, -1.f), 24.f));
        CHECK(Near(FlightYards(24.f, 10.f), 10.f - kFlightWallInsetYd));
        CHECK(FlightYards(24.f, 1.f) == 0.f);                                   // a wall at the back: no run
        CHECK(FlightMs(24.f, 8.f) == 3000);
        CHECK(FlightMs(24.f, 0.f) == 0);
        CHECK(LegEnters({ -10.f, 0.f }, { 10.f, 0.f }, { 0.f, 2.f }, 4.f));     // through it between two polls
        CHECK(!LegEnters({ 0.f, 0.f }, { 10.f, 0.f }, { 0.f, 2.f }, 4.f));      // it began inside
        CHECK(!LegEnters({ -10.f, 0.f }, { 10.f, 0.f }, { 0.f, 9.f }, 4.f));
    }

    void TestCrossing()
    {
        using namespace DungeonKit;
        Vec2 const a{ 0.f, 0.f };
        Vec2 const b{ 20.f, 0.f };
        CrossingJudge j(1.f, 1.f);
        CHECK(!j.Observe(1, SpotOnChain(a, b, { 10.f, 6.f })));
        CHECK(j.Observe(1, SpotOnChain(a, b, { 10.f, -6.f })));     // swept through between two polls
        CHECK(!j.Observe(1, SpotOnChain(a, b, { 10.f, -7.f })));
        CHECK(j.Observe(1, SpotOnChain(a, b, { 10.f, 0.5f })));     // steps in
        CHECK(!j.Observe(1, SpotOnChain(a, b, { 10.f, 0.f })));     // stands in it: once
        CHECK(!j.Observe(1, SpotOnChain(a, b, { 10.f, 1.5f })));    // not clear of it yet
        CHECK(!j.Observe(1, SpotOnChain(a, b, { 10.f, 0.5f })));
        CHECK(!j.Observe(2, SpotOnChain(a, b, { 30.f, 4.f })));     // round the end is no crossing
        CHECK(!j.Observe(2, SpotOnChain(a, b, { 30.f, -4.f })));
        LiesAcross across;
        CHECK(across.Observe(a, b, { 10.f, 2.f }, 5.f, 1500) == 1500);
        CHECK(across.Observe(a, b, { 10.f, 2.f }, 5.f, 1500) == 3000);
        CHECK(across.Observe(a, b, { 10.f, 9.f }, 5.f, 100) == 0);  // a break starts it over
    }

    // A blink, a portal or a teleport over the line is no crossing; a run of the same sides is.
    void TestLeapIsNoCrossing()
    {
        using namespace DungeonKit;
        Vec2 const a{ 0.f, 0.f };
        Vec2 const b{ 40.f, 0.f };
        CrossingJudge j(1.f, 1.f);
        auto const poll = [&j, a, b](std::uint64_t who, Vec2 p) { return j.Observe(who, SpotOnChain(a, b, p), p); };
        CHECK(!poll(1, { 20.f, 10.f }));
        CHECK(!poll(1, { 20.f, -10.f }));           // 20 yd: a Blink
        CHECK(!poll(1, { 20.f, -5.f }));
        CHECK(poll(1, { 20.f, 3.f }));              // 8 yd between two packets: a sprint, and it crossed
        CHECK(!poll(2, { 20.f, 18.f }));
        CHECK(poll(2, { 20.f, 0.5f }));             // it lands in the line
        CHECK(!poll(2, { 20.f, 0.f }));
        CHECK(!poll(2, { 20.f, 18.f }));
        CHECK(poll(2, { 20.f, 0.5f }));             // out and in again by leaps: each landing counts
        CHECK(!poll(3, { 5.f, kLeapYd / 2.f }));
        CHECK(!poll(3, { 5.f, -kLeapYd / 2.f }));   // the bound itself is a leap
        // The ends move, the player stands: the line sweeps over them.
        CHECK(!j.Observe(4, SpotOnChain(a, b, { 20.f, 3.f }), { 20.f, 3.f }));
        CHECK(j.Observe(4, SpotOnChain({ 0.f, 9.f }, { 40.f, 9.f }, { 20.f, 3.f }), { 20.f, 3.f }));
    }

    // Cold, warning, lit: what LiveChain::SetLit does with the clock.
    void TestChainLight()
    {
        using namespace DungeonKit;
        using Change = ChainLight::Change;
        ChainLight l;
        CHECK(!l.Lit() && !l.Warning());
        CHECK(l.Set(false, 0, 0) == Change::None);
        CHECK(l.Set(true, 0, 0) == Change::Lit);            // no warning: at once, as before
        CHECK(l.Lit() && !l.Poll(100));
        CHECK(l.Set(true, 100, 2000) == Change::None);      // it burns: no second warning
        CHECK(l.Set(false, 200, 0) == Change::Cold);

        CHECK(l.Set(true, 5000, 2000) == Change::Warning);
        CHECK(l.Warning() && !l.Lit());
        CHECK(!l.Poll(6000));
        CHECK(l.Set(true, 6500, 2000) == Change::None);     // a second call does not restart it ...
        CHECK(l.Set(true, 6500, 0) == Change::None);        // ... nor cut it short
        CHECK(!l.Poll(6999));
        CHECK(l.Poll(7000));
        CHECK(l.Lit() && !l.Warning());
        CHECK(!l.Poll(7100));                               // once

        CHECK(l.Set(false, 8000, 0) == Change::Cold);
        CHECK(l.Set(true, 9000, 2000) == Change::Warning);
        CHECK(l.Set(false, 9500, 0) == Change::Cold);       // slack again: the warning is off
        CHECK(!l.Poll(12000) && !l.Lit());
        CHECK(l.Set(true, 13000, 2000) == Change::Warning); // and the next one is whole
        CHECK(!l.Poll(14999) && l.Poll(15000));
        l.Reset();
        CHECK(!l.Lit() && !l.Warning());
    }

    void TestInFlight()
    {
        InFlight<int> air;
        air.Add(1, 2000);
        air.Tick(1500);
        air.Add(2, 4000);
        air.Tick(1400);                 // the first landed 900 ms ago: kept for the registry's clock
        CHECK(air.Count() == 2);
        air.Tick(100);
        CHECK(air.Count() == 1);
        CHECK((air.TakeAll() == std::vector<int>{ 2 }) && air.Count() == 0 && air.TakeAll().empty());
    }

    void TestPuller()
    {
        CHECK(KeepsPull(true, false, 0, 60.f) && KeepsPull(true, false, kPullerStuckMs - 1, 60.f));
        CHECK(!KeepsPull(false, false, 0, 0.f));                        // dead or gone, nobody named yet
        CHECK(!KeepsPull(true, true, 0, 2.f));                          // stunned beside it
        CHECK(!KeepsPull(true, false, kPullerStuckMs, 11.f));           // never got there
        CHECK(KeepsPull(true, false, kPullerStuckMs, kPullerThereYd));  // pulling
    }
}

int main()
{
    TestIds();
    TestMarchTouched();
    TestMarchKilled();
    TestSplitHealth();
    TestBurn();
    TestPoolsReached();
    TestFlight();
    TestCrossing();
    TestLeapIsNoCrossing();
    TestChainLight();
    TestInFlight();
    TestPuller();
    return Report("mcore_kit_test");
}
