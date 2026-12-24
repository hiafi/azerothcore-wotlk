// Host tests for ShazzrahLogic.h and PortalPairsLogic.h (D5, Shazzrah): the loop, the deals, the heat, the bots' ends,
// whom he lands on, the portals' links, the registry's budget and the brand beats against his busy window.
#include "../src/MoltenCore/BrandsLogic.h"
#include "../src/MoltenCore/PortalPairsLogic.h"
#include "../src/MoltenCore/ShazzrahLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

using namespace McShazzrah;

namespace
{
    constexpr std::uint32_t kTick = 100;
    constexpr Vec2 kBoss{ 587.303f, -801.975f };
    constexpr float kBossZ = -205.158f;

    using Times = std::vector<std::uint32_t>;

    struct Seen
    {
        Times cast, swing, fill, land, curse, orb, deal, counter, lock, pulse, ward;
    };

    float Yd(Vec2 const& a, Vec2 const& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    Seen Run(GateLoop& loop, std::uint32_t ms)
    {
        Seen out;
        for (std::uint32_t t = kTick; t <= ms; t += kTick)
        {
            LoopStep const s = loop.Update(kTick);
            auto const note = [t](bool on, Times& to) { if (on) to.push_back(t); };
            note(s.cast, out.cast);
            note(s.swing, out.swing);
            note(s.fill, out.fill);
            note(s.land, out.land);
            note(s.curse, out.curse);
            note(s.orb, out.orb);
            note(s.deal, out.deal);
            note(s.counter, out.counter);
            note(s.lock, out.lock);
            note(s.pulse, out.pulse);
            note(s.ward, out.ward);
        }
        return out;
    }

    void TestSlot()
    {
        CHECK(kSlot == SLOT_SHAZZRAH);
        CHECK(kBossEntries[kSlot] == NPC_SHAZZRAH);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
        for (std::uint32_t id = kSpellFirst; id <= kSpellLast; ++id)
            CHECK(kSpellsShazzrah.Contains(id));

        for (std::uint32_t tag = TAG_WAY_OUT; tag <= TAG_LANDING_TANK; ++tag)
            CHECK(kDrillTagsShazzrah.Contains(tag));
    }

    void TestLoop()
    {
        GateLoop loop;
        loop.Start(true);
        Seen const s = Run(loop, 60000);
        CHECK(s.cast == (Times{ 20000, 50000 }));
        CHECK(s.swing == (Times{ 24000, 54000 }));
        CHECK(s.fill == (Times{ 28000, 58000 }));
        CHECK(s.land == (Times{ 29000, 59000 }));
        CHECK(s.curse == (Times{ 2000, 32000 }));
        CHECK(s.orb == (Times{ 4000, 13000, 34000, 43000 }));
        CHECK(s.deal == (Times{ 5000, 35000 }));
        CHECK(s.counter == (Times{ 8000, 38000 }));
        CHECK(s.lock == (Times{ 10000, 40000 }));
        CHECK(s.pulse.size() == 12 && s.pulse.front() == 5000 && s.pulse.back() == 60000);
        CHECK(s.ward == (Times{ 5000, 25000, 45000 }));

        loop.Start(false);
        Seen const n = Run(loop, 60000);
        CHECK(n.swing.empty() && n.deal.empty());
        CHECK(n.cast == s.cast && n.fill == s.fill && n.orb == s.orb);

        // No orb is inside at a cast, and nothing else runs over a Counterspell.
        CHECK(Tune::kOrbAgainMs + Tune::kOrbMs < Tune::kLoopMs);
        CHECK(Tune::kOrbAtMs + Tune::kOrbMs < Tune::kCounterAtMs);
        CHECK(Tune::kCounterAtMs + Tune::kCounterCastMs < Tune::kOrbAgainMs);
        CHECK(Tune::kFixateMs + Tune::kLandAtMs <= Tune::kOrbAtMs);
        CHECK(Tune::kTransitMs > Tune::kCastMs);
    }

    // A lag spike never loses an event, nor repeats one.
    void TestLongStep()
    {
        GateLoop loop;
        loop.Start(true);
        LoopStep s = loop.Update(24500);            // 0:10 -> 0:04.5 of the next
        CHECK(s.cast && s.swing && !s.fill && s.orb && s.counter && s.lock);
        s = loop.Update(4000);
        CHECK(!s.cast && !s.swing && s.fill && !s.land);
        s = loop.Update(kTick);
        CHECK(!s.fill && !s.land);
        // `.dbtest cast`: only the cast is left of the loop.
        loop.Jump(Tune::kLoopMs - 1000);
        s = loop.Update(1000);
        CHECK(s.cast && !s.orb && !s.lock && loop.Ms() == 0);
    }

    void TestDeals()
    {
        for (Pairs const& pairs : kDeals)
        {
            std::set<std::uint32_t> ends;
            for (std::uint32_t end = 0; end < kGates; ++end)
            {
                std::uint32_t const to = PartnerOf(pairs, end);
                ends.insert(to);
                CHECK(to != end && PartnerOf(pairs, to) == end && PairOf(pairs, to) == PairOf(pairs, end));
            }
            CHECK(ends.size() == kGates);
        }
        for (std::uint32_t now = 0; now < kDeals.size(); ++now)
        {
            CHECK(NextDeal(now, 0) != now && NextDeal(now, 1) != now);
            CHECK(NextDeal(now, 0) != NextDeal(now, 1));
            CHECK(NextDeal(now, 0) < kDeals.size() && NextDeal(now, 1) < kDeals.size());
        }
    }

    // The square on his floor (HANDOFF 3.7) and what his spells do to it.
    void TestSquare()
    {
        Arena const room = ArenaFor(kSlot);
        CHECK(room.Contains(kBoss, kBossZ));
        for (std::size_t i = 0; i < kGates; ++i)
        {
            Vec2 const& at = kCorners[i];
            CHECK(room.Contains(at, kFloorZ));
            CHECK(std::fabs(Yd(at, kCorners[(i + 1) % kGates]) - 35.f) < 1.f);
            CHECK(std::fabs(Yd(at, kCorners[(i + 2) % kGates]) - 50.f) < 1.f);
            CHECK(std::fabs(Yd(at, kSquareCenter) - 25.f) < 1.f);
            // Whoever comes out there stands on it; an orb's 10 yd there never reaches the next corner's 10 yd.
            for (std::uint32_t n = 0; n < 40; ++n)
                CHECK(room.Contains(MoltenCoreKit::ExitSpot(at, n, Tune::kExitYd), kFloorZ));
        }
        CHECK(2 * Tune::kOrbRadius < 34.f);
    }

    // From anywhere in the square to the farther end of any pair, in the time the bots have: the whole cast on normal,
    // and on heroic they start at once and wait there for the swing.
    void TestRun()
    {
        float longest = 0.f;
        for (Vec2 const& from : kCorners)
            for (Vec2 const& to : kCorners)
                longest = std::max(longest, Yd(from, to));

        float const needMs = (longest - Tune::kBotEnterYd) / Tune::kRunYdPerSec * 1000.f;
        std::printf("shazzrah: the longest run %.1f yd, %.1f s of the %u s cast\n", longest, needMs / 1000.f,
            Tune::kCastMs / 1000);
        CHECK(needMs + 1000.f < static_cast<float>(Tune::kCastMs));
        CHECK(Tune::kSwingAtMs + Tune::kBotAfterSwingMs + 3000 < Tune::kCastMs);
        // Off his landing in its warning, from its middle.
        CHECK(Tune::kLandRadius / Tune::kRunYdPerSec * 1000.f <= static_cast<float>(Tune::kLandWarnMs));
        CHECK(Tune::kCurseBurstRadius / Tune::kRunYdPerSec * 1000.f <= static_cast<float>(Tune::kCurseBurstWarnMs));
    }

    void TestHeat()
    {
        HeatClock heat;
        CHECK(!heat.Hot(0, 1));
        heat.Orb(0, 2);
        CHECK(heat.OrbInside() && heat.Hot(0, 2) && heat.Hot(2, 0) && !heat.Hot(1, 3));
        // Dealt again while it is inside: both pairs that touch its way are hot.
        CHECK(heat.Hot(0, 1) && heat.Hot(2, 3));
        heat.Update(Tune::kOrbMs - 1);
        CHECK(heat.Hot(0, 2));
        heat.Update(1000);
        CHECK(!heat.OrbInside() && !heat.Hot(0, 2));
        heat.Orb(1, 3);
        heat.Reset();
        CHECK(!heat.Hot(1, 3));
    }

    Runner Make(Duty duty, float a, float b, bool cursed = false)
    {
        return { duty, cursed, { a, b } };
    }

    void TestEnds()
    {
        CHECK(AssignEnds({}, true).empty());
        // Both tanks nearer to end 0: the one with the shorter way to 1 goes there.
        std::vector<Runner> raid{ Make(Duty::Tank, 5.f, 40.f), Make(Duty::Tank, 6.f, 20.f),
            Make(Duty::Healer, 5.f, 30.f), Make(Duty::Healer, 5.f, 29.f), Make(Duty::Healer, 5.f, 10.f),
            Make(Duty::Healer, 5.f, 12.f), Make(Duty::Damage, 5.f, 10.f), Make(Duty::Damage, 30.f, 10.f) };
        std::vector<std::uint8_t> ends = AssignEnds(raid, false);
        CHECK(ends == (std::vector<std::uint8_t>{ 0, 1, 0, 0, 1, 1, 0, 1 }));

        // Heroic with nobody cursed is the same.
        CHECK(AssignEnds(raid, true) == ends);

        // One curse: that one alone at one end, the tanks still one each.
        raid[7].cursed = true;
        ends = AssignEnds(raid, true);
        for (std::size_t i = 2; i < 7; ++i)
            CHECK(ends[i] == 1 - ends[7]);

        CHECK(ends[7] == 1 && ends[0] != ends[1]);

        // A cursed tank goes with the cursed.
        raid[0].cursed = true;
        ends = AssignEnds(raid, true);
        CHECK(ends[0] == ends[7] && ends[1] != ends[7]);
        // On normal the curse says nothing.
        CHECK(AssignEnds(raid, false) == (std::vector<std::uint8_t>{ 0, 1, 0, 0, 1, 1, 0, 1 }));

        // Every size and mix: two tanks split, healers within one of even.
        for (std::size_t healers = 1; healers <= 10; ++healers)
        {
            std::vector<Runner> r{ Make(Duty::Tank, 1.f, 2.f), Make(Duty::Tank, 1.f, 2.f) };
            for (std::size_t i = 0; i < healers; ++i)
                r.push_back(Make(Duty::Healer, 3.f, 9.f));

            std::vector<std::uint8_t> const e = AssignEnds(r, false);
            std::size_t const at0 = static_cast<std::size_t>(std::count(e.begin() + 2, e.end(), 0));
            CHECK(e[0] != e[1]);
            CHECK(at0 >= healers - at0 && at0 - (healers - at0) <= 1);
        }
    }

    void TestNearest()
    {
        CHECK(PickNearest({}) == 0);
        CHECK(PickNearest({ { 9.f, false }, { 3.f, false }, { 5.f, false } }) == 1);
        CHECK(PickNearest({ { 0.f, false }, { 3.f, true }, { 1.f, false } }) == 1);     // they come out on one spot
        CHECK(PickNearest({ { 2.f, false }, { 30.f, true } }) == 0);                    // no tank there: the nearest
        CHECK(PickNearest({ { 7.f, true }, { 4.f, true } }) == 1);
    }

    void TestLinks()
    {
        MoltenCoreKit::PortalLinks links;
        for (std::uint32_t i = 0; i < 4; ++i)
            CHECK(links.Add() == i);

        CHECK(links.Partner(0) == MoltenCoreKit::kNoPortal);
        CHECK(!links.Link(0, 0) && !links.Link(0, 4));
        CHECK(links.Link(0, 1) && links.Link(2, 3));
        CHECK(links.Partner(1) == 0 && links.Partner(3) == 2);
        // Dealt over a standing deal: no end keeps a dead partner.
        CHECK(links.Link(1, 2));
        CHECK(links.Partner(1) == 2 && links.Partner(0) == MoltenCoreKit::kNoPortal);
        CHECK(links.Partner(3) == MoltenCoreKit::kNoPortal);
        CHECK(links.Link(3, 0) && links.Partner(0) == 3);
        links.Unlink(1);
        CHECK(links.Partner(2) == MoltenCoreKit::kNoPortal && links.Partner(9) == MoltenCoreKit::kNoPortal);
        links.Clear();
        CHECK(links.Count() == 0 && links.Add() == 0);

        for (std::uint32_t n = 0; n < 16; ++n)
        {
            Vec2 const at = MoltenCoreKit::ExitSpot({ 10.f, 20.f }, n, 3.f);
            CHECK(std::fabs(Yd(at, { 10.f, 20.f }) - 3.f) < 0.01f);
            for (std::uint32_t m = 0; m < n; ++m)
                CHECK(Yd(at, MoltenCoreKit::ExitSpot({ 10.f, 20.f }, m, 3.f)) > 1.f);
        }
    }

    void TestNumbers()
    {
        CHECK(ExplosionPct(false) == 90.f && ExplosionPct(true) == 100.f);
        CHECK(kHealthPerPlayer[kSlot].normal == 350000 && kHealthPerPlayer[kSlot].heroic == 400000);
        // A cursed player takes his pulses and lives; the curse and an orb together leave a fifth.
        CHECK(2.f * Tune::kPulsePct + 2.f * Tune::kOrbPct <= 100.f);
        CHECK(Tune::kBotEnterYd < Tune::kUseYd);
        CHECK(Tune::kTankTieYd >= 2.f * Tune::kExitYd);
    }

    // 256 mechanics a map: 40 players and every brand but his own.
    void TestBudget()
    {
        std::uint32_t const brands = MoltenCoreKit::PeakBrandMechanics(8);
        std::printf("shazzrah peak at 40: own %u, brands %u\n", PeakMechanics(), brands);
        CHECK(PeakMechanics() + brands < 80);
    }

    // The window is the 9 s of the cast and the step, the wait 5 s: a beat due in its first 4 s is forced in.
    void TestBrandBeats()
    {
        CHECK((BrandsAgainst(kSlot, kBrandMaskAll) & BrandBit(BRAND_MAZJ)) == 0);
        GateLoop loop;
        loop.Start(false);
        MoltenCoreKit::BrandSchedule beats;
        beats.Start({}, 0, 0x3F, BRAND_NONE);
        std::uint32_t fired = 0;
        std::uint32_t late = 0;
        std::uint32_t forced = 0;
        std::uint32_t maxWait = 0;
        std::uint32_t earliest = Tune::kLoopMs;
        for (std::uint32_t t = kTick; t <= 600000; t += kTick)
        {
            loop.Update(kTick);
            auto const busy = [&loop](std::uint32_t)
            {
                return MoltenCoreKit::InWindows(MoltenCoreKit::kBusyShazzrah, loop.Ms());
            };
            for (MoltenCoreKit::BrandSchedule::Fired const& f : beats.Update(kTick, busy,
                [](std::uint32_t) { return false; }))
            {
                ++fired;
                late += f.atMs > f.dueMs;
                maxWait = std::max(maxWait, f.atMs - f.dueMs);
                if (busy(f.brand))
                {
                    ++forced;
                    earliest = std::min(earliest, loop.Ms());
                }
            }
        }
        std::printf("shazzrah beats: %u fired, %u waited, %u forced in, longest wait %u ms, earliest forced %u ms\n",
            fired, late, forced, maxWait, earliest);
        CHECK(fired >= 19);
        CHECK(maxWait <= MoltenCoreKit::kBrandMaxWaitMs);
        // Never in the first half of a cast, while the raid still runs.
        CHECK(forced == 0 || earliest >= MoltenCoreKit::kBrandMaxWaitMs - kTick);
    }
}

int main()
{
    TestSlot();
    TestLoop();
    TestLongStep();
    TestDeals();
    TestSquare();
    TestRun();
    TestHeat();
    TestEnds();
    TestNearest();
    TestLinks();
    TestNumbers();
    TestBudget();
    TestBrandBeats();
    return Report("mcore_shazzrah_test");
}
