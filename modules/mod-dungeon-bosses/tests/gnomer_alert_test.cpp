// Host tests for MobileAlertSystemLogic.h (Gnomeregan D4, the Mobile Alert System): the slice, the spots, the fight's
// floor, the timeline rules and the LightsMachine's pure half against KT-G's DungeonKit::LightClock.
#include "DungeonKitLightLogic.h"
#include "MobileAlertSystemLogic.h"
#include "check.h"
#include <cmath>
#include <cstdio>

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
        CHECK(plan.lateAfterMs == 0 && plan.lateLookAheadMs == 0 && plan.lateLookAheadStepMs == 0);   // MT23's
        CHECK(TurningPlan(0, 12.f, 5, 0).count == 1 && TurningPlan(0, 12.f, 5, 0).direction == 1);
        // GN2-7 fix A: the heroic Alert System's second window; none without a switch time or a window
        LightPlan const late = WithLateLookAhead(plan, Tune::kCameraGraceMs, Tune::kLightsLateLookAheadMs,
            Tune::kLightsLateLookAheadStepMs);
        CHECK(late.lookAheadMs == 3000 && late.lookAheadStepMs == 500);
        CHECK(late.lateAfterMs == 5000 && late.lateLookAheadMs == 5500 && late.lateLookAheadStepMs == 3000);
        CHECK(WithLateLookAhead(plan, 0, 5500, 3000).lateAfterMs == 0);
        CHECK(WithLateLookAhead(plan, 5000, 0, 3000).lateLookAheadMs == 0);
        // RF9 I2: faster than the start rate the late window shrinks (swept angle and reaction time held), never
        // below the early window
        DungeonKit::LookAheadWindow const lw{ 5500, 3000 };
        DungeonKit::LookAheadWindow const ew{ 3000, 500 };
        CHECK(DungeonKit::ScaledLookAhead(lw, ew, 12.f, 12.f).aheadMs == 5500);
        CHECK(DungeonKit::ScaledLookAhead(lw, ew, 12.f, 10.f).stepMs == 3000);
        CHECK(DungeonKit::ScaledLookAhead(lw, ew, 12.f, 13.2f).aheadMs == 5000);
        CHECK(DungeonKit::ScaledLookAhead(lw, ew, 12.f, 13.2f).stepMs == 2500);
        CHECK(DungeonKit::ScaledLookAhead(lw, ew, 12.f, 24.f).aheadMs == 3000);
        CHECK(DungeonKit::ScaledLookAhead(lw, ew, 12.f, 24.f).stepMs == 500);
        CHECK(DungeonKit::ScaledLookAhead(lw, ew, 12.f, 60.f).aheadMs == 3000);
        CHECK(DungeonKit::ScaledLookAhead(lw, ew, 0.f, 13.f).aheadMs == 5500);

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

    // The heroic plan as the boss hands it to the machine (GN2-7 fix A: the late window after the cameras' grace).
    LightPlan HeroicPlan()
    {
        return WithLateLookAhead(TurningPlan(Tune::kLightsCount, Tune::kLightsDegPerSec, kLightsStartDirection,
            Tune::kLightsDarkMs), Tune::kCameraGraceMs, Tune::kLightsLateLookAheadMs, Tune::kLightsLateLookAheadStepMs);
    }

    bool InSector(DungeonKit::LightSector const& sector, float bearing)
    {
        return std::fabs(DiffDeg(bearing, sector.bearing)) <= sector.angleDeg / 2.f;
    }

    // When the bots' look-ahead first covers `bearing` (ms from the pull), on DungeonKit::TurningLights' schedule:
    // registered at Start and every lookAheadStepMs, re-registered at the switch to the late window and every late
    // step after it; each light's sector is SweptSector(Ahead(horizon)). 0 if never in 30 s.
    std::uint32_t LookAheadArrivesMs(float start, float bearing, LightPlan const& plan)
    {
        DungeonKit::LightClock clock(start, plan.degPerSec, static_cast<std::uint8_t>(plan.count), plan.direction);
        clock.Hold(plan.litAfterMs);
        std::uint32_t horizon = plan.lookAheadMs;
        std::uint32_t step = plan.lookAheadStepMs;
        std::uint32_t next = 0;
        bool late = false;
        for (std::uint32_t t = 0; t <= 30000; t += 50)
        {
            bool reg = t >= next;
            if (!late && plan.lateAfterMs && t >= plan.lateAfterMs)
            {
                late = true;
                horizon = plan.lateLookAheadMs;
                step = plan.lateLookAheadStepMs;
                reg = true;
            }
            if (reg)
            {
                next = t + step;
                for (std::uint8_t i = 0; i < plan.count; ++i)
                    if (InSector(DungeonKit::SweptSector(clock.Ahead(i, horizon), Tune::kLightsConeDeg), bearing))
                        return t;
            }
            clock.Advance(50);
        }
        return 0;
    }

    // GN2 fix A (user 2026-12-04), RF8: the heroic lights start across the band, at his spawn facing + 116 degrees.
    // The floor 22-30 yd out (where the gather parks a party) has two routes in: the door side (the Workshop Door
    // corridor) and the approach arm. Both cones start on side walls and reach each route after the cameras' 5 s
    // grace; the look-ahead (3 s through the grace, then 7 s: GN2-7 fix A) reaches the approach arm at the grace's
    // end and the door side at about 4 s (no start keeps both routes clear of it: past 161 degrees light 1's cone
    // would touch the approach arm).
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
        // both routes: the cone after the grace
        CHECK(doorFirst > Tune::kCameraGraceMs && approachFirst > Tune::kCameraGraceMs);
        CHECK(doorFirst >= 6500 && doorFirst <= 6900);
        CHECK(approachFirst >= 8500 && approachFirst <= 8900);
        // the Workshop Door spot's bearing, the diagnosed party's (222.6) and the approach axis
        std::uint32_t const doorSpot = ConeArrivesMs(start, toDoor);
        CHECK(doorSpot > Tune::kCameraGraceMs && doorSpot >= 6700 && doorSpot <= 7100);
        std::uint32_t const party = ConeArrivesMs(start, 222.6f * rad);
        CHECK(party >= 10900 && party <= 11300);
        std::uint32_t const axis = ConeArrivesMs(start, kAlertSystemSpawn.o);
        CHECK(axis >= 11200 && axis <= 11600);

        // The look-ahead (GN2-7 fix A): KT-G's 3 s every 0.5 s through the grace, so the door side still sees it at
        // about 4 s (RF8: 3.7 s unquantized) and nothing reaches the approach arm before the switch; the 7 s window
        // registered at the switch (exactly the grace's end) is the first to reach the arm and the party.
        LightPlan const plan = HeroicPlan();
        std::uint32_t doorAhead = 0;
        std::uint32_t approachAhead = 0;
        for (float d = 0.f; d < 360.f; d += 0.5f)
        {
            float const bearing = d * rad;
            if (!FloorBetween(bearing, 22.f, 30.f))
                continue;
            bool const door = std::fabs(DiffDeg(bearing, toDoor)) < 90.f;
            bool const approach = std::fabs(DiffDeg(bearing, kAlertSystemSpawn.o)) < 45.f;
            if (!door && !approach)
                continue;
            std::uint32_t const at = LookAheadArrivesMs(start, bearing, plan);
            CHECK(at > 0 || !door);
            std::uint32_t& first = door ? doorAhead : approachAhead;
            if (at)
                first = first ? std::min(first, at) : at;
        }
        CHECK(doorAhead >= 3500 && doorAhead <= 4000);
        CHECK(approachAhead == Tune::kCameraGraceMs);
        // the party's bearing and the axis: at the first late refresh (8 s), after the grace and the 2 s hold
        CHECK(LookAheadArrivesMs(start, 222.6f * rad, plan) == Tune::kCameraGraceMs + plan.lateLookAheadStepMs);
        CHECK(LookAheadArrivesMs(start, kAlertSystemSpawn.o, plan) == Tune::kCameraGraceMs + plan.lateLookAheadStepMs);
        CHECK(LookAheadArrivesMs(start, 222.6f * rad, plan) > Tune::kCameraGraceMs + Tune::kCameraHoldMs);
        // without the switch (the old 3 s window all fight) the arm would see it at 5.5-6 s: the switch brings the
        // arm's first look-ahead forward by under a second
        LightPlan const early = TurningPlan(Tune::kLightsCount, Tune::kLightsDegPerSec, kLightsStartDirection,
            Tune::kLightsDarkMs);
        std::uint32_t earlyArm = 0;
        for (float d = 176.f; d <= 252.f; d += 0.5f)
            if (FloorBetween(d * rad, 22.f, 30.f))
                if (std::uint32_t const at = LookAheadArrivesMs(start, d * rad, early))
                    earlyArm = earlyArm ? std::min(earlyArm, at) : at;
        CHECK(earlyArm > Tune::kCameraGraceMs && earlyArm <= Tune::kCameraGraceMs + 1000);

        // At the switch, a gathered party on the approach arm (22-28 yd, the tank's 24.9 yd standoff) still has
        // clean floor on the arm: strict floor outside both 5.5 s sectors and both cones, within the solver's 20 yd
        // reach (a bot already inside a hazard, BM MechanicSolver kNoPendingReachYd) of every arm spot. (Every later
        // refresh: TestLateLookAheadReach.)
        DungeonKit::LightClock clock(start, plan.degPerSec, static_cast<std::uint8_t>(plan.count), plan.direction);
        clock.Hold(plan.litAfterMs);
        clock.Advance(Tune::kCameraGraceMs);
        Vec2 const spot = kAlertSystemSpawn.XY();
        Arena const strict = StrictFloorArena(spot, Tune::kBotFloorYd);
        auto clean = [&](Vec2 p)
        {
            if (!strict.Contains(p, kAlertSystemSpawn.z))
                return false;
            float const b = BearingTo(spot, p);
            for (std::uint8_t i = 0; i < plan.count; ++i)
            {
                if (InSector(DungeonKit::SweptSector(clock.Ahead(i, plan.lateLookAheadMs), Tune::kLightsConeDeg +
                        4.f), b))
                    return false;   // +2 degrees each side: the solver's margin at 22 yd and more
                if (std::fabs(DiffDeg(b, clock.BearingOf(i))) <= Tune::kLightsConeDeg / 2.f + 2.f)
                    return false;
            }
            return true;
        };
        std::vector<Vec2> cleanArm;
        std::vector<Vec2> arm;
        for (float d = 170.f; d <= 260.f; d += 1.f)
            for (float yd = 22.f; yd <= 28.f; yd += 1.f)
            {
                Vec2 const p = At(spot, d * rad, yd);
                if (!strict.Contains(p, kAlertSystemSpawn.z))
                    continue;
                arm.push_back(p);
                if (clean(p))
                    cleanArm.push_back(p);
            }
        CHECK(arm.size() > 200 && cleanArm.size() > 150);
        float worst = 0.f;
        for (Vec2 const& p : arm)
        {
            float best = 1000.f;
            for (Vec2 const& q : cleanArm)
                best = std::min(best, DungeonKit::Distance(p, q));
            worst = std::max(worst, best);
        }
        CHECK(worst <= 20.f);
        CHECK(clean(At(spot, 222.6f * rad, 24.9f)));        // the party's bearing is still clear at the switch
        CHECK(clean(At(spot, 205.f * rad, 24.9f)));
    }

    // The window a heroic light set runs after `spotted` light Spotteds (+10% each), past the switch.
    DungeonKit::LookAheadWindow LateWindowAt(std::uint32_t spotted)
    {
        LightPlan const plan = HeroicPlan();
        return DungeonKit::ScaledLookAhead({ plan.lateLookAheadMs, plan.lateLookAheadStepMs },
            { plan.lookAheadMs, plan.lookAheadStepMs }, Tune::kLightsDegPerSec,
            SpeedAfter(Tune::kLightsDegPerSec, Tune::kLightsSpeedUpPct * static_cast<float>(spotted)));
    }

    // GN2-7 fix A (RF9), the safety math of the late window (5.5 s every 3 s; DungeonKit::TurningLights' rules: a
    // sector per light, the sweep of the next lookAheadMs with any hold first, re-registered every step and at once
    // on a reversal or a speed change; faster than the start rate the window shrinks, ScaledLookAhead). W = the
    // cone's 30 degrees, w its rate, L the window, S the step.
    //   1. Caught: a bot just outside a sector (its leading edge) is reached by the cone L after the registration;
    //      the next sector warns it S after it, so it has L - S to react: 2.5 s, KT-G's early window's own (3 - 0.5),
    //      at every speed (the shrunk window keeps it).
    //   2. A reversal re-registers at once: the cone stands 2 s first, so a bot right behind it has 2 s + its gap.
    //   3. The nearest way out of a fresh sector, for that bot, is ahead (w S) and not back through the cone
    //      (w (L - S) + W): w S < w (L - S) + W, at 0-8 light Spotteds.
    //   4. The swept angle stays the base rate's (w L <= 12 x 5.5 = 66 degrees) at 0-8 light Spotteds, and the step
    //      at the band's 16 yd edge (w S plus the margins) inside the solver's 20 yd reach.
    void TestLateLookAhead()
    {
        LightPlan const plan = HeroicPlan();
        float const L = static_cast<float>(plan.lateLookAheadMs) / 1000.f;
        float const S = static_cast<float>(plan.lateLookAheadStepMs) / 1000.f;
        float const W = Tune::kLightsConeDeg;
        float const rad = DungeonKit::kPi / 180.f;
        CHECK(Near(L, 5.5f) && Near(S, 3.f));
        CHECK(Near(L - S, static_cast<float>(plan.lookAheadMs - plan.lookAheadStepMs) / 1000.f));    // 1: 2.5 s
        for (std::uint32_t spotted = 0; spotted <= 8; ++spotted)
        {
            DungeonKit::LookAheadWindow const win = LateWindowAt(spotted);
            float const w = SpeedAfter(Tune::kLightsDegPerSec, Tune::kLightsSpeedUpPct * static_cast<float>(spotted));
            float const l = static_cast<float>(win.aheadMs) / 1000.f;
            float const st = static_cast<float>(win.stepMs) / 1000.f;
            CHECK(win.aheadMs - win.stepMs >= plan.lookAheadMs - plan.lookAheadStepMs);         // 1
            CHECK(win.aheadMs >= plan.lookAheadMs && win.stepMs >= plan.lookAheadStepMs);
            CHECK(w * st < w * (l - st) + W);                                                   // 3
            CHECK(w * l <= Tune::kLightsDegPerSec * L + 0.5f);                                  // 4
            float const chord = 2.f * Tune::kBandMaxYd * std::sin(w * st * rad / 2.f) + 1.25f;  // margin 0.75 + 0.5
            CHECK(chord <= 20.f);                                                               // 4
        }

        // 1 on the kit's own clock: register, stand just outside the leading edge, refresh S later, and time the cone.
        for (float startDeg : { 0.f, 97.f, 200.f })
        {
            DungeonKit::LightClock clock(startDeg * rad, Tune::kLightsDegPerSec, 2, -1);
            DungeonKit::LightSector const first = DungeonKit::SweptSector(clock.Ahead(0, plan.lateLookAheadMs), W);
            float const edge = first.bearing - first.angleDeg / 2.f * rad - 0.002f;    // clockwise: the low side
            CHECK(!InSector(first, edge));
            clock.Advance(plan.lateLookAheadStepMs);
            CHECK(InSector(DungeonKit::SweptSector(clock.Ahead(0, plan.lateLookAheadMs), W), edge));
            std::uint32_t reach = 0;
            while (reach < 10000 && std::fabs(DiffDeg(edge, clock.BearingOf(0))) > W / 2.f)
            {
                clock.Advance(10);
                reach += 10;
            }
            CHECK(reach >= 2490 && reach <= 2530);
        }
        // 2: a reversal: the fresh sector covers the 2 s stand and the 3.5 s back; the cone stands its 2 s
        {
            DungeonKit::LightClock clock(1.f, Tune::kLightsDegPerSec, 2, -1);
            clock.Advance(4000);
            clock.Reverse(Tune::kReverseStopMs);
            DungeonKit::LightSector const back = DungeonKit::SweptSector(clock.Ahead(0, plan.lateLookAheadMs), W);
            CHECK(Near(back.angleDeg, W + Tune::kLightsDegPerSec * (L - Tune::kReverseStopMs / 1000.f), 0.1f));
            float const behind = clock.BearingOf(0) + (W / 2.f + 1.f) * rad;        // just behind it, now ahead
            CHECK(InSector(back, behind));
            float const before = clock.BearingOf(0);
            clock.Advance(Tune::kReverseStopMs);
            CHECK(Near(DiffDeg(clock.BearingOf(0), before), 0.f, 0.01f));
        }
    }

    // Outside a sector (or a cone) by at least `marginYd` (the solver's hazard margin 0.75 + its exit push 0.5).
    bool ClearOf(DungeonKit::LightSector const& sector, float bearing, float yd, float marginYd)
    {
        float const off = std::fabs(DiffDeg(bearing, sector.bearing)) - sector.angleDeg / 2.f;
        if (off <= 0.f)
            return false;
        return off >= 90.f || yd * std::sin(off * DungeonKit::kPi / 180.f) >= marginYd;
    }

    // GN2-7 RF9 (review R9 I1, I2): at every late refresh and every reversal (the kit's clock, every 4 degrees, both
    // ways), at 0-8 light Spotteds (the shrunk window), each strict-floor spot (1 yd grid) the fresh sectors newly
    // cover has a clean spot (outside every sector and cone by 1.25 yd) within reach. Band and inner spots (16 yd
    // and in): within the solver's 20 yd always. Outer spots (to 28 yd): the arm's far clockwise corner (180-190
    // degrees, 26-28 yd) and the door side's edge (66 degrees) need up to 22.1 yd in a few cases (58 of 217,000 at
    // the base rate, 0.03%; 7 s every 4.5 s left 3,988 at up to 25 yd); the Fallback walks those in. Also: free band
    // floor at every registration, 0-8 Spotteds.
    void TestLateLookAheadReach()
    {
        Vec2 const spot = kAlertSystemSpawn.XY();
        float const z = kAlertSystemSpawn.z;
        float const rad = DungeonKit::kPi / 180.f;
        Arena const strict = StrictFloorArena(spot, Tune::kBotFloorYd);
        struct Spot
        {
            Vec2 p;
            float bearing;
            float yd;
        };
        std::vector<Spot> spots;
        for (float x = -28.f; x <= 28.f; x += 1.f)
            for (float y = -28.f; y <= 28.f; y += 1.f)
            {
                Vec2 const p{ spot.x + x, spot.y + y };
                if (strict.Contains(p, z))
                    spots.push_back({ p, BearingTo(spot, p), std::hypot(x, y) });
            }
        // band bearings (half degrees): any strict floor 11-16 yd out
        std::vector<float> band;
        for (float d = 0.f; d < 360.f; d += 0.5f)
            for (float yd = Tune::kBandMinYd; yd <= Tune::kBandMaxYd; yd += 0.5f)
                if (strict.Contains(At(spot, d * rad, yd), z))
                {
                    band.push_back(d * rad);
                    break;
                }
        CHECK(spots.size() > 1200 && band.size() > 500);

        std::uint32_t newly = 0;
        std::uint32_t outerOver = 0;
        float worstInner = 0.f;
        float worstOuter = 0.f;
        float minFreeBand = 360.f;
        for (std::uint32_t spotted = 0; spotted <= 8; ++spotted)
        {
            DungeonKit::LookAheadWindow const win = LateWindowAt(spotted);
            float const w = SpeedAfter(Tune::kLightsDegPerSec, Tune::kLightsSpeedUpPct * static_cast<float>(spotted));
            for (int dir : { -1, 1 })
                for (float d = 0.f; d < 360.f; d += 4.f)
                {
                    DungeonKit::LightClock const from(d * rad, w, Tune::kLightsCount, dir);
                    auto hazards = [&](DungeonKit::LightClock const& c)
                    {
                        std::vector<DungeonKit::LightSector> out;
                        for (std::uint8_t i = 0; i < Tune::kLightsCount; ++i)
                        {
                            out.push_back(DungeonKit::SweptSector(c.Ahead(i, win.aheadMs), Tune::kLightsConeDeg));
                            DungeonKit::LightSector cone;
                            cone.bearing = c.BearingOf(i);
                            cone.angleDeg = Tune::kLightsConeDeg;
                            out.push_back(cone);
                        }
                        return out;
                    };
                    auto clear = [](std::vector<DungeonKit::LightSector> const& hs, float bearing, float yd)
                    {
                        for (DungeonKit::LightSector const& h : hs)
                            if (!ClearOf(h, bearing, yd, 1.25f))
                                return false;
                        return true;
                    };
                    std::vector<DungeonKit::LightSector> const before = hazards(from);
                    std::uint32_t freeBand = 0;
                    for (float b : band)
                        freeBand += clear(before, b, (Tune::kBandMinYd + Tune::kBandMaxYd) / 2.f) ? 1 : 0;
                    minFreeBand = std::min(minFreeBand, static_cast<float>(freeBand) / 2.f);
                    for (bool reversal : { false, true })
                    {
                        DungeonKit::LightClock next = from;
                        if (reversal)
                            next.Reverse(Tune::kReverseStopMs);
                        else
                            next.Advance(win.stepMs);
                        std::vector<DungeonKit::LightSector> const after = hazards(next);
                        std::vector<Vec2> cleanNow;
                        for (Spot const& q : spots)
                            if (clear(after, q.bearing, q.yd))
                                cleanNow.push_back(q.p);
                        for (Spot const& q : spots)
                        {
                            if (!clear(before, q.bearing, q.yd) || clear(after, q.bearing, q.yd))
                                continue;
                            ++newly;
                            float best = 1000.f;
                            for (Vec2 const& c : cleanNow)
                                best = std::min(best, DungeonKit::Distance(q.p, c));
                            if (q.yd <= Tune::kBandMaxYd)
                                worstInner = std::max(worstInner, best);
                            else
                            {
                                worstOuter = std::max(worstOuter, best);
                                outerOver += best > 20.f ? 1 : 0;
                            }
                        }
                    }
                }
        }
        CHECK(newly > 50000);
        CHECK(worstInner <= 20.f);
        CHECK(worstOuter <= 22.5f);
        CHECK(outerOver * 1000 <= newly);       // at most 0.1%
        CHECK(minFreeBand >= 60.f);
    }

    // STAGE-HEROIC-11 fix A (diag 10 section 4): BM's start-hazard rule lets a bot leave a hazard it stands in only by
    // its nearest edge. With the light's 30 yd look-ahead, a spot 20-28 yd out that a fresh sector covers deep enough
    // had the tip as that edge (30 - r < r sin(depth)), so every way back in was refused and the Fallback went past
    // the floor. At every late refresh and every reversal (the kit's clock, every 4 degrees, both ways) at 0-8 light
    // Spotteds, each strict-floor spot (1 yd grid) a fresh look-ahead sector newly covers has its straight side exit
    // shorter than its tip exit (by the solver's 1 yd exit slack) with the 60 yd sectors, and within the solver's
    // 20 yd reach. The same sweep on 30 yd sectors finds the trap (the regression's evidence).
    void TestLookAheadSideExit()
    {
        Vec2 const spot = kAlertSystemSpawn.XY();
        float const z = kAlertSystemSpawn.z;
        float const rad = DungeonKit::kPi / 180.f;
        float const reach = DungeonKit::LookAheadReachYd(Tune::kLightReachYd, Tune::kLightsLookAheadReachYd);
        CHECK(Near(reach, 60.f));
        CHECK(Near(DungeonKit::LookAheadReachYd(Tune::kLightReachYd, 0.f), 30.f));
        Arena const strict = StrictFloorArena(spot, Tune::kBotFloorYd);
        struct Spot
        {
            float bearing;
            float yd;
        };
        std::vector<Spot> spots;
        for (float x = -28.f; x <= 28.f; x += 1.f)
            for (float y = -28.f; y <= 28.f; y += 1.f)
            {
                Vec2 const p{ spot.x + x, spot.y + y };
                if (strict.Contains(p, z))
                    spots.push_back({ BearingTo(spot, p), std::hypot(x, y) });
            }
        CHECK(spots.size() > 1200);

        // Inside a cone or sector (bearing only: every floor spot is within the lights' 30 yd and the sectors' reach).
        auto inside = [](DungeonKit::LightSector const& s, float bearing)
        {
            return s.Full() || std::fabs(DiffDeg(bearing, s.bearing)) <= s.angleDeg / 2.f;
        };
        std::uint32_t newly = 0;
        std::uint32_t reversalNewly = 0;
        std::uint32_t tipNearest = 0;           // with 60 yd sectors (must stay 0)
        std::uint32_t tipNearestOld = 0;        // the same spots on 30 yd sectors
        float worstSide = 0.f;
        float minTipLead = 1000.f;              // tip exit - side exit, the smallest
        for (std::uint32_t spotted = 0; spotted <= 8; ++spotted)
        {
            DungeonKit::LookAheadWindow const win = LateWindowAt(spotted);
            float const w = SpeedAfter(Tune::kLightsDegPerSec, Tune::kLightsSpeedUpPct * static_cast<float>(spotted));
            for (int dir : { -1, 1 })
                for (float d = 0.f; d < 360.f; d += 4.f)
                {
                    DungeonKit::LightClock const from(d * rad, w, Tune::kLightsCount, dir);
                    auto sectors = [&](DungeonKit::LightClock const& c)
                    {
                        std::vector<DungeonKit::LightSector> out;
                        for (std::uint8_t i = 0; i < Tune::kLightsCount; ++i)
                            out.push_back(DungeonKit::SweptSector(c.Ahead(i, win.aheadMs), Tune::kLightsConeDeg));
                        return out;
                    };
                    auto covered = [&](DungeonKit::LightClock const& c, std::vector<DungeonKit::LightSector> const& ss,
                        float bearing)
                    {
                        for (DungeonKit::LightSector const& s : ss)
                            if (inside(s, bearing))
                                return true;
                        for (std::uint8_t i = 0; i < Tune::kLightsCount; ++i)
                        {
                            DungeonKit::LightSector cone;
                            cone.bearing = c.BearingOf(i);
                            cone.angleDeg = Tune::kLightsConeDeg;
                            if (inside(cone, bearing))
                                return true;
                        }
                        return false;
                    };
                    std::vector<DungeonKit::LightSector> const before = sectors(from);
                    for (bool reversal : { false, true })
                    {
                        DungeonKit::LightClock next = from;
                        if (reversal)
                            next.Reverse(Tune::kReverseStopMs);
                        else
                            next.Advance(win.stepMs);
                        std::vector<DungeonKit::LightSector> const after = sectors(next);
                        for (Spot const& q : spots)
                        {
                            if (covered(from, before, q.bearing))
                                continue;
                            for (DungeonKit::LightSector const& s : after)
                            {
                                if (!inside(s, q.bearing))
                                    continue;
                                ++newly;
                                reversalNewly += reversal ? 1 : 0;
                                float const depthDeg = s.angleDeg / 2.f - std::fabs(DiffDeg(q.bearing, s.bearing));
                                float const side = depthDeg >= 90.f ? q.yd : q.yd * std::sin(depthDeg * rad);
                                float const tip = reach - q.yd;
                                tipNearest += side + 1.f > tip ? 1 : 0;
                                tipNearestOld += side > Tune::kLightReachYd - q.yd ? 1 : 0;
                                worstSide = std::max(worstSide, side);
                                minTipLead = std::min(minTipLead, tip - side);
                                break;
                            }
                        }
                    }
                }
        }
        std::printf("look-ahead side exit: newly=%u (reversal %u) worst-side=%.1fyd min-tip-lead=%.1fyd "
            "tip-nearest=%u (30 yd sectors: %u)\n", newly, reversalNewly, worstSide, minTipLead, tipNearest,
            tipNearestOld);
        CHECK(newly > 50000 && reversalNewly > 1000);
        CHECK(tipNearest == 0);
        CHECK(worstSide <= 20.f);
        CHECK(tipNearestOld > 0);       // the trap tr-20261204-214107-1 fell into, on the old 30 yd sectors
        // The run's tank at the 8 s step: 21 yd, 223.3 degrees, light 0's sector about 194-290 degrees.
        {
            DungeonKit::LightClock clock(AlertLightsStartBearing(true, 0.f), Tune::kLightsDegPerSec,
                Tune::kLightsCount, kLightsStartDirection);
            clock.Hold(Tune::kLightsDarkMs);
            clock.Advance(8000);
            DungeonKit::LightSector const s = DungeonKit::SweptSector(clock.Ahead(0, Tune::kLightsLateLookAheadMs),
                Tune::kLightsConeDeg);
            float const bearing = 223.3f * rad;
            CHECK(inside(s, bearing));
            float const depthDeg = s.angleDeg / 2.f - std::fabs(DiffDeg(bearing, s.bearing));
            CHECK(depthDeg > 25.f && depthDeg < 33.f);
            float const side = 21.f * std::sin(depthDeg * rad);
            CHECK(side > Tune::kLightReachYd - 21.f);       // 30 yd: the tip (9 yd) was nearer
            CHECK(side + 1.f <= reach - 21.f);              // 60 yd: the side (about 10 yd) is
        }
    }

    // STAGE-HEROIC-11 fix F: one Response Team per camera excursion. The cameras' judge every 0.5 s (TrackExcursion,
    // then JudgeCamera), the machine's 3 s latch, and the team rule on each camera Spotted.
    struct ExcursionRun
    {
        std::uint32_t spotted = 0;
        std::uint32_t teams = 0;
    };

    template <typename Sees>
    ExcursionRun RunCameras(Sees sees, std::uint32_t fromMs, std::uint32_t toMs, CameraWatch& w)
    {
        ExcursionRun run;
        bool spottedOnce = false;
        std::uint32_t lastSpotMs = 0;
        for (std::uint32_t t = fromMs; t <= toMs; t += Tune::kCameraEveryMs)
        {
            bool const s = sees(t);
            TrackExcursion(w.excursion, s, t);
            if (JudgeCamera(w, s, t) != CameraStep::Spot)
                continue;
            if (spottedOnce && t - lastSpotMs < Tune::kSpottedLatchMs)
                continue;
            spottedOnce = true;
            lastSpotMs = t;
            ++run.spotted;
            run.teams += ExcursionTeamDue(w.excursion, t) ? 1 : 0;
        }
        return run;
    }

    void TestCameraExcursion()
    {
        CHECK(Tune::kCameraExcursionEndMs == Tune::kSpottedLatchMs);
        // The pure rule.
        {
            CameraExcursion e;
            TrackExcursion(e, true, 10000);
            CHECK(ExcursionTeamDue(e, 10000));                  // the first: opens it
            CHECK(e.open && e.openedAtMs == 10000);
            for (std::uint32_t t = 10500; t <= 13000; t += 500)
                TrackExcursion(e, true, t);                     // seen on every judge
            CHECK(!ExcursionTeamDue(e, 13000) && e.skipped == 1);
            TrackExcursion(e, false, 15500);                    // 2.5 s unseen: still open
            CHECK(e.open);
            TrackExcursion(e, false, 16000);                    // 3 s since the last sight: ended
            CHECK(!e.open);
            TrackExcursion(e, true, 20000);
            CHECK(ExcursionTeamDue(e, 20000) && e.skipped == 0);
            // A gap with no judge at all (dead, out of the map) past the period ends it too.
            TrackExcursion(e, true, 40000);
            CHECK(!e.open);
        }
        // Diag 10's tank: out from about 10 s to 15.7 s, then from about 29 s to 36.2 s: 4 Spotteds, 2 teams (was 4).
        {
            CameraWatch w;
            auto out = [](std::uint32_t t) { return (t >= 10000 && t < 15700) || (t >= 29000 && t < 36200); };
            ExcursionRun const run = RunCameras(out, 0, 60000, w);
            CHECK(run.spotted == 4);
            CHECK(run.teams == 2);
        }
        // One long excursion (20 s out): 6 Spotteds through the latch, 1 team.
        {
            CameraWatch w;
            auto out = [](std::uint32_t t) { return t >= 10000 && t < 30000; };
            ExcursionRun const run = RunCameras(out, 0, 40000, w);
            CHECK(run.spotted == 6);
            CHECK(run.teams == 1);
        }
        // A step back inside for 2 s and out again is the same excursion (no new team); 3.5 s inside ends it.
        {
            CameraWatch w;
            auto blip = [](std::uint32_t t) { return (t >= 10000 && t < 14000) || (t >= 16000 && t < 22000); };
            ExcursionRun const a = RunCameras(blip, 0, 25000, w);
            CHECK(a.spotted == 3);
            CHECK(a.teams == 1);
            CameraWatch v;
            auto apart = [](std::uint32_t t) { return (t >= 10000 && t < 14000) || (t >= 17500 && t < 22000); };
            ExcursionRun const b = RunCameras(apart, 0, 25000, v);
            CHECK(b.spotted == 2);
            CHECK(b.teams == 2);
        }
        // Two players keep their own excursions.
        {
            CameraWatch a, b;
            auto out = [](std::uint32_t t) { return t >= 10000 && t < 20000; };
            CHECK(RunCameras(out, 0, 25000, a).teams == 1);
            CHECK(RunCameras(out, 0, 25000, b).teams == 1);
        }
    }

    // GN2-7 fix C: the bots' strict floor leaves the Workshop Door corridor out (a dead end inside the lights' reach)
    // and changes nothing else that matters: the 11-16 yd band, the approach arm and the door arm's open side.
    void TestStrictFloor()
    {
        Vec2 const spot = kAlertSystemSpawn.XY();
        float const z = kAlertSystemSpawn.z;
        std::vector<Vec2> const cut = HallWithoutCorridor();
        CHECK(cut.size() == kHallPolygon.size() - 3);
        CHECK(PolygonArea(cut) < PolygonArea(std::vector<Vec2>(kHallPolygon.begin(), kHallPolygon.end())));
        Arena const fight = FightFloorArena(spot, Tune::kBotFloorYd);
        Arena const strict = StrictFloorArena(spot, Tune::kBotFloorYd);
        float const fightArea = PolygonArea(FightFloorPolygon(spot, Tune::kBotFloorYd));
        float const strictArea = PolygonArea(StrictFloorPolygon(spot, Tune::kBotFloorYd));
        CHECK(strictArea < fightArea && strictArea > fightArea - 100.f);
        CHECK(Near(DungeonKit::Distance(spot, kCorridorMouthSouth), 19.f, 0.1f));
        CHECK(Near(DungeonKit::Distance(spot, kCorridorMouthNorth), 31.6f, 0.1f));
        CHECK(kCorridorNorthIndex == 29 && kCorridorSouthIndex == 33);
        CHECK(HallVertexIndex({ 1.f, 2.f }) == kHallPolygon.size());
        // tr-20261204-060802-1's tank: the corridor neck it escaped into (L3604) and the next spot up it
        Vec2 const neck{ -754.7f, 244.3f };
        Vec2 const up{ -754.7f, 250.0f };
        CHECK(fight.Contains(neck, z) && fight.Contains(up, z));
        CHECK(!strict.Contains(neck, z) && !strict.Contains(up, z));
        // nothing within 18.5 yd changes (the band ends at 16), and the strict floor is inside the old one
        std::uint32_t samples = 0;
        for (float x = -30.f; x <= 30.f; x += 0.5f)
            for (float y = -30.f; y <= 30.f; y += 0.5f)
            {
                Vec2 const p{ spot.x + x, spot.y + y };
                bool const f = fight.Contains(p, z);
                bool const s = strict.Contains(p, z);
                CHECK(!s || f);
                if (DungeonKit::Distance(spot, p) <= 18.5f)
                {
                    CHECK(f == s);
                    ++samples;
                }
            }
        CHECK(samples > 3000);
        // every bearing with band floor keeps it
        for (float d = 0.f; d < 360.f; d += 1.f)
            for (float yd = Tune::kBandMinYd; yd <= Tune::kBandMaxYd; yd += 0.5f)
                CHECK(fight.Contains(At(spot, d * DungeonKit::kPi / 180.f, yd), z)
                    == strict.Contains(At(spot, d * DungeonKit::kPi / 180.f, yd), z));
        // the gather's standoff on the approach arm (24.9 yd: the spawn facing and the party's 222.6 degrees), and
        // the door arm's open side (40-60 degrees at 26 yd)
        CHECK(strict.Contains(At(spot, kAlertSystemSpawn.o, 24.9f), z));
        CHECK(strict.Contains(At(spot, 222.6f * DungeonKit::kPi / 180.f, 24.9f), z));
        for (float d = 40.f; d <= 60.f; d += 5.f)
            CHECK(strict.Contains(At(spot, d * DungeonKit::kPi / 180.f, 26.f), z));
        // the corridor's bearings (86-96 degrees) have no strict floor past the neck
        for (float d = 86.f; d <= 96.f; d += 1.f)
            for (float yd = 20.f; yd <= 28.f; yd += 0.5f)
                CHECK(!strict.Contains(At(spot, d * DungeonKit::kPi / 180.f, yd), z));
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
    TestLateLookAhead();
    TestLateLookAheadReach();
    TestLookAheadSideExit();
    TestCameraExcursion();
    TestStrictFloor();
    TestBand();
    TestArrival();
    return Report("gnomer_alert_test");
}
