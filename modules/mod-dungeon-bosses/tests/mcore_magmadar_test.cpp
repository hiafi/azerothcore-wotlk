// Host tests for MagmadarLogic.h (D2, Magmadar): the 20 s loop and its howls, the brands' busy windows against it, the
// breath's cone, the chain, the next lane and the marks' places on the real floor.
#include "../src/MoltenCore/BrandsLogic.h"
#include "../src/MoltenCore/MagmadarLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

using namespace McMagmadar;

namespace
{
    PoolSpot At(std::uint32_t id, float x, float y)
    {
        return { id, { x, y }, Tune::kPoolYd };
    }

    PoolSpot InLane(std::uint32_t id, float deg, float yd)
    {
        Vec2 const p = DungeonKit::Advance(Post(), Rad(deg), yd);
        return At(id, p.x, p.y);
    }

    bool Has(std::vector<std::uint32_t> const& ids, std::uint32_t id)
    {
        return std::find(ids.begin(), ids.end(), id) != ids.end();
    }

    void TestSlot()
    {
        CHECK(kSlot == SLOT_MAGMADAR);
        CHECK(kBossEntries[kSlot] == NPC_MAGMADAR);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
        CHECK(kHealthPerPlayer[kSlot].normal == 335000);
        CHECK(kHealthPerPlayer[kSlot].heroic == 400000);
    }

    void TestIds()
    {
        CHECK(kSpellFirst >= kSpellsMagmadar.first && kSpellLast <= kSpellsMagmadar.last);
        CHECK(TAG_BOMB == kDrillTagsMagmadar.first);
        CHECK(TAG_TANK_SPOT < 1646);        // 1646 to 1649: G0's drills
    }

    // Every beat of the first six loops, one update at a time.
    std::vector<std::pair<std::uint32_t, Beat>> Run(std::uint32_t untilMs, std::uint32_t stepMs)
    {
        LoopClock clock;
        std::vector<std::pair<std::uint32_t, Beat>> out;
        for (std::uint32_t ms = 0; ms <= untilMs; ms += stepMs)
            for (Beat const beat : clock.Due(ms))
                out.emplace_back(ms, beat);
        return out;
    }

    std::vector<std::uint32_t> TimesOf(std::vector<std::pair<std::uint32_t, Beat>> const& log, Beat beat)
    {
        std::vector<std::uint32_t> out;
        for (auto const& [ms, b] : log)
            if (b == beat)
                out.push_back(ms);
        return out;
    }

    void TestClock()
    {
        auto const log = Run(80000, 100);
        CHECK(TimesOf(log, Beat::Marks) == (std::vector<std::uint32_t>{ 2000, 22000, 42000, 62000 }));
        CHECK(TimesOf(log, Beat::Frenzy) == (std::vector<std::uint32_t>{ 12000, 32000, 52000, 72000 }));
        CHECK(TimesOf(log, Beat::NextLane) == (std::vector<std::uint32_t>{ 14000, 34000, 54000, 74000 }));
        CHECK(TimesOf(log, Beat::Breath) == (std::vector<std::uint32_t>{ 18000, 38000, 58000, 78000 }));
        CHECK(TimesOf(log, Beat::Land) == (std::vector<std::uint32_t>{ 20000, 40000, 60000, 80000 }));
        // Every second loop, the first at 0:27; the hint 6 s before the run.
        CHECK(TimesOf(log, Beat::HowlHint) == (std::vector<std::uint32_t>{ 24000, 64000 }));
        CHECK(TimesOf(log, Beat::Howl) == (std::vector<std::uint32_t>{ 27000, 67000 }));
        CHECK(TimesOf(log, Beat::Flight) == (std::vector<std::uint32_t>{ 30000, 70000 }));
        // In order, and the last beat of a loop is the breath's landing.
        CHECK(std::is_sorted(log.begin(), log.end(), [](auto const& a, auto const& b) { return a.first < b.first; }));
        CHECK(log.back().second == Beat::Land);
        // A long hitch drops nothing and moves nothing.
        LoopClock late;
        CHECK(late.Due(41000).size() == 13);        // 5 beats, then 8
        CHECK(late.NextAtMs() == 42000);
        CHECK(late.Loop() == 2);
        for (BeatAt const& b : kBeats)
            CHECK(std::string(BeatName(b.beat)) != "?");
        CHECK(!HowlLoop(0) && HowlLoop(1) && !HowlLoop(2) && HowlLoop(3));
        // The run is over before the off tank is sent to the next lane, on heroic too.
        CHECK(Tune::kHowlAtMs + Tune::kHowlCastMs + Tune::kPanicMs == 13000);
        CHECK(Tune::kHowlAtMs + Tune::kHowlCastMs + Tune::kPanicHeroicMs <= Tune::kNextLaneAtMs);
        // The Frenzy ends as the breath lands; Scorched has run out before its tank's next turn (40 s).
        CHECK(Tune::kFrenzyAtMs + Tune::kFrenzyMs == Tune::kLoopMs);
        CHECK(Tune::kBreathAtMs + Tune::kBreathCastMs == Tune::kLoopMs);
        CHECK(Tune::kScorchedMs < 2 * Tune::kLoopMs);
    }

    // The brands' table (KT-MC) covers every moment of his that has no room for one.
    void TestBusyWindows()
    {
        using MoltenCoreKit::InWindows;
        using MoltenCoreKit::kBusyMagmadar;
        for (auto const& [ms, beat] : Run(200000, 100))
        {
            if (beat == Beat::Marks || beat == Beat::Howl || beat == Beat::Flight || beat == Beat::Breath)
                CHECK(InWindows(kBusyMagmadar, ms));
            if (beat == Beat::Land)
                CHECK(!InWindows(kBusyMagmadar, ms));
        }
        CHECK(!InWindows(kBusyMagmadar, 8000));     // no howl in the first loop
    }

    void TestCounts()
    {
        CHECK(BombPer(false) == 5 && BombPer(true) == 4);
        CHECK(std::fabs(FlightYd(false) - 21.f) < 0.01f);
        CHECK(std::fabs(FlightYd(true) - 28.f) < 0.01f);
        CHECK(PanicSpell(false) == SPELL_PANIC && PanicSpell(true) == SPELL_PANIC_HEROIC);
    }

    void TestCone()
    {
        Vec2 const source = Post();
        float const facing = Rad(180.f);
        auto touches = [&](float deg, float yd) { return ConeTouches(source, facing, InLane(1, deg, yd).at, 4.f); };
        CHECK(touches(180.f, 20.f));
        CHECK(touches(180.f, 38.9f));       // its near edge is inside 35 yd
        CHECK(!touches(180.f, 39.1f));
        CHECK(touches(180.f + 27.f + 11.f, 20.f));      // asin(4 / 20) is 11.5 degrees
        CHECK(!touches(180.f + 27.f + 12.f, 20.f));
        CHECK(touches(0.f, 3.f));           // under him
        CHECK(!touches(0.f, 10.f));
        CHECK(touches(180.f - 38.f, 20.f));
    }

    void TestChain()
    {
        // A line 7 yd apart, one pool off it.
        std::vector<PoolSpot> const pools{ At(1, 0.f, 0.f), At(2, 7.f, 0.f), At(3, 14.f, 0.f), At(4, 14.f, 8.f),
            At(5, 30.f, 0.f) };
        CHECK(Burned(pools, { 1 }, false) == (std::vector<std::uint32_t>{ 1 }));
        std::vector<std::uint32_t> const all = Burned(pools, { 1 }, true);
        CHECK(all.size() == 4);
        CHECK(Has(all, 4) && !Has(all, 5));
        // Two lit at once count a shared neighbor once.
        CHECK(Burned(pools, { 1, 3 }, true).size() == 4);
        CHECK(Burned(pools, {}, true).empty());
    }

    // The breath's two halves mean one tank, whichever of the two clocks is first.
    void TestBreathBlow()
    {
        constexpr std::uint64_t kOld = 11;
        BreathBlow b;
        CHECK(!b.Lands(0) && !b.Lands(100000));     // no breath

        // The cone resolves a tick before the clock, a taunt comes between: still the old tank, once.
        b.Cast(true);
        b.Resolved({ kOld, { 1.f, 2.f }, 3.f });
        CHECK(!b.Lands(19900));
        b.Due(20000);
        CHECK(b.Lands(20000));
        std::optional<BreathBlow::Aim> aim = b.Take();
        CHECK(aim && aim->victim == kOld && aim->at.x == 1.f && aim->facing == 3.f);
        CHECK(!b.Lands(20100) && !b.Lands(60000));

        // The clock first: it waits for the cone.
        b.Cast(true);
        b.Due(40000);
        CHECK(!b.Lands(40000) && !b.Lands(40400));
        b.Resolved({ kOld, {}, 0.f });
        b.Resolved({ 12, {}, 0.f });                // only the first tells
        CHECK(b.Lands(40100));
        aim = b.Take();
        CHECK(aim && aim->victim == kOld);

        // A cone that never tells: half a second, then without it. One the registry refused: at once.
        b.Cast(true);
        b.Due(60000);
        CHECK(!b.Lands(60499) && b.Lands(60500) && !b.Take());
        b.Cast(false);
        b.Due(80000);
        CHECK(b.Lands(80000) && !b.Take());
        // Well before the next marks look at the lane.
        CHECK(Tune::kBreathLateMs < Tune::kMarksAtMs);
    }

    void TestNextLane()
    {
        Vec2 const source = Post();
        // Nothing left standing: the two usual lanes in turn.
        CHECK(NextLane(145, {}, source, false) == 200);
        CHECK(NextLane(200, {}, source, false) == 145);
        // Always far enough for the off tank to stand outside the cone, always on the good floor.
        std::vector<PoolSpot> const mess{ InLane(1, 170.f, 20.f), InLane(2, 172.f, 28.f), InLane(3, 215.f, 20.f),
            InLane(4, 130.f, 25.f) };
        for (int lane = Tune::kLaneMinDeg; lane <= Tune::kLaneMaxDeg; lane += Tune::kLaneStepDeg)
            for (bool const heroic : { false, true })
            {
                int const next = NextLane(lane, mess, source, heroic);
                CHECK(std::abs(next - lane) >= Tune::kLaneApartDeg);
                CHECK(next >= Tune::kLaneMinDeg && next <= Tune::kLaneMaxDeg);
                CHECK(std::abs(next - lane) * 2 > int(Tune::kBreathAngleDeg));
            }
        // The fullest lane wins over the usual one, and what this breath burns does not count.
        std::vector<PoolSpot> const west{ InLane(1, 120.f, 20.f), InLane(2, 200.f, 20.f), InLane(3, 195.f, 28.f) };
        int const lane = NextLane(200, west, source, false);
        CHECK(ConeTouches(source, Rad(float(lane)), west[0].at, 4.f));
    }

    void TestSpots()
    {
        Vec2 const source = Post();
        DungeonKit::Arena const room = ArenaFor(kSlot);
        for (int lane = Tune::kLaneMinDeg; lane <= Tune::kLaneMaxDeg; lane += Tune::kLaneStepDeg)
        {
            Vec2 const head = LaneHead(source, lane);
            CHECK(room.Contains(head, kBossSpots[kSlot].z));
            std::vector<Vec2> const spots = BombSpots(source, lane, 10, {});
            // 40 players on heroic: 10 marks. The narrowest lanes have less floor: at least 20 players' share.
            CHECK(spots.size() >= 5);
            for (std::size_t i = 0; i < spots.size(); ++i)
            {
                CHECK(room.Contains(spots[i], kBossSpots[kSlot].z));
                CHECK(ConeTouches(source, Rad(float(lane)), spots[i], Tune::kPoolYd));
                CHECK(DungeonKit::Distance(spots[i], head) > Tune::kPoolYd);
                for (std::size_t j = i + 1; j < spots.size(); ++j)
                    CHECK(DungeonKit::Distance(spots[i], spots[j]) > Tune::kSpotClearYd);
            }
        }
        // The usual lanes: how many each has.
        std::printf("bomb spots: lane 145 %zu, lane 200 %zu\n", BombSpots(source, 145, 99, {}).size(),
            BombSpots(source, 200, 99, {}).size());
        CHECK(BombSpots(source, Tune::kLaneFirstDeg, 4, {}).size() == 4);
        // Heroic's line is one chain.
        std::vector<PoolSpot> line;
        for (Vec2 const& at : BombSpots(source, Tune::kLaneSecondDeg, 5, {}))
            line.push_back({ std::uint32_t(line.size() + 1), at, Tune::kPoolYd });
        CHECK(line.size() == 5);
        CHECK(Burned(line, { 1 }, true).size() == 5);
        // Standing pools push the marks to the free places, and the taken ones come back when nothing else is left.
        std::vector<Vec2> const again = BombSpots(source, Tune::kLaneSecondDeg, 3, line);
        for (Vec2 const& at : again)
            for (PoolSpot const& p : line)
                CHECK(DungeonKit::Distance(at, p.at) >= Tune::kSpotClearYd);
        CHECK(BombSpots(source, Tune::kLaneSecondDeg, 99, line).size()
            == BombSpots(source, Tune::kLaneSecondDeg, 99, {}).size());
    }
}

int main()
{
    TestSlot();
    TestIds();
    TestClock();
    TestBusyWindows();
    TestCounts();
    TestCone();
    TestChain();
    TestBreathBlow();
    TestNextLane();
    TestSpots();
    return Report("mcore_magmadar_test");
}
