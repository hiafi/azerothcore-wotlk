// Host tests for BrandsLogic.h (WP KT-MC): the brand schedule, the busy windows of every fight over ten minutes, the
// picks, the hard mode phase's order and the registry budget. Prints the beat table of every fight (the report's rows).
#include "../src/MoltenCore/BrandsLogic.h"
#include "DungeonKitRaidCount.h"
#include "check.h"
#include <cstdio>
#include <functional>
#include <set>

using namespace MoltenCoreKit;

namespace
{
    constexpr std::uint32_t kTick = 100;
    constexpr std::uint32_t kTenMinutes = 600000;

    using Busy = std::function<bool(std::uint32_t ms)>;

    bool Never(std::uint32_t)
    {
        return false;
    }

    std::uint32_t OrderOf(std::vector<std::uint32_t> const& brands)
    {
        std::uint32_t packed = 0;
        for (std::uint32_t const b : brands)
            packed = AddKill(packed, b);
        return packed;
    }

    std::vector<BrandSchedule::Fired> Run(BrandSchedule& s, std::uint32_t ms, Busy const& busy = Busy(Never))
    {
        std::vector<BrandSchedule::Fired> out;
        for (std::uint32_t t = 0; t < ms; t += kTick)
            for (BrandSchedule::Fired const& f : s.Update(kTick, [&](std::uint32_t) { return busy(s.ClockMs()); },
                [](std::uint32_t) { return false; }))
                out.push_back(f);
        return out;
    }

    // 0:10, then every 30 s, in kill order.
    void TestBeats()
    {
        BrandSchedule s;
        CHECK(Run(s, 60000).empty());                       // not started
        std::uint32_t const held = BrandBit(BRAND_KRESS) | BrandBit(BRAND_BLAZ) | BrandBit(BRAND_MOHN);
        s.Start({}, OrderOf({ BRAND_BLAZ, BRAND_KRESS, BRAND_MOHN }), held, BRAND_NONE);
        std::vector<BrandSchedule::Fired> const f = Run(s, 125000);
        CHECK(f.size() == 4);
        CHECK(f[0].brand == BRAND_BLAZ && f[0].atMs == 10000);
        CHECK(f[1].brand == BRAND_KRESS && f[1].atMs == 40000);
        CHECK(f[2].brand == BRAND_MOHN && f[2].atMs == 70000);
        CHECK(f[3].brand == BRAND_BLAZ && f[3].atMs == 100000);
        CHECK(s.Last() == BRAND_BLAZ);
    }

    // The position is kept between pulls: a short pull does not start the cycle over (section 7.7 c).
    void TestCarriesOver()
    {
        std::uint32_t const order = OrderOf({ BRAND_KRESS, BRAND_MOHN, BRAND_KORO });
        std::uint32_t const held = BrandBit(BRAND_KRESS) | BrandBit(BRAND_MOHN) | BrandBit(BRAND_KORO);
        std::uint32_t last = BRAND_NONE;
        std::vector<std::uint32_t> seen;
        for (int pull = 0; pull < 4; ++pull)
        {
            BrandSchedule s;
            s.Start({}, order, held, last);
            for (BrandSchedule::Fired const& f : Run(s, 15000))
                seen.push_back(f.brand);
            last = s.Last();
            s.Stop();
        }
        CHECK(seen == (std::vector<std::uint32_t>{ BRAND_KRESS, BRAND_MOHN, BRAND_KORO, BRAND_KRESS }));
        // The last brand fired was doused since: the cycle goes on after its place.
        BrandSchedule s;
        s.Start({}, order, held & ~BrandBit(BRAND_MOHN), BRAND_MOHN);
        CHECK(Run(s, 10000).at(0).brand == BRAND_KORO);
    }

    // A due brand waits for a gap at most 5 s, and the grid stays where it was.
    void TestBusy()
    {
        std::uint32_t const one = BrandBit(BRAND_ZETH);
        BrandSchedule gap;
        gap.Start({}, OrderOf({ BRAND_ZETH }), one, BRAND_NONE);
        std::vector<BrandSchedule::Fired> f = Run(gap, 45000, [](std::uint32_t ms) { return ms < 12000; });
        CHECK(f.size() == 2 && f[0].dueMs == 10000 && f[0].atMs == 12000 && f[1].atMs == 40000);
        BrandSchedule wall;
        wall.Start({}, OrderOf({ BRAND_ZETH }), one, BRAND_NONE);
        f = Run(wall, 75000, [](std::uint32_t) { return true; });
        CHECK(f.size() == 3 && f[0].atMs == 15000 && f[1].atMs == 45000 && f[2].atMs == 75000);
        // Cut off while it waited: it has not fired, and the next pull begins with it.
        BrandSchedule cut;
        cut.Start({}, OrderOf({ BRAND_ZETH, BRAND_KORO }), one | BrandBit(BRAND_KORO), BRAND_ZETH);
        CHECK(Run(cut, 12000, [](std::uint32_t) { return true; }).empty());
        CHECK(cut.Due() && cut.Due()->brand == BRAND_KORO && cut.Last() == BRAND_ZETH);
        cut.Stop();
        CHECK(!cut.Due() && Run(cut, 60000).empty());
    }

    // Every fight's own windows (HANDOFF 3.12) for ten minutes: nothing waits longer than 5 s, and no brand is forced
    // into a busy window.
    void TestFights()
    {
        struct Fight
        {
            char const* name;
            Busy busy;
            std::uint32_t longest;          // the longest wait, pinned
        };
        auto const molten = [](std::uint32_t ms)
        {
            // Golemagg's worst case: Molten 30 s, Crusted 20 s, over and over.
            std::uint32_t const at = ms % 50000;
            return at < 30000 && InWindows(kBusyGolemagg, at);
        };
        auto const drought = [](std::uint32_t ms) { return ms >= 60000 && InWindows(kBusyGehennas, ms % 60000); };
        auto const bombs = [](std::uint32_t ms)
        {
            // Geddon: Inferno, and the last 3 s of an 8 s fuse of the bombs at 0:10 and every 75 s after.
            bool const fuse = ms >= 10000 && (ms - 10000) % 75000 < 8000 && EndingSoon(8000 - (ms - 10000) % 75000);
            return InWindows(kBusyGeddon, ms) || fuse;
        };
        std::vector<Fight> const fights{
            { "trash, Lucifron", Never, 0 },
            { "Magmadar", [](std::uint32_t ms) { return InWindows(kBusyMagmadar, ms); }, 4000 },
            { "Gehennas", drought, 0 },
            { "Shazzrah", [](std::uint32_t ms) { return InWindows(kBusyShazzrah, ms); }, 0 },
            { "Geddon", bombs, 0 },
            { "Sulfuron", [](std::uint32_t ms) { return InWindows(kBusySulfuron, ms); }, 0 },
            { "Golemagg", molten, 5000 },
            { "Ragnaros (Smash)", [](std::uint32_t ms) { return InWindows(kBusySmash, ms); }, 3000 },
        };
        for (Fight const& fight : fights)
        {
            BrandSchedule s;
            s.Start({}, OrderOf({ BRAND_KRESS, BRAND_MOHN, BRAND_BLAZ, BRAND_MAZJ, BRAND_ZETH, BRAND_KORO,
                BRAND_THERI }), kBrandMaskAll, BRAND_NONE);
            std::vector<BrandSchedule::Fired> const f = Run(s, kTenMinutes, fight.busy);
            CHECK(f.size() == 20);                          // 0:10 to 9:40
            std::uint32_t longest = 0;
            std::uint32_t waited = 0;
            std::uint32_t forced = 0;
            for (std::size_t i = 0; i < f.size(); ++i)
            {
                CHECK(f[i].dueMs == 10000 + 30000 * i);
                CHECK(f[i].atMs >= f[i].dueMs && f[i].atMs <= f[i].dueMs + kBrandMaxWaitMs);
                CHECK(f[i].brand == i % kBrandCount);
                longest = std::max(longest, f[i].atMs - f[i].dueMs);
                waited += f[i].atMs > f[i].dueMs ? 1 : 0;
                forced += fight.busy(f[i].atMs) ? 1 : 0;
            }
            CHECK(longest == fight.longest);
            std::printf("  %-18s 20 beats, %u waited, longest %.1f s, %u fired into a busy window\n", fight.name,
                waited, longest / 1000.f, forced);
        }
    }

    // The hard mode phase: 0:05, every 20 s, the fixed order; a turned brand never comes back; Kress holds its turn for
    // the hammer while the others go on.
    void TestTurning()
    {
        BrandSchedule s;
        s.Start({ kTurnFirstMs, kTurnPeriodMs, kBrandMaxWaitMs }, TurnOrderPacked(), kBrandMaskAll, BRAND_NONE);
        std::vector<BrandSchedule::Fired> f = Run(s, 130000);
        CHECK(f.size() == 7);
        for (std::size_t i = 0; i < f.size(); ++i)
            CHECK(f[i].brand == kTurnOrder[i] && f[i].atMs == 5000 + 20000 * i);
        s.Retire(BRAND_ZETH);
        s.Retire(BRAND_THERI);
        f = Run(s, 100000);
        std::vector<std::uint32_t> again;
        for (BrandSchedule::Fired const& one : f)
            again.push_back(one.brand);
        CHECK(again == (std::vector<std::uint32_t>{ BRAND_KORO, BRAND_KRESS, BRAND_BLAZ, BRAND_MAZJ, BRAND_MOHN }));

        BrandSchedule h;
        h.Start({ kTurnFirstMs, kTurnPeriodMs, kBrandMaxWaitMs }, TurnOrderPacked(), kBrandMaskAll, BRAND_NONE);
        std::vector<BrandSchedule::Fired> out;
        for (std::uint32_t t = 0; t < 110000; t += kTick)
            for (BrandSchedule::Fired const& one : h.Update(kTick, [](std::uint32_t) { return false; },
                [&h](std::uint32_t b) { return b == BRAND_KRESS && h.ClockMs() < 91000; }))
                out.push_back(one);
        CHECK(out.size() == 6);
        CHECK(out[3].brand == BRAND_BLAZ && out[3].atMs == 85000);              // Kress's beat was 65000
        CHECK(out[4].brand == BRAND_KRESS && out[4].dueMs == 65000 && out[4].atMs == 91000);
        CHECK(out[5].brand == BRAND_MAZJ && out[5].atMs == 105000);
        h.Retire(BRAND_KRESS);
        CHECK(!(h.Held() & BrandBit(BRAND_KRESS)));
    }

    // The rise (StopCarried, then the phase's own Start) with a carried brand due and waiting: neither fires after it,
    // and a stopped schedule holds nothing.
    void TestRiseWithOneDue()
    {
        BrandSchedule s;
        s.Start({}, TurnOrderPacked(), kBrandMaskAll, BRAND_NONE);
        auto const busy = [](std::uint32_t) { return true; };
        auto const free = [](std::uint32_t) { return false; };
        CHECK(s.Update(kBrandFirstMs, busy, free).empty() && s.Due() && s.Due()->brand == BRAND_ZETH);
        s.Stop();
        CHECK(!s.Running() && !s.Due() && s.Held() == 0);
        CHECK(s.Update(60000, free, free).empty());
        s.Start({ kTurnFirstMs, kTurnPeriodMs, kBrandMaxWaitMs }, TurnOrderPacked(), kBrandMaskAll, BRAND_NONE);
        CHECK(s.Update(kTurnFirstMs - kTick, free, free).empty());
        std::vector<BrandSchedule::Fired> const first = s.Update(kTick, free, free);
        CHECK(first.size() == 1 && first[0].brand == kTurnOrder[0]);
    }

    void TestFireswornRow()
    {
        std::uint32_t const blaz = BrandBit(BRAND_BLAZ);
        CHECK(WantsFireswornRow(blaz, false, false) && !WantsFireswornRow(blaz, false, true));
        CHECK(WantsFireswornRow(0, true, false) && !WantsFireswornRow(0, true, true));
        CHECK(!WantsFireswornRow(kBrandMaskAll & ~blaz, false, false));
    }

    void TestWindows()
    {
        CHECK(InWindows(kBusyMagmadar, 2000) && !InWindows(kBusyMagmadar, 6000));
        CHECK(!InWindows(kBusyMagmadar, 10000));            // the first loop has no howl
        CHECK(InWindows(kBusyMagmadar, 30000));             // the second has
        CHECK(InWindows(kBusyMagmadar, 33999) && !InWindows(kBusyMagmadar, 34000));     // to a heroic run's end
        CHECK(!InWindows(kBusyMagmadar, 50000));
        CHECK(!InWindows(kBusyMagmadar, 20000) && InWindows(kBusyMagmadar, 19999));
        CHECK(InWindows(kBusyGolemagg, 10000) && !InWindows(kBusyGolemagg, 20000) && !InWindows(kBusyGolemagg, 60000));
        CHECK(EndingSoon(3000) && !EndingSoon(3001) && !EndingSoon(0));
    }

    // Never both tanks, marked players only when nobody else is left.
    void TestPicks()
    {
        std::vector<BrandCandidate> const raid{ { 1, true, false }, { 2, true, false }, { 3, false, true },
            { 4, false, false }, { 5, false, false } };
        std::uint32_t seed = 1;
        auto const rand = [&seed](std::uint32_t n)
        {
            seed = seed * 1103515245u + 12345u;
            return (seed >> 16) % n;
        };
        for (int i = 0; i < 500; ++i)
        {
            std::vector<std::uint64_t> const two = PickBranded(raid, 2, rand);
            CHECK(two.size() == 2 && two[0] != two[1]);
            std::set<std::uint64_t> const s(two.begin(), two.end());
            CHECK(!(s.count(1) && s.count(2)));
            CHECK(!s.count(3));
        }
        CHECK(PickBranded(raid, 10, rand).size() == 4);     // one tank, the two free ones, the marked one
        CHECK(PickBranded({ { 3, false, true } }, 1, rand).size() == 1);
        CHECK(PickBranded({}, 3, rand).empty());
    }

    // Rule 7: the brands alone at 40 players.
    void TestBudget()
    {
        CHECK(DungeonKit::RaidCount::Targets(40, BrandTune::kKressPer) == 8);
        CHECK(PeakBrandMechanics(DungeonKit::RaidCount::Targets(40, BrandTune::kKressPer)) == 19);
        CHECK(PeakBrandMechanics(DungeonKit::RaidCount::Targets(20, BrandTune::kKressPer)) == 15);
    }

    // The designer's numbers (the brand sections; HANDOFF 3.12).
    void TestNumbers()
    {
        CHECK(kBrandFirstMs == 10000 && kBrandPeriodMs == 30000 && kBrandMaxWaitMs == 5000);
        CHECK(BrandTune::kMohnStacks == 2 && BrandTune::kMohnCap == 5 && BrandTune::kMohnPerDispel == 3);
        CHECK(BrandTune::kBlazHealthPerPlayer == 5000 && BrandTune::kBlazTouchPct == 60.f
            && BrandTune::kBlazKillPct == 40.f);
        CHECK(BrandTune::kZethPct == 60.f && BrandTune::kZethCarrierPct == 30.f && BrandTune::kZethFuseMs == 8000);
        // The chain warns before it burns, and burns long enough to be turned on Ragnaros.
        CHECK(BrandTune::kTheriWarnMs == 2000);
        CHECK(BrandTune::kTheriWarnMs + TurnTune::kChainMs < BrandTune::kTheriLifeMs);
        CHECK(BrandTune::kMazjPct == 40.f && BrandTune::kTheriPct == 40.f && BrandTune::kKressPct == 25.f);
    }
}

int main()
{
    TestBeats();
    TestCarriesOver();
    TestBusy();
    TestFights();
    TestTurning();
    TestRiseWithOneDue();
    TestFireswornRow();
    TestWindows();
    TestPicks();
    TestBudget();
    TestNumbers();
    return Report("mcore_brands_test");
}
