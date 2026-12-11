// Host tests for RazorfenKraulKitLogic.h (WP-S0, the build's shared patterns; handoff section 3.11): H2 the lane plan
// (room clip, raycast cut, reach, the aim pick, the run time, the charge clock), H3 the walk clock and rate, the
// CleanSpot filter (W23) and its candidates, the SummonSet core (W15: TakeAll empties the set first).
#include "../src/RazorfenKraul/RazorfenKraulKitLogic.h"
#include "../src/RazorfenKraul/RazorfenKraulRework.h"
#include "check.h"
#include <array>
#include <cmath>
#include <vector>

using namespace RazorfenKraulKit;
using DungeonKit::Vec2;

namespace
{
    bool Near(float a, float b, float eps = 0.05f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestLanePlan()
    {
        // open floor: aim 10 yd east (+x), overrun 5: a 15 yd lane that reaches
        LanePlan open = LanePlanFrom({ 0.f, 0.f }, { 10.f, 0.f }, 5.f, 0.f, nullptr, 0.f, -1.f);
        CHECK(open.valid && open.reaches && !open.clipped);
        CHECK(Near(open.length, 15.f) && Near(open.aimDist, 10.f) && Near(open.end.x, 15.f) && Near(open.end.y, 0.f));
        // the navmesh raycast stops it at 6 yd (less the 0.5 inset): short of the aim (W24)
        LanePlan cut = LanePlanFrom({ 0.f, 0.f }, { 10.f, 0.f }, 5.f, 0.f, nullptr, 0.f, 6.f);
        CHECK(cut.clipped && !cut.reaches && Near(cut.length, 5.5f) && Near(cut.end.x, 5.5f));
        // a raycast just past the aim still reaches (lane >= dist - 1)
        LanePlan edge = LanePlanFrom({ 0.f, 0.f }, { 10.f, 0.f }, 5.f, 0.f, nullptr, 0.f, 9.6f);
        CHECK(edge.reaches && Near(edge.length, 9.1f));
        // too short to draw
        LanePlan tiny = LanePlanFrom({ 0.f, 0.f }, { 10.f, 0.f }, 5.f, 0.f, nullptr, 0.f, 2.f);
        CHECK(!tiny.valid);
        // the room clips it (a 12 x 12 box around the start)
        DungeonKit::Arena room(DungeonKit::ArenaRegion::Polygon({ { -6.f, -6.f }, { 6.f, -6.f }, { 6.f, 6.f },
            { -6.f, 6.f } }, -5.f, 5.f));
        LanePlan walled = LanePlanFrom({ 0.f, 0.f }, { 4.f, 0.f }, 5.f, 0.f, &room, 0.f, -1.f);
        CHECK(walled.clipped && walled.length < 6.f && walled.reaches);
        CHECK(LaneReaches(10.f, 9.f) && !LaneReaches(10.f, 8.9f));
        // the pure plan carries no floor: a plan the engine did not floor runs at the mover's z
        CHECK(!open.hasEndZ);
    }

    void TestLaneFloor()
    {
        // D3, D4 (INT): the run ends on the floor at the lane's end; searched from the higher of mover and aim
        CHECK(Near(LaneFloorSearchZ(68.f, 75.f), 75.f) && Near(LaneFloorSearchZ(76.f, 70.f), 76.f));
        CHECK(Near(LaneEndZ(70.f, 75.5f), 75.5f));             // uphill across Aggem's room (z 68-76)
        CHECK(Near(LaneEndZ(76.f, 68.2f), 68.2f));             // downhill: the run no longer ends in the air
        CHECK(Near(LaneEndZ(70.f, std::nullopt), 70.f));       // no floor found: the mover's z
        CHECK(Near(LaneEndZ(70.f, 70.f + kLaneFloorMaxStepYd + 0.5f), 70.f));  // a floor above the room's: refused
        CHECK(Near(LaneEndZ(70.f, 70.f - kLaneFloorMaxStepYd - 0.5f), 70.f));  // a ledge below: refused
        CHECK(Near(LaneEndZ(70.f, 70.f + kLaneFloorMaxStepYd), 70.f + kLaneFloorMaxStepYd));

        // R-1-A m2: the map height query looks only ~5 yd above its origin (FloorAt +3, GetMapHeight about +2), so one
        // search from the higher of mover and aim misses an overrun's end 6+ yd up the slope. A model of that query
        // over two surfaces (the slope's floor at 76.5 and a floor far below at 50):
        auto query = [](float origin) -> std::optional<float>
        {
            float const reach = origin + 5.f;
            for (float surface : { 76.5f, 50.f })   // highest first: the first one under the ray's start
                if (surface <= reach)
                    return surface;
            return std::nullopt;
        };
        float const moverZ = 68.f;
        float const aimZ = 71.f;                     // the aim 20 yd off, the lane 40 yd: the slope gives 74
        CHECK(!query(LaneFloorSearchZ(moverZ, aimZ)) || *query(LaneFloorSearchZ(moverZ, aimZ)) < 60.f);  // the old miss
        std::array<float, kLaneFloorSearches> const origins = LaneFloorSearchZs(moverZ, aimZ);
        CHECK(Near(origins[0], 71.f) && Near(origins[1], 71.f + kLaneFloorMaxStepYd / 2.f)
            && Near(origins[2], 71.f + kLaneFloorMaxStepYd));
        std::array<std::optional<float>, kLaneFloorSearches> floors;
        for (std::size_t i = 0; i < kLaneFloorSearches; ++i)
            floors[i] = query(origins[i]);
        float const expected = LaneExpectedEndZ(moverZ, aimZ, 20.f, 40.f);
        CHECK(Near(expected, 74.f));
        CHECK(Near(LaneEndZPick(moverZ, expected, floors), 76.5f));          // the slope's floor, not the mover's z
        // the pick: nearest the slope within the band; none in the band keeps the mover's z
        CHECK(Near(LaneEndZPick(70.f, 70.f, { 69.f, 75.f, std::nullopt }), 69.f));
        CHECK(Near(LaneEndZPick(70.f, 76.f, { 69.f, 75.f, std::nullopt }), 75.f));
        CHECK(Near(LaneEndZPick(70.f, 80.f, { 70.f + kLaneFloorMaxStepYd + 1.f, std::nullopt, std::nullopt }), 70.f));
        CHECK(Near(LaneEndZPick(70.f, 70.f, { std::nullopt, std::nullopt, std::nullopt }), 70.f));
        CHECK(Near(LaneExpectedEndZ(70.f, 90.f, 10.f, 40.f), 70.f + kLaneFloorMaxStepYd));  // held in the band
        CHECK(Near(LaneExpectedEndZ(70.f, 72.f, 0.2f, 40.f), 72.f));                         // an aim at the feet
        // the drawn lane's z band covers the rise (the registry default 6 yd otherwise)
        CHECK(Near(LaneZTolerance(70.f, 70.f), kLaneDefaultZBandYd));
        CHECK(Near(LaneZTolerance(68.f, 76.5f), 8.5f + kLaneZSlackYd));
        CHECK(Near(LaneZTolerance(76.f, 68.f), 8.f + kLaneZSlackYd));
    }

    void TestAimPick()
    {
        LanePlan reach;
        reach.valid = true;
        reach.reaches = true;
        LanePlan shortLane;
        shortLane.valid = true;
        LanePlan invalid;
        std::optional<LaneAim> pick = FirstReaching({ invalid, shortLane, reach });
        CHECK(pick && pick->index == 2 && pick->reached);
        pick = FirstReaching({ invalid, shortLane, shortLane });
        CHECK(pick && pick->index == 1 && !pick->reached);     // the fallback: the first valid one
        CHECK(!FirstReaching({ invalid, invalid }));
        CHECK(!FirstReaching({}));
    }

    void TestCharge()
    {
        CHECK(LaneRunMs(24.f, 24.f) == 1000 && LaneRunMs(0.f, 24.f) == 0 && LaneRunMs(10.f, 0.f) == 0);
        CHECK(LaneRunMs(10.f, 24.f) == 417);
        ChargeClock clock;
        CHECK(clock.Update(100) == ChargeStep::Idle);
        clock.Start(1000, 500);
        CHECK(clock.Running() && clock.Update(400) == ChargeStep::Running);
        clock.Arrive();
        CHECK(clock.Update(10) == ChargeStep::Arrived && !clock.Running());
        CHECK(clock.Update(10) == ChargeStep::Idle);
        clock.Start(1000, 500);
        CHECK(clock.Update(1499) == ChargeStep::Running);
        CHECK(clock.Update(1) == ChargeStep::TimedOut && clock.Update(1) == ChargeStep::Idle);
        clock.Arrive();     // no run: ignored
        CHECK(clock.Update(1) == ChargeStep::Idle);
    }

    void TestWalk()
    {
        CHECK(Near(WalkRate(7.f, 0, true), 1.f) && Near(WalkRate(3.5f, 0, true), 0.5f));
        CHECK(Near(WalkRate(7.f, -50, true), 0.5f) && Near(WalkRate(7.f, -50, false), 1.f));
        CHECK(Near(WalkRate(7.f, -150, true), 0.f));
        WalkTuning tuning;
        tuning.reach = 2.f;
        tuning.stuckMs = 1000;
        WalkClock clock;
        CHECK(clock.Update(100, true, 10.f) == WalkStep::Idle);
        clock.Start(tuning, 20.f);
        CHECK(clock.Update(500, true, 15.f) == WalkStep::Walking);
        CHECK(clock.Update(500, true, 14.5f) == WalkStep::Walking);     // under 1 yd of progress: counting
        CHECK(clock.Update(499, true, 14.5f) == WalkStep::Walking);
        CHECK(clock.Update(1, true, 14.5f) == WalkStep::Stuck && !clock.Active());
        clock.Start(tuning, 20.f);
        CHECK(clock.Update(100, true, 1.5f) == WalkStep::Arrived && !clock.Active());
        clock.Start(tuning, 20.f);
        CHECK(clock.Update(100, false, 0.f) == WalkStep::TargetGone && clock.Update(100, true, 1.f) == WalkStep::Idle);
        tuning.stuckMs = 0;     // never stuck
        clock.Start(tuning, 20.f);
        CHECK(clock.Update(100000, true, 20.f) == WalkStep::Walking);
    }

    void TestCleanSpot()
    {
        CleanFilter filter;
        CHECK(Near(filter.Margin(), kCleanMarginYd));
        filter.AddCircle({ 0.f, 0.f }, 4.f, 7);
        filter.AddLane({ 20.f, -10.f }, { 20.f, 10.f }, 4.f, 8);
        CHECK(!filter.Clean({ 6.9f, 0.f }, 0.f) && filter.Clean({ 7.1f, 0.f }, 0.f));     // 4 + 3 margin
        CHECK(!filter.Clean({ 7.1f, 0.f }, 0.f, 0.5f));                                     // a body radius
        CHECK(!filter.Clean({ 24.9f, 0.f }, 0.f) && filter.Clean({ 25.1f, 0.f }, 0.f));   // half width 2 + 3
        CHECK(filter.Count() == 2 && filter.Remove(7) == 1 && filter.Remove(0) == 0);
        CHECK(filter.Clean({ 1.f, 0.f }, 0.f));
        // the room
        filter.SetRoom(RazorfenKraulRework::CharlgaArena());
        CHECK(!filter.Clean({ 1.f, 0.f }, 0.f));
        RazorfenKraulRework::Point3 const foot = RazorfenKraulRework::kCharlgaRampFoot;
        CHECK(filter.Clean(foot.XY(), foot.z));
        filter.ClearRoom();
        filter.Clear();
        CHECK(filter.Count() == 0);

        std::vector<Vec2> ring = RingCandidates({ 0.f, 0.f }, 5.f, 4, 0.f);
        CHECK(ring.size() == 4 && Near(ring[0].x, 5.f) && Near(ring[1].y, 5.f) && Near(ring[2].x, -5.f));
        CHECK(RingCandidates({ 0.f, 0.f }, 5.f, 0, 0.f).empty());
        std::vector<Vec2> spiral = SpiralCandidates({ 0.f, 0.f }, 6.f, 2.f, 8, 0.f);
        CHECK(spiral.size() == 1 + 3 * 8);
        // the nearest clean one: the center is in a circle, the first ring at 2 too, the second at 4 is clear
        CleanFilter one(0.f);
        one.AddCircle({ 0.f, 0.f }, 3.f);
        std::optional<Vec2> best = NearestClean(one, { 0.f, 0.f }, spiral, 0.f);
        CHECK(best && Near(DungeonKit::Distance(*best, { 0.f, 0.f }), 4.f));
        one.AddCircle({ 0.f, 0.f }, 10.f);
        CHECK(!NearestClean(one, { 0.f, 0.f }, spiral, 0.f));
    }

    void TestSummonSet()
    {
        GuidSetCore set;
        CHECK(set.Add(11) && set.Add(12) && set.Add(13) && !set.Add(12) && !set.Add(0));
        CHECK(set.Size() == 3 && set.Contains(12));
        CHECK(set.Remove(12) && !set.Remove(12) && set.Size() == 2);
        // W15: the walk is over a local; a despawn callback that removes from the set finds it empty
        std::vector<std::uint64_t> const taken = set.TakeAll();
        CHECK(taken.size() == 2 && taken[0] == 11 && taken[1] == 13);
        CHECK(set.Empty());
        for (std::uint64_t id : taken)
            CHECK(!set.Remove(id));
        CHECK(set.Add(11) && set.Size() == 1);
    }
}

int main()
{
    TestLanePlan();
    TestLaneFloor();
    TestAimPick();
    TestCharge();
    TestWalk();
    TestCleanSpot();
    TestSummonSet();
    return Report("razorfen_kraul_kit_test");
}
