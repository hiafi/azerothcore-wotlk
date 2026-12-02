// Host tests for GalgannLogic.h (Uldaman D6, Galgann Firehammer (7291)): the slice, the four charges (section 7 #21 A),
// the cave-in half circle, the charge pick (live, not busy, distinct, never the last lighting's while another long run
// is open, short runs last), the fuse count and the four-charge cap, the smoke stacks, the firebombs, the normal holds
// ("fuses and bombs never overlap") on a simulated pull, the beat clocks and the warning floors.
#include "../src/Uldaman/GalgannLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <vector>

using namespace UldamanGalgann;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSlice()
    {
        CHECK(kSpellSlice.first == 214950 && kSpellSlice.last == 214989);
        CHECK(SPELL_FUSE_EMBERS == 214950);
        CHECK(SPELL_CHOKING_SMOKE_HIT == 214950 + kSpellCount - 1);
        CHECK(kSpellSlice.Contains(SPELL_FUSE_EMBERS + kSpellCount - 1));
        CHECK(kSpellCount <= kSpellSlice.Size());
        // the tags sit in the drill's Galgann block 80-89
        for (std::uint32_t tag : { uint32_t(TAG_FUSE), uint32_t(TAG_CAVE_IN), uint32_t(TAG_SHAKE),
            uint32_t(TAG_RUBBLE), uint32_t(TAG_FIREBOMB), uint32_t(TAG_SNUFF), uint32_t(TAG_SMOKE),
            uint32_t(TAG_PARK) })
            CHECK(tag >= 80 && tag <= 89);
        for (DrillTag const& d : kDrillTags)
            CHECK(d.tag >= 80 && d.tag <= 89 && d.drillName != nullptr);
    }

    void TestCharges()
    {
        // s7 #21 A: 12 to 17 yd from the middle, pairs 14.6 yd or more apart, inside his room box.
        for (std::size_t i = 0; i < kChargeCount; ++i)
        {
            float const d = DungeonKit::Distance(kChargeSpots[i], kCaveMiddle);
            CHECK(d >= 12.f && d <= 17.1f);
            CHECK(UldamanRework::kGalgannRoom.Contains(kChargeSpots[i].x, kChargeSpots[i].y, -46.f));
            for (std::size_t j = i + 1; j < kChargeCount; ++j)
                CHECK(DungeonKit::Distance(kChargeSpots[i], kChargeSpots[j]) >= 14.5f);
            // the half circle opens toward the middle: a point 4 yd toward the middle is in, 4 yd behind is out
            float const f = ChargeFacing(i);
            CHECK(InCaveIn(i, DungeonKit::Advance(kChargeSpots[i], f, 4.f)));
            CHECK(InCaveIn(i, DungeonKit::Advance(kChargeSpots[i], f, 7.9f)));
            CHECK(!InCaveIn(i, DungeonKit::Advance(kChargeSpots[i], f, 8.5f)));
            CHECK(!InCaveIn(i, DungeonKit::Advance(kChargeSpots[i], f + DungeonKit::kPi, 4.f)));
            // the tank's spot never stands in a cave-in (the middle is 12+ yd from every charge)
            CHECK(!InCaveIn(i, kCaveMiddle));
            // along the wall at 7 yd (90 degrees off the facing) is still the half circle's edge
            CHECK(InCaveIn(i, DungeonKit::Advance(kChargeSpots[i], f + DungeonKit::kPi / 2.f - 0.01f, 7.f)));
        }
        CHECK(Near(Tune::kCaveInDeg, 180.f) && Near(Tune::kCaveInYd, 8.f));
    }

    void TestPick()
    {
        // every roll: live, not busy, distinct, at most the count
        for (std::uint32_t roll = 0; roll < 400; ++roll)
            for (std::uint8_t blown = 0; blown <= kAllCharges; ++blown)
                for (std::uint8_t busy = 0; busy <= kAllCharges; busy = static_cast<std::uint8_t>(busy + 5))
                    for (std::uint32_t count = 1; count <= 2; ++count)
                    {
                        std::vector<std::size_t> const p = PickCharges(blown, busy, 0, kCaveMiddle, count, roll);
                        std::uint32_t const open = CountOf(static_cast<std::uint8_t>(kAllCharges & ~(blown | busy)));
                        CHECK(p.size() == std::min<std::uint32_t>(count, open));
                        std::set<std::size_t> seen;
                        for (std::size_t i : p)
                        {
                            CHECK(i < kChargeCount);
                            CHECK(!(blown & BitOf(i)) && !(busy & BitOf(i)));
                            CHECK(seen.insert(i).second);
                        }
                        CHECK((CanLight(blown, busy)) == (open > 0));
                    }

        // SP "never the last one": with another long run open, the last lighting's charge is never picked
        for (std::uint32_t roll = 0; roll < 400; ++roll)
            for (std::size_t last = 0; last < kChargeCount; ++last)
            {
                std::vector<std::size_t> const p = PickCharges(0, 0, BitOf(last), kCaveMiddle, 1, roll);
                CHECK(p.size() == 1 && p[0] != last);
                // heroic two: neither is last's while three others are open
                std::vector<std::size_t> const two = PickCharges(0, 0, BitOf(last), kCaveMiddle, 2, roll);
                CHECK(two.size() == 2 && two[0] != last && two[1] != last);
            }
        // ... but it is picked when it is the only live charge left
        CHECK((PickCharges(0x7, 0, 0x8, kCaveMiddle, 1, 5) == std::vector<std::size_t>{ 3 }));

        // a run shorter than kMinRunYd is taken only when nothing farther is open: from the spawn (4 yd from charge 0)
        DungeonKit::Vec2 const spawn{ UldamanRework::kGalgannSpawn.x, UldamanRework::kGalgannSpawn.y };
        CHECK(DungeonKit::Distance(spawn, kChargeSpots[0]) < Tune::kMinRunYd);
        for (std::uint32_t roll = 0; roll < 200; ++roll)
        {
            std::vector<std::size_t> const p = PickCharges(0, 0, 0, spawn, 2, roll);
            CHECK(p.size() == 2 && p[0] != 0 && p[1] != 0);
        }
        CHECK((PickCharges(0xE, 0, 0, spawn, 1, 3) == std::vector<std::size_t>{ 0 }));
        // short runs only: the farthest first
        DungeonKit::Vec2 const between{ -10.5f, 407.5f };     // within 10 yd of charges 0 and 1
        CHECK(DungeonKit::Distance(between, kChargeSpots[0]) < Tune::kMinRunYd);
        CHECK(DungeonKit::Distance(between, kChargeSpots[1]) < Tune::kMinRunYd);
        std::vector<std::size_t> const shortOnly = PickCharges(0xC, 0, 0, between, 2, 9);
        CHECK(shortOnly.size() == 2);
        CHECK(DungeonKit::Distance(between, kChargeSpots[shortOnly[0]])
            >= DungeonKit::Distance(between, kChargeSpots[shortOnly[1]]));

        // every live charge is reachable by some roll (the pick is random among the open long runs)
        std::set<std::size_t> hit;
        for (std::uint32_t roll = 0; roll < 200; ++roll)
            hit.insert(PickCharges(0, 0, 0, kCaveMiddle, 1, roll)[0]);
        CHECK(hit.size() == kChargeCount);
        // deterministic in the roll
        CHECK(PickCharges(0x1, 0, 0x2, kCaveMiddle, 2, 77) == PickCharges(0x1, 0, 0x2, kCaveMiddle, 2, 77));
    }

    void TestCountsAndCap()
    {
        CHECK(FuseCount(false, 0) == 1 && FuseCount(false, 1) == 1 && FuseCount(false, 7) == 1);
        CHECK(FuseCount(true, 0) == 1 && FuseCount(true, 1) == 2 && FuseCount(true, 5) == 2);

        // the four-charge cap: lightings blow one charge each until none is left (normal) or two at a time (heroic)
        for (bool heroic : { false, true })
        {
            std::uint8_t blown = 0;
            std::uint8_t last = 0;
            std::uint32_t lightings = 0;
            while (CanLight(blown, 0) && lightings < 10)
            {
                std::vector<std::size_t> const p = PickCharges(blown, 0, last, kCaveMiddle,
                    FuseCount(heroic, lightings), lightings * 31u);
                CHECK(!p.empty());
                last = 0;
                for (std::size_t i : p)
                {
                    blown = static_cast<std::uint8_t>(blown | BitOf(i));
                    last = static_cast<std::uint8_t>(last | BitOf(i));
                }
                ++lightings;
            }
            CHECK(blown == kAllCharges);
            CHECK(lightings == (heroic ? 3u : 4u));     // heroic: 1 + 2 + 1
            CHECK(!CanLight(blown, 0));
            CHECK(SmokeStacks(heroic, blown) == (heroic ? 4u : 0u));
        }
        CHECK(SmokeStacks(true, 0) == 0 && SmokeStacks(true, 0x5) == 2 && SmokeStacks(false, 0x5) == 0);
        CHECK(Near(SmokePct(4), 4.f) && Near(SmokePct(0), 0.f) && Near(SmokePct(1), 1.f));
    }

    void TestBombs()
    {
        CHECK(BombCount(false, 5) == 3 && BombCount(true, 5) == 5);
        CHECK(BombCount(false, 2) == 2 && BombCount(true, 3) == 3 && BombCount(true, 0) == 0);
        CHECK(ThrowDelayMs(0.f) == Tune::kBombFlightMs);
        CHECK(ThrowDelayMs(30.f) == 0 && ThrowDelayMs(60.f) == 0);
        CHECK(ThrowDelayMs(15.f) == Tune::kBombFlightMs - 1000);
        CHECK(Near(Tune::kBombYd, 5.f));
    }

    void TestTimers()
    {
        CHECK(NextDue(15000, 30000, 15000) == 45000);
        CHECK(NextDue(15000, 30000, 40000) == 55000);       // a held beat keeps half a period from the hold's end
        CHECK(CaveInWarnMs(17.f, 3.f) == 5000 + Tune::kCaveInMarginMs);     // 15 yd of run after the 2 yd reach
        CHECK(CaveInWarnMs(14.f, 4.f) == 3000 + Tune::kCaveInMarginMs);
        // a run under the floor waits first: the warning never drops below the floor plus half a second
        CHECK(FuseWaitMs(1.f, 4.f) == Tune::kMinFuseWarnMs && FuseRunMs(1.f, 4.f) == 0);
        CHECK(CaveInWarnMs(1.f, 4.f) == Tune::kMinFuseWarnMs + Tune::kCaveInMarginMs);
        CHECK(FuseWaitMs(6.f, 4.f) == Tune::kMinFuseWarnMs - 1000 && FuseWaitMs(17.f, 3.f) == 0);
        for (float d = 0.f; d <= 30.f; d += 0.25f)
            for (bool heroic : { false, true })
                CHECK(FuseWaitMs(d, Tune::kFuseSpeed(heroic)) + FuseRunMs(d, Tune::kFuseSpeed(heroic))
                    >= UldamanRework::kWarningFloorMs + 500);
        // the shortest run (kMinRunYd at heroic's 4 yd/s) is a warning plus half a second
        CHECK(CaveInWarnMs(Tune::kMinRunYd, Tune::kFuseSpeed(true)) - Tune::kCaveInMarginMs
            >= UldamanRework::kWarningFloorMs + 500);
        // every charge from the middle (the bots' park): 12 to 17 yd, 3.3 to 5 s on normal, 2.5 to 3.8 s heroic
        for (std::size_t i = 0; i < kChargeCount; ++i)
        {
            float const d = DungeonKit::Distance(kCaveMiddle, kChargeSpots[i]);
            CHECK(CaveInWarnMs(d, Tune::kFuseSpeed(true)) >= UldamanRework::kWarningFloorMs + 500);
            CHECK(CaveInWarnMs(d, Tune::kFuseSpeed(false)) <= 5500);
        }
        // SP: fuses every 30 s (heroic 22) from 15 s, bombs every 15 s (heroic 12) from 8 s, Amplify every 20 s from 5
        CHECK(Tune::kFuseFirstMs == 15000 && Tune::kFuseEveryMs(false) == 30000 && Tune::kFuseEveryMs(true) == 22000);
        CHECK(Tune::kBombFirstMs == 8000 && Tune::kBombEveryMs(false) == 15000 && Tune::kBombEveryMs(true) == 12000);
        CHECK(Tune::kAmplifyFirstMs == 5000 && Tune::kAmplifyEveryMs == 20000 && Tune::kAmplifyMs == 15000);
        CHECK(Near(Tune::kFuseSpeed(false), 3.f) && Near(Tune::kFuseSpeed(true), 4.f));
        // the percents (SP Build spec)
        CHECK(Near(Tune::kSnuffPct(false), 15.f) && Near(Tune::kSnuffPct(true), 25.f));
        CHECK(Near(Tune::kBlastPct(false), 50.f) && Near(Tune::kBlastPct(true), 75.f));
        CHECK(Near(Tune::kShakePct(false), 10.f) && Near(Tune::kShakePct(true), 15.f));
        CHECK(Near(Tune::kRubblePct(false), 10.f) && Near(Tune::kRubblePct(true), 20.f));
        CHECK(Near(Tune::kBombPct(false), 30.f) && Near(Tune::kBombPct(true), 45.f));
        CHECK(Near(Tune::kAmplifyTakenPct, 50.f));
        CHECK(Tune::kRubbleTickMs >= UldamanRework::kWarningFloorMs - 500);
    }

    // R-2-S2B M1: the heads start kFuseStartYd out along their lines (never on his center), and one player never
    // snuffs both heads of a lighting (the kit's retakeGap outlasts a heroic head's life from the park).
    void TestFuseStart()
    {
        CHECK(Near(Tune::kFuseStartYd, 3.f));
        for (std::size_t i = 0; i < kChargeCount; ++i)
        {
            DungeonKit::Vec2 const s = FuseStart(kCaveMiddle, kChargeSpots[i]);
            float const d = DungeonKit::Distance(kCaveMiddle, kChargeSpots[i]);
            CHECK(Near(DungeonKit::Distance(kCaveMiddle, s), Tune::kFuseStartYd));
            CHECK(Near(DungeonKit::Distance(s, kChargeSpots[i]), d - Tune::kFuseStartYd));    // on the line
            // out of a 2 yd touch of anyone standing on his center
            CHECK(DungeonKit::Distance(kCaveMiddle, s) > Tune::kFuseTouchYd);
            // the life of a heroic head from the park, all of it inside the retake gap
            CHECK(CaveInWarnMs(d - Tune::kFuseStartYd, Tune::kFuseSpeed(true)) < Tune::kFuseRetakeMs);
            // every pair of heads from the park starts 3 yd or more apart (never one spot at his feet)
            for (std::size_t j = i + 1; j < kChargeCount; ++j)
                CHECK(DungeonKit::Distance(s, FuseStart(kCaveMiddle, kChargeSpots[j])) >= 3.f);
        }
        // before the fix both heads spawned on him: 0 yd apart (one touch took both)
        CHECK(Tune::kFuseRetakeMs < Tune::kFuseEveryMs(true));
        // a charge at his feet: the head starts no farther than its reach allows (here: on him)
        DungeonKit::Vec2 const nearSpot{ kCaveMiddle.x + 1.5f, kCaveMiddle.y };
        CHECK(Near(DungeonKit::Distance(kCaveMiddle, FuseStart(kCaveMiddle, nearSpot)), 0.f));
        DungeonKit::Vec2 const fourOut{ kCaveMiddle.x + 4.f, kCaveMiddle.y };
        CHECK(Near(DungeonKit::Distance(kCaveMiddle, FuseStart(kCaveMiddle, fourOut)), 2.f));
    }

    // A simulated normal pull: fuses burn their straight run (12 to 17 yd at 3 yd/s), bombs fly 2 s. No volley starts
    // while a head burns and no head is lit while bombs fly (SP: "fuses and bombs never overlap"); heroic never holds.
    void TestNormalHolds()
    {
        for (bool heroic : { false, true })
        {
            std::uint32_t fuseAt = Tune::kFuseFirstMs;
            std::uint32_t bombAt = Tune::kBombFirstMs;
            std::uint32_t burnUntil = 0;
            std::uint32_t landAt = 0;
            std::uint32_t volleys = 0;
            std::uint32_t lightings = 0;
            std::uint32_t overlaps = 0;
            std::uint8_t blown = 0;
            for (std::uint32_t now = 0; now <= 180000; now += 100)
            {
                bool const burning = now < burnUntil;
                if (now >= fuseAt && CanLight(blown, 0))
                {
                    if (HoldFuse(heroic, now, landAt))
                        continue;
                    std::vector<std::size_t> const p = PickCharges(blown, 0, 0, kCaveMiddle,
                        FuseCount(heroic, lightings), now);
                    float run = 0.f;
                    for (std::size_t i : p)
                        run = std::max(run, DungeonKit::Distance(kCaveMiddle, kChargeSpots[i]));
                    burnUntil = now + static_cast<std::uint32_t>(run / Tune::kFuseSpeed(heroic) * 1000.f);
                    if (!heroic && now < landAt)
                        ++overlaps;
                    // a third of the fuses get through (the cap is reached either way)
                    if (lightings % 3 == 2)
                        for (std::size_t i : p)
                            blown = static_cast<std::uint8_t>(blown | BitOf(i));
                    fuseAt = NextDue(fuseAt, Tune::kFuseEveryMs(heroic), now);
                    ++lightings;
                    continue;
                }
                if (now >= bombAt)
                {
                    if (HoldBombs(heroic, burning))
                        continue;
                    if (!heroic && burning)
                        ++overlaps;
                    landAt = now + Tune::kBombFlightMs;
                    bombAt = NextDue(bombAt, Tune::kBombEveryMs(heroic), now);
                    ++volleys;
                }
            }
            CHECK(overlaps == 0);
            CHECK(volleys >= (heroic ? 13u : 10u));
            CHECK(lightings >= 5u);
        }
        CHECK(HoldBombs(false, true) && !HoldBombs(true, true) && !HoldBombs(false, false));
        CHECK(HoldFuse(false, 1000, 2000) && !HoldFuse(true, 1000, 2000) && !HoldFuse(false, 2000, 2000));
    }
}

int main()
{
    TestSlice();
    TestCharges();
    TestPick();
    TestCountsAndCap();
    TestBombs();
    TestTimers();
    TestFuseStart();
    TestNormalHolds();
    return Report("uldaman_galgann_test");
}
