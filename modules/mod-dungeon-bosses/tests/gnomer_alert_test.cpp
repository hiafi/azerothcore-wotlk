// Host tests for MobileAlertSystemLogic.h (Gnomeregan D4, the Mobile Alert System): the slice, the spots, the fight's
// floor, the timeline rules and the LightsMachine's pure half against KT-G's DungeonKit::LightClock.
#include "DungeonKitLightLogic.h"
#include "MobileAlertSystemLogic.h"
#include "check.h"
#include <cmath>

using namespace GnomereganRework;
using namespace GnomerAlert;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    float Deg(float rad)
    {
        return rad * 180.f / DungeonKit::kPi;
    }

    // Signed smallest difference a - b in degrees.
    float DiffDeg(float a, float b)
    {
        float d = std::fmod(Deg(a) - Deg(b), 360.f);
        if (d > 180.f)
            d -= 360.f;
        if (d < -180.f)
            d += 360.f;
        return d;
    }

    Vec2 At(Vec2 from, float bearing, float yd)
    {
        return { from.x + yd * std::cos(bearing), from.y + yd * std::sin(bearing) };
    }

    void TestSliceAndIds()
    {
        CHECK(kSpellsReservation.Contains(kSpellSlice.first));
        CHECK(kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellSlice.first == 214420 && kSpellSlice.last == 214459);
        for (std::uint32_t s : { SPELL_MA_SPOTTED, SPELL_MA_ALARM, SPELL_MA_ALARM_LOOK, SPELL_MA_LOCK_ON,
                 SPELL_MA_SPOTTED_BEAM, SPELL_MA_SELF_DESTRUCT, SPELL_MA_BLAST_LOOK, SPELL_MA_NET, SPELL_MA_NETTING })
            CHECK(kSpellSlice.Contains(s));
        CHECK(SPELL_MA_NETTING == 214428);
        // the drill's tags (mod-boss-mechanics MechanicDrill.h kGnTagSearchlight / kGnTagLights / kGnTagCameras)
        CHECK(TAG_MA_SEARCHLIGHT == 50 && TAG_MA_LIGHTS == 52 && TAG_MA_CAMERAS == 54);
        CHECK(FloorTag(LightTag(false)) == TAG_MA_SEARCHLIGHT_FLOOR);
        CHECK(FloorTag(LightTag(true)) == TAG_MA_LIGHTS_FLOOR);
        // the creatures (GnomereganRework.h, S0's row)
        CHECK(NPC_ALERT_SYSTEM == 301110 && NPC_SECURITY_ASSISTANT == 301111 && NPC_SECURITY_DEFENDER == 301112);
        CHECK(NPC_LIGHT_STALKER == 301113);
        // text groups 0-8, 0-based (rule 35)
        CHECK(YELL_MA_ALARM == 0 && YELL_MA_CANCELED == 7 && EMOTE_MA_CAMERAS == 8);
    }

    void TestSpots()
    {
        Arena const hall = ArenaFor(BOSS_ALERT_SYSTEM);
        CHECK(hall.Contains(kAlertSystemSpawn.XY(), kAlertSystemSpawn.z));
        // the corridor entry: on the hall, 5 to 6 yd from the door, past the light's reach, facing him
        CHECK(hall.Contains(kEntrySpot.XY(), kEntrySpot.z));
        float const toDoor = DungeonKit::Distance(kEntrySpot.XY(), kWorkshopDoorSpot.XY());
        CHECK(toDoor > 5.f && toDoor < 6.f);
        float const toHim = DungeonKit::Distance(kEntrySpot.XY(), kAlertSystemSpawn.XY());
        CHECK(toHim > Tune::kLightReachYd && toHim < 32.f);
        CHECK(std::fabs(DiffDeg(kEntrySpot.o, BearingTo(kEntrySpot.XY(), kAlertSystemSpawn.XY()))) < 4.f);
        for (std::uint32_t n : { 1u, 2u, 3u })
            for (std::uint32_t i = 0; i < n; ++i)
            {
                Vec2 const p = EntryPoint(i, n);
                CHECK(hall.Contains(p, kEntrySpot.z));
                CHECK(DungeonKit::Distance(p, kEntrySpot.XY()) <= kEntrySpacingYd * 1.01f);
            }
        // a pair stands kEntrySpacingYd apart, across the corridor (perpendicular to the walk in)
        Vec2 const a = EntryPoint(0, 2);
        Vec2 const b = EntryPoint(1, 2);
        CHECK(Near(DungeonKit::Distance(a, b), kEntrySpacingYd, 0.01f));
        float const across = BearingTo(a, b);
        CHECK(std::fabs(std::fabs(DiffDeg(across, kEntrySpot.o)) - 90.f) < 0.5f);
    }

    void TestFightFloor()
    {
        Vec2 const spot = kAlertSystemSpawn.XY();
        std::vector<Vec2> const floor = FightFloorPolygon(spot, Tune::kBotFloorYd);
        CHECK(floor.size() >= 3);
        for (Vec2 const& p : floor)
            CHECK(DungeonKit::Distance(p, spot) <= Tune::kBotFloorYd + 0.01f);
        float const area = PolygonArea(floor);
        // NAVMESH 4: 1,486 sq yd of floor within 30 yd, 1,202 within 25: 28 yd sits between
        CHECK(area > 1000.f && area < 1486.f);
        float const area30 = PolygonArea(FightFloorPolygon(spot, Tune::kLightReachYd));
        CHECK(area30 > area && area30 < 1800.f);
        float const hallArea = PolygonArea(std::vector<Vec2>(kHallPolygon.begin(), kHallPolygon.end()));
        CHECK(area30 < hallArea);
        Arena const arena = FightFloorArena(spot, Tune::kBotFloorYd);
        CHECK(arena.Contains(spot, kAlertSystemSpawn.z));
        CHECK(!arena.Contains(kEntrySpot.XY(), kEntrySpot.z));         // the corridor is 30 yd out
        CHECK(!arena.Contains(At(spot, 3.4f, 40.f), kAlertSystemSpawn.z));
        // a 10 yd ring round him is floor on most bearings (the pillar and the east wall cut the rest)
        std::uint32_t inside = 0;
        for (std::uint32_t i = 0; i < 36; ++i)
            if (arena.Contains(At(spot, DungeonKit::kTwoPi * i / 36.f, 8.f), kAlertSystemSpawn.z))
                ++inside;
        CHECK(inside >= 30);
        // clipping a square with a disc that holds it changes nothing; one that misses it leaves nothing
        std::vector<Vec2> const square{ { 0.f, 0.f }, { 1.f, 0.f }, { 1.f, 1.f }, { 0.f, 1.f } };
        CHECK(Near(PolygonArea(ClipToConvex(square, DiscPolygon({ 0.5f, 0.5f }, 5.f, 16))), 1.f, 0.001f));
        CHECK(ClipToConvex(square, DiscPolygon({ 50.f, 50.f }, 5.f, 16)).empty());
        CHECK(Near(PolygonArea(DiscPolygon({ 0.f, 0.f }, 10.f, 48)), 312.3f, 1.f));
    }

    void TestTimeline()
    {
        // rule 11: never sooner than half a period from now
        CHECK(NextDue(10000, 10000, 10000) == 20000);
        CHECK(NextDue(10000, 10000, 25000) == 30000);
        CHECK(NextDue(10000, 10000, 12000) == 20000);
        // the cameras (section 7 #21 A)
        CHECK(CameraSees(30.5f, true));
        CHECK(!CameraSees(30.f, true));
        CHECK(!CameraSees(45.f, false));
        // HEROIC-1: the cameras' grace and warned hold
        {
            // Out at the pull (the run 1 strung-out pull): warned at once, Spotted at 5 s (grace), not 0.5 s.
            CameraWatch w;
            CHECK(JudgeCamera(w, true, 500) == CameraStep::Warn);
            for (std::uint32_t t = 1000; t < Tune::kCameraGraceMs; t += Tune::kCameraEveryMs)
                CHECK(JudgeCamera(w, true, t) == CameraStep::Watch);
            CHECK(JudgeCamera(w, true, Tune::kCameraGraceMs) == CameraStep::Spot);
            CHECK(JudgeCamera(w, true, Tune::kCameraGraceMs + 500) == CameraStep::Spot);   // the 3 s latch paces it
            // Back inside: cleared, then quiet; a new run waits a fresh 2 s.
            CHECK(JudgeCamera(w, false, 6000) == CameraStep::Clear);
            CHECK(JudgeCamera(w, false, 6500) == CameraStep::Quiet);
            CHECK(JudgeCamera(w, true, 10000) == CameraStep::Warn);
            CHECK(JudgeCamera(w, true, 11500) == CameraStep::Watch);
            CHECK(JudgeCamera(w, true, 12000) == CameraStep::Spot);
            // A step out and back inside the hold: never Spotted.
            CameraWatch b;
            CHECK(JudgeCamera(b, true, 20000) == CameraStep::Warn);
            CHECK(JudgeCamera(b, true, 21500) == CameraStep::Watch);
            CHECK(JudgeCamera(b, false, 21900) == CameraStep::Clear);
            CHECK(JudgeCamera(b, true, 22000) == CameraStep::Warn);
            // A gap in the judges past the hold (dead, gone) starts the run again.
            CameraWatch g;
            CHECK(JudgeCamera(g, true, 30000) == CameraStep::Warn);
            CHECK(JudgeCamera(g, true, 40000) == CameraStep::Warn);
            // The warning line: at most once per 3 s a player.
            CameraWatch l;
            CHECK(CameraLineDue(l, 1000));
            CHECK(!CameraLineDue(l, 3999));
            CHECK(CameraLineDue(l, 4000));
            // Heroic: the cameras never cost the clock; the cones do; normal has no clock.
            CHECK(SpottedCostsClock(true, false));
            CHECK(!SpottedCostsClock(true, true));
            CHECK(!SpottedCostsClock(false, false) && !SpottedCostsClock(false, true));
        }
        // the Defender cap: 4 alive on normal, none on heroic
        CHECK(DefenderAllowed(false, 3));
        CHECK(!DefenderAllowed(false, 4));
        CHECK(DefenderAllowed(true, 40));
        CHECK(ResponseAssistants(false) == 0 && ResponseAssistants(true) == 1);
        // the Self-destruct clock
        CHECK(ClockAfterSpotted(120000) == 115000);
        CHECK(ClockAfterSpotted(3000) == 0);
        CHECK(WarnNow(20000, false));
        CHECK(!WarnNow(20001, false));
        CHECK(!WarnNow(15000, true));
        CHECK(WarnNow(18000, false));      // a Spotted jumped the mark
        CHECK(!WarnNow(0, false));         // it is already going off
        // the spec's numbers
        CHECK(Tune::kSpottedPct.normal == 20.f && Tune::kSpottedPct.heroic == 50.f);
        CHECK(Tune::kAlarmPct.normal == 5.f && Tune::kAlarmPct.heroic == 8.f);
        CHECK(Tune::kPatrolEveryMs.normal == 30000 && Tune::kPatrolEveryMs.heroic == 20000);
        CHECK(Tune::kSelfDestructMs == 120000);
        // heroic clock check (SP): five Spotted hits take 25 s, a clean 95 s kill's margin
        std::uint32_t left = Tune::kSelfDestructMs - 95000;
        for (int i = 0; i < 5; ++i)
            left = ClockAfterSpotted(left);
        CHECK(left == 0);
        CHECK(kSpottedWeakened.normal && !kSpottedWeakened.heroic);
    }

    void TestSweep()
    {
        LightPlan const plan = SweepPlan(Tune::kSearchSweepDeg, Tune::kSearchDimMs, Tune::kSearchSweepMs);
        CHECK(plan.count == 1);
        CHECK(Near(plan.degPerSec, 20.f));
        CHECK(plan.direction == -1);
        CHECK(plan.litAfterMs == 2000 && plan.lifeMs == 5000 && plan.lookAheadMs == 5000);
        CHECK(plan.lookAheadStepMs == 0 && plan.drawLookAhead);
        CHECK(Near(SweptDeg(Tune::kSearchConeDeg, Tune::kSearchSweepDeg), 100.f));

        // KT-G's clock run with the plan: the dim holds at the target, then 60 degrees clockwise in 3 s.
        Vec2 const boss = kAlertSystemSpawn.XY();
        Vec2 const target = At(boss, 1.0f, 20.f);
        float const start = BearingTo(boss, target);
        DungeonKit::LightClock clock(start, plan.degPerSec, 1, plan.direction);
        clock.Hold(plan.litAfterMs);
        DungeonKit::LightSector const swept = DungeonKit::SweptSector(clock.Ahead(0, plan.lookAheadMs),
            Tune::kSearchConeDeg);
        CHECK(Near(swept.angleDeg, 100.f, 0.1f));
        CHECK(Near(DiffDeg(swept.bearing, start), -30.f, 0.1f));
        clock.Advance(plan.litAfterMs);
        CHECK(Near(DiffDeg(clock.Bearing(), start), 0.f, 0.01f));      // lit on the target
        CHECK(DungeonKit::InLight(boss, clock.Bearing(), Tune::kSearchConeDeg, Tune::kLightReachYd, target));
        clock.Advance(plan.lifeMs - plan.litAfterMs);
        CHECK(Near(DiffDeg(clock.Bearing(), start), -60.f, 0.1f));     // clockwise

        // Out against the sweep: 25 degrees counter-clockwise of the start is never lit; 25 clockwise is crossed.
        Vec2 const against = At(boss, start + 25.f * DungeonKit::kPi / 180.f, 20.f);
        Vec2 const with = At(boss, start - 25.f * DungeonKit::kPi / 180.f, 20.f);
        DungeonKit::LightClock run(start, plan.degPerSec, 1, plan.direction);
        bool againstLit = false;
        bool withLit = false;
        for (std::uint32_t t = 0; t <= plan.lifeMs - plan.litAfterMs; t += 100)
        {
            againstLit = againstLit || DungeonKit::InLight(boss, run.Bearing(), Tune::kSearchConeDeg,
                Tune::kLightReachYd, against);
            withLit = withLit || DungeonKit::InLight(boss, run.Bearing(), Tune::kSearchConeDeg, Tune::kLightReachYd,
                with);
            run.Advance(100);
        }
        CHECK(!againstLit);
        CHECK(withLit);
        // a player past the light's reach is the cameras', never the cone's
        CHECK(!DungeonKit::InLight(boss, start, Tune::kSearchConeDeg, Tune::kLightReachYd, At(boss, start, 31.f)));
    }

    void TestTurning()
    {
        LightPlan const plan = TurningPlan(Tune::kLightsCount, Tune::kLightsDegPerSec, kLightsStartDirection,
            Tune::kLightsDarkMs);
        CHECK(plan.count == 2 && plan.lifeMs == 0 && plan.litAfterMs == 3000 && plan.direction == -1);
        CHECK(plan.lookAheadMs == 3000 && plan.lookAheadStepMs == 500 && !plan.drawLookAhead);
        CHECK(TurningPlan(0, 12.f, 5, 0).count == 1 && TurningPlan(0, 12.f, 5, 0).direction == 1);

        DungeonKit::LightClock clock(0.f, plan.degPerSec, static_cast<std::uint8_t>(plan.count), plan.direction);
        CHECK(Near(std::fabs(DiffDeg(clock.BearingOf(0), clock.BearingOf(1))), 180.f));   // opposite
        clock.Advance(30000);       // a full turn in 30 s
        CHECK(Near(DiffDeg(clock.Bearing(), 0.f), 0.f, 0.1f));
        // MA4: the reversal stops 2 s, then turns the other way
        clock.Reverse(Tune::kReverseStopMs);
        clock.Advance(Tune::kReverseStopMs);
        CHECK(Near(DiffDeg(clock.Bearing(), 0.f), 0.f, 0.1f));
        clock.Advance(5000);
        CHECK(Near(DiffDeg(clock.Bearing(), 0.f), 60.f, 0.1f));
        // MA2: +10% per Spotted, additive, no cap
        CHECK(Near(SpeedAfter(12.f, 0.f), 12.f));
        CHECK(Near(SpeedAfter(12.f, 30.f), 15.6f));
        CHECK(Near(SpeedAfter(12.f, 200.f), 36.f));
        CHECK(Near(SpeedAfter(12.f, -5.f), 12.f));
        // the reversal roll
        CHECK(ReversalInMs(Tune::kReverseMinMs, Tune::kReverseMaxMs, 0.f) == 15000);
        CHECK(ReversalInMs(Tune::kReverseMinMs, Tune::kReverseMaxMs, 1.f) == 25000);
        CHECK(ReversalInMs(Tune::kReverseMinMs, Tune::kReverseMaxMs, 0.5f) == 20000);
        CHECK(ReversalInMs(Tune::kReverseMinMs, Tune::kReverseMaxMs, 7.f) == 25000);
        CHECK(ReversalInMs(9000, 9000, 0.3f) == 9000);
        // the shared latch (KT-G Q2): one Spotted per player per 3 s across both lights
        DungeonKit::TouchLatch latch;
        CHECK(latch.Try(7, 1000, Tune::kSpottedLatchMs));
        CHECK(!latch.Try(7, 3999, Tune::kSpottedLatchMs));
        CHECK(latch.Try(7, 4000, Tune::kSpottedLatchMs));
        CHECK(latch.Try(8, 4000, Tune::kSpottedLatchMs));
    }

    void TestBearings()
    {
        CHECK(Near(BearingTo({ 0.f, 0.f }, { 1.f, 0.f }), 0.f));
        CHECK(Near(BearingTo({ 0.f, 0.f }, { 0.f, 1.f }), DungeonKit::kPi / 2.f));
        CHECK(Near(BearingTo({ 0.f, 0.f }, { 0.f, -1.f }), 3.f * DungeonKit::kPi / 2.f));
    }

    // How far the hall floor runs from his spot along a bearing (0.25 yd steps).
    float HallReach(float bearing)
    {
        auto const hall = HallArena();
        Vec2 const spot = kAlertSystemSpawn.XY();
        float reach = 0.f;
        for (float yd = 0.25f; yd < 100.f; yd += 0.25f)
        {
            if (!hall.Contains(At(spot, bearing, yd), kAlertSystemSpawn.z))
                break;
            reach = yd;
        }
        return reach;
    }

    // Any hall floor between `minYd` and `maxYd` from his spot along a bearing (point samples, 0.25 yd): the hall is
    // not star-shaped from his spot (the Workshop Door corridor at 86-96 degrees resumes past a 17-23 yd neck).
    bool FloorBetween(float bearing, float minYd, float maxYd)
    {
        auto const hall = HallArena();
        Vec2 const spot = kAlertSystemSpawn.XY();
        for (float yd = minYd; yd <= maxYd; yd += 0.25f)
            if (hall.Contains(At(spot, bearing, yd), kAlertSystemSpawn.z))
                return true;
        return false;
    }

    // When a cone first covers `bearing` (ms from the pull; the 3 s dark hold, then clockwise), 0 if never in 30 s.
    std::uint32_t ConeArrivesMs(float start, float bearing)
    {
        DungeonKit::LightClock clock(start, Tune::kLightsDegPerSec, Tune::kLightsCount, kLightsStartDirection);
        clock.Hold(Tune::kLightsDarkMs);
        for (std::uint32_t t = 0; t <= 30000; t += 50)
        {
            for (std::uint8_t i = 0; i < Tune::kLightsCount; ++i)
                if (std::fabs(DiffDeg(bearing, clock.BearingOf(i))) <= Tune::kLightsConeDeg / 2.f)
                    return t;
            clock.Advance(50);
        }
        return 0;
    }

    // GN2 fix A (user 2026-12-04), RF8: the heroic lights start across the band, at his spawn facing + 116 degrees.
    // The floor 22-30 yd out (where the gather parks a party) has two routes in: the door side (the Workshop Door
    // corridor) and the approach arm. Both cones start on side walls and reach each route after the cameras' 5 s
    // grace; the 3 s look-ahead (a cone's arrival less TurningPlan's lookAheadMs) reaches the approach arm after the
    // grace too and the door side at about 3.7 s (no start keeps both routes clear of it: past 161 degrees light 1's
    // cone would touch the approach arm).
    void TestHeroicStartBearing()
    {
        float const start = AlertLightsStartBearing(true, 0.f);
        CHECK(Near(Tune::kLightsStartOffsetDeg, 116.f));
        CHECK(Near(DiffDeg(start, kAlertSystemSpawn.o), Tune::kLightsStartOffsetDeg, 0.01f));
        CHECK(Near(Deg(start), 334.87f, 0.1f));
        CHECK(Near(AlertLightsStartBearing(false, 1.25f), 1.25f));      // normal: the facing it is given
        CHECK(Near(AlertLightsStartBearing(false, -1.f), DungeonKit::kTwoPi - 1.f));

        float const half = Tune::kLightsConeDeg / 2.f;
        float const rad = DungeonKit::kPi / 180.f;
        float const other = start + DungeonKit::kPi;
        // both cones start on a side wall: no floor 22-30 yd out on either axis, under 20 yd of floor straight out;
        // light 1's whole cone is clear of it
        CHECK(!FloorBetween(start, 22.f, 30.f) && !FloorBetween(other, 22.f, 30.f));
        CHECK(HallReach(start) < 20.f && HallReach(other) < 20.f);
        for (float d = -half; d <= half; d += 1.f)
            CHECK(!FloorBetween(other + d * rad, 22.f, 30.f));

        float const toDoor = BearingTo(kAlertSystemSpawn.XY(), kWorkshopDoorSpot.XY());
        CHECK(Near(Deg(toDoor), 93.f, 0.5f));
        std::uint32_t doorFirst = 0;
        std::uint32_t approachFirst = 0;
        std::uint32_t doorBearings = 0;
        std::uint32_t approachBearings = 0;
        for (float d = 0.f; d < 360.f; d += 0.5f)
        {
            float const bearing = d * rad;
            if (!FloorBetween(bearing, 22.f, 30.f))
                continue;
            bool const door = std::fabs(DiffDeg(bearing, toDoor)) < 90.f;
            bool const approach = std::fabs(DiffDeg(bearing, kAlertSystemSpawn.o)) < 45.f;
            if (!door && !approach)
                continue;       // the 346-358 degree side alcove: on no route in
            std::uint32_t const at = ConeArrivesMs(start, bearing);
            CHECK(at > 0);
            std::uint32_t& first = door ? doorFirst : approachFirst;
            first = first ? std::min(first, at) : at;
            ++(door ? doorBearings : approachBearings);
        }
        CHECK(doorBearings > 100 && approachBearings > 100);   // door side 15-96, approach arm 176-252 degrees
        std::uint32_t const lookAheadMs = TurningPlan(Tune::kLightsCount, Tune::kLightsDegPerSec,
            kLightsStartDirection, Tune::kLightsDarkMs).lookAheadMs;
        // both routes: the cone after the grace
        CHECK(doorFirst > Tune::kCameraGraceMs && approachFirst > Tune::kCameraGraceMs);
        CHECK(doorFirst >= 6500 && doorFirst <= 6900);
        CHECK(approachFirst >= 8500 && approachFirst <= 8900);
        // the look-ahead: after the grace on the approach arm, about 3.7 s on the door side
        CHECK(approachFirst - lookAheadMs > Tune::kCameraGraceMs);
        CHECK(doorFirst - lookAheadMs >= 3500 && doorFirst - lookAheadMs <= 3900);
        // the Workshop Door spot's bearing, the diagnosed party's (222.6) and the approach axis
        std::uint32_t const doorSpot = ConeArrivesMs(start, toDoor);
        CHECK(doorSpot > Tune::kCameraGraceMs && doorSpot >= 6700 && doorSpot <= 7100);
        std::uint32_t const party = ConeArrivesMs(start, 222.6f * rad);
        CHECK(party - lookAheadMs > Tune::kCameraGraceMs + Tune::kCameraHoldMs);
        CHECK(party >= 10900 && party <= 11300);
        std::uint32_t const axis = ConeArrivesMs(start, kAlertSystemSpawn.o);
        CHECK(axis >= 11200 && axis <= 11600);
    }

    // R-1-B m1: the bots' band starts past a hunter's Auto Shot too-close line (5 + 2.4 + 1.5 + 4/3 = 10.23 yd).
    void TestBand()
    {
        CHECK(Near(Tune::kHunterTooCloseYd, 10.233f, 0.01f));
        CHECK(Tune::kBandMinYd > Tune::kHunterTooCloseYd);
        CHECK(Tune::kBandMaxYd < Tune::kBotFloorYd);
    }

    // R-1-B m4, rule 19: an arriving unit takes a tank first (the nearest to the door of two), else the nearest player.
    void TestArrival()
    {
        CHECK(PickArrival({}) == 0);
        CHECK(PickArrival({ { false, 9.f }, { true, 20.f }, { false, 3.f } }) == 1);
        CHECK(PickArrival({ { true, 20.f }, { false, 3.f }, { true, 12.f } }) == 2);
        CHECK(PickArrival({ { false, 9.f }, { false, 3.f }, { false, 5.f } }) == 1);
        CHECK(PickArrival({ { false, 9.f } }) == 0);
    }
}

int main()
{
    TestSliceAndIds();
    TestSpots();
    TestFightFloor();
    TestTimeline();
    TestSweep();
    TestTurning();
    TestBearings();
    TestHeroicStartBearing();
    TestBand();
    TestArrival();
    return Report("gnomer_alert_test");
}
