// Host tests for the shared dungeon kit's turning lights (Gnomeregan WP-KT-G, F23, F53; SP MA1, MA2, MA4, MT23):
// DungeonKitLightLogic.h (LightClock, SweptSector, InLight, TouchLatch), and the line lights (Blackfathom Deeps
// KT-BFD F24, Ghamoo-ra's Spout: InLineLight, LineSweptZones, InLineSweep); with KIT_LIGHTS_BM_PARITY and BM_SRC,
// InLineLight against MechanicGeometry.h's Contains for a Line.
#include "DungeonKitLightLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <vector>

#ifdef KIT_LIGHTS_BM_PARITY
#include "MechanicGeometry.h"       // tests/run.sh's parity job: -DKIT_LIGHTS_BM_PARITY -I "$BM_SRC"
#endif

using namespace DungeonKit;

namespace
{
    float Deg(float rad)
    {
        return rad * 180.f / kPi;
    }

    float Rad(float deg)
    {
        return deg * kPi / 180.f;
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    // Angular distance in degrees, [0, 180].
    float Gap(float aRad, float bRad)
    {
        float d = std::fmod(std::fabs(aRad - bRad), kTwoPi);
        if (d > kPi)
            d = kTwoPi - d;
        return Deg(d);
    }

    void TestClock()
    {
        LightClock c(0.f, 12.f, 2);
        CHECK(c.Count() == 2 && c.Direction() == 1 && c.Turning());
        CHECK(Near(Deg(c.BearingOf(1)), 180.f));                    // MA2: opposite each other
        c.Advance(1000);
        CHECK(Near(Deg(c.Bearing()), 12.f));
        CHECK(Near(Deg(c.BearingOf(1)), 192.f));

        // A hold runs down first; the rest of the tick turns.
        c.Hold(2000);
        CHECK(!c.Turning());
        c.Advance(1500);
        CHECK(Near(Deg(c.Bearing()), 12.f));
        c.Advance(1000);                                            // 500 held, 500 turning
        CHECK(Near(Deg(c.Bearing()), 18.f) && c.Turning());

        // MA4: stop 2 s, then the other way.
        c.Reverse(2000);
        CHECK(c.Direction() == -1 && c.HoldLeftMs() == 2000 && c.Reversals() == 1);
        c.Advance(3000);
        CHECK(Near(Deg(c.Bearing()), 6.f));
        c.Advance(1000);
        CHECK(Near(Deg(c.Bearing()), 354.f));                       // wraps below 0

        // +10% per Spotted (MA2): two touches = 14.4 deg/s.
        c.SetSpeed(12.f * 1.2f);
        c.Advance(1000);
        CHECK(Near(Deg(c.Bearing()), 339.6f, 0.02f));
        CHECK(Near(c.TurnedDeg(), 12.f + 6.f + 12.f + 12.f + 14.4f, 0.02f));
        c.SetSpeed(-5.f);
        CHECK(c.DegPerSec() == 0.f && !c.Turning());

        // A shorter hold never cuts a longer one.
        LightClock h(0.f, 10.f, 1);
        h.Hold(3000);
        h.Hold(1000);
        CHECK(h.HoldLeftMs() == 3000);
        // Clockwise from 10 degrees.
        LightClock cw(Rad(10.f), 20.f, 1, -1);
        cw.Advance(1000);
        CHECK(Near(Deg(cw.Bearing()), 350.f));
    }

    // The look ahead: the arc the middle sweeps over the horizon, the hold first, the direction it now turns.
    void TestAhead()
    {
        LightClock c(Rad(90.f), 12.f, 2);
        LightArc a = c.Ahead(0, 3000);
        CHECK(Near(Deg(a.from), 90.f) && Near(Deg(a.sweep), 36.f));
        a = c.Ahead(1, 3000);
        CHECK(Near(Deg(a.from), 270.f) && Near(Deg(a.sweep), 36.f));
        c.Reverse(2000);
        a = c.Ahead(0, 3000);                                       // 2 s still, 1 s back
        CHECK(Near(Deg(a.sweep), -12.f));
        a = c.Ahead(0, 1500);                                       // all inside the stop
        CHECK(a.sweep == 0.f);
        CHECK(c.Ahead(0, 0).sweep == 0.f);

        // MA1 (normal): 40 degrees, 2 s dim then 60 degrees clockwise at 20 deg/s; the swept floor is 100 degrees.
        LightClock n(Rad(30.f), 20.f, 1, -1);
        n.Hold(2000);
        LightArc const sweep = n.Ahead(0, 5000);
        CHECK(Near(Deg(sweep.sweep), -60.f));
        LightSector const floor = SweptSector(sweep, 40.f);
        CHECK(Near(floor.angleDeg, 100.f) && Near(Deg(floor.bearing), 0.f, 0.02f) && !floor.Full());
    }

    void TestSector()
    {
        LightSector s = SweptSector({ 0.f, Rad(36.f) }, 30.f);
        CHECK(Near(s.angleDeg, 66.f) && Near(Deg(s.bearing), 18.f));
        s = SweptSector({ Rad(10.f), Rad(-40.f) }, 30.f);
        CHECK(Near(s.angleDeg, 70.f) && Near(Deg(s.bearing), 350.f, 0.02f));
        s = SweptSector({ 0.f, Rad(400.f) }, 30.f);
        CHECK(s.Full() && s.angleDeg == 360.f);
        s = SweptSector({ Rad(45.f), 0.f }, 30.f);                  // standing still: the cone itself
        CHECK(Near(s.angleDeg, 30.f) && Near(Deg(s.bearing), 45.f));
    }

    void TestInLight()
    {
        Vec2 const apex{ 0.f, 0.f };
        float const b = Rad(90.f);                                  // toward +y
        CHECK(InLight(apex, b, 30.f, 30.f, { 0.f, 10.f }));
        CHECK(InLight(apex, b, 30.f, 30.f, { 0.f, 30.f }));         // the edge counts
        CHECK(!InLight(apex, b, 30.f, 30.f, { 0.f, 30.5f }));
        CHECK(!InLight(apex, b, 30.f, 30.f, { 0.f, -10.f }));       // behind
        // 14 degrees off the middle is inside a 30 degree cone, 16 is not.
        CHECK(InLight(apex, b, 30.f, 30.f, { 20.f * std::cos(Rad(104.f)), 20.f * std::sin(Rad(104.f)) }));
        CHECK(!InLight(apex, b, 30.f, 30.f, { 20.f * std::cos(Rad(106.f)), 20.f * std::sin(Rad(106.f)) }));
        CHECK(!InLight(apex, b, 30.f, 30.f, { 0.f, 2.f }, 3.f));    // inside the inner radius
        CHECK(InLight(apex, b, 360.f, 30.f, { 0.f, -10.f }));
        CHECK(InLight(apex, b, 30.f, 30.f, apex));                  // the apex itself
    }

    // The look ahead covers every point a light touches over its horizon (sampled every 50 ms, 11 bearings across the
    // cone, out to its length), and the sector has the cone's own width on each side, no more.
    void TestSectorCovers()
    {
        int misses = 0;
        for (int dir : { 1, -1 })
            for (std::uint32_t hold : { 0u, 1000u, 2000u })
            {
                LightClock c(Rad(200.f), 12.f, 2, dir);
                c.Hold(hold);
                std::uint32_t const horizon = 3000;
                for (std::uint8_t i = 0; i < 2; ++i)
                {
                    LightSector const s = SweptSector(c.Ahead(i, horizon), 30.f);
                    LightClock walk = c;
                    for (std::uint32_t t = 0; t <= horizon; t += 50)
                    {
                        float const mid = walk.BearingOf(i);
                        for (float off = -14.9f; off <= 14.95f; off += 2.98f)    // the edges, inside by 0.1
                            for (float r = 1.f; r <= 29.95f; r += 7.225f)    // to 29.9
                            {
                                Vec2 const p{ r * std::cos(mid + Rad(off)), r * std::sin(mid + Rad(off)) };
                                if (!InLight({ 0.f, 0.f }, s.bearing, s.angleDeg, 30.f, p))
                                    ++misses;
                            }
                        walk.Advance(50);
                    }
                    // Tight: the sector's edges are the cone's at the arc's two ends.
                    LightArc const a = c.Ahead(i, horizon);
                    CHECK(Near(Gap(s.bearing, a.from) + 15.f, s.angleDeg * 0.5f, 0.05f));
                }
            }
        CHECK(misses == 0);
    }

    void TestLatch()
    {
        TouchLatch l;
        CHECK(l.Try(7, 0, 3000));
        CHECK(!l.Try(7, 2999, 3000));
        CHECK(l.LeftMs(7, 2000, 3000) == 1000);
        CHECK(l.Try(8, 100, 3000));                                 // per player
        CHECK(l.Try(7, 3000, 3000));
        CHECK(l.LeftMs(7, 3000, 3000) == 3000 && l.LeftMs(9, 0, 3000) == 0);
        CHECK(l.Size() == 2);
        l.Clear();
        CHECK(l.Try(7, 3001, 3000) && l.Size() == 1);
    }

    // Uldaman WP-KT-U (F14, SP LD4): Olaf's Guard, a cone that stands and turns in 2 s steps.
    void TestTurnTo()
    {
        LightClock c(Rad(10.f), 0.f, 1);
        CHECK(!c.Turning() && !c.Stepping());
        float const by = c.TurnTo(Rad(70.f), 2000);
        CHECK(Near(Deg(by), 60.f, 0.05f) && c.Stepping() && c.Turning() && c.StepLeftMs() == 2000);
        c.Advance(1000);
        CHECK(Gap(c.Bearing(), Rad(40.f)) < 0.05f);                   // halfway
        c.Advance(1500);                                              // past the end: lands exactly, then stands
        CHECK(Gap(c.Bearing(), Rad(70.f)) < 0.01f && !c.Stepping() && !c.Turning());
        CHECK(Near(c.TurnedDeg(), 60.f, 0.05f));
        // the shortest way across 0: 350 -> 20 turns +30, 20 -> 300 turns -80
        LightClock w(Rad(350.f), 0.f, 1);
        CHECK(Near(Deg(w.TurnTo(Rad(20.f), 1000)), 30.f, 0.05f));
        w.Advance(1000);
        CHECK(Gap(w.Bearing(), Rad(20.f)) < 0.01f);
        CHECK(Near(Deg(w.TurnTo(Rad(300.f), 2000)), -80.f, 0.05f));
        w.Advance(500);
        CHECK(Gap(w.Bearing(), Rad(0.f)) < 0.05f);                    // -20 after a quarter
        // a hold first (the delay), then the step
        LightClock h(0.f, 0.f, 1);
        h.Hold(1000);
        h.TurnTo(Rad(90.f), 2000);
        h.Advance(1000);
        CHECK(Gap(h.Bearing(), 0.f) < 0.01f && h.StepLeftMs() == 2000);
        h.Advance(1000);
        CHECK(Gap(h.Bearing(), Rad(45.f)) < 0.05f);
        // instant
        LightClock i(0.f, 0.f, 2);
        i.TurnTo(Rad(100.f), 0);
        CHECK(Gap(i.Bearing(), Rad(100.f)) < 0.01f && Gap(i.BearingOf(1), Rad(280.f)) < 0.01f && !i.Stepping());
        // a new TurnTo replaces the running one from where the light is
        LightClock r(0.f, 0.f, 1);
        r.TurnTo(Rad(90.f), 2000);
        r.Advance(1000);
        CHECK(Near(Deg(r.TurnTo(Rad(0.f), 1000)), -45.f, 0.1f));
        r.Advance(1000);
        CHECK(Gap(r.Bearing(), 0.f) < 0.01f);
        // Reverse drops a running step where it is
        LightClock v(0.f, 0.f, 1);
        v.TurnTo(Rad(90.f), 2000);
        v.Advance(1000);
        v.Reverse(0);
        CHECK(!v.Stepping());
        v.Advance(1000);
        CHECK(Gap(v.Bearing(), Rad(45.f)) < 0.05f);
        // the continuous rate resumes after the step
        LightClock k(0.f, 10.f, 1);
        k.TurnTo(Rad(-30.f), 1000);
        k.Advance(2000);                                              // -30 by step, then +10 by turn
        CHECK(Gap(k.Bearing(), Rad(-20.f)) < 0.05f);
    }

    // The look ahead covers the step's arc (the bots leave the floor the cone is about to cross).
    void TestTurnToAhead()
    {
        LightClock c(Rad(10.f), 0.f, 1);
        LightArc a = c.Ahead(0, 3000);
        CHECK(Near(a.sweep, 0.f));
        c.TurnTo(Rad(70.f), 2000);
        a = c.Ahead(0, 3000);
        CHECK(Gap(a.from, Rad(10.f)) < 0.01f && Near(Deg(a.sweep), 60.f, 0.05f));
        LightSector s = SweptSector(a, 120.f);
        CHECK(Near(s.angleDeg, 180.f, 0.1f) && Gap(s.bearing, Rad(40.f)) < 0.05f);
        a = c.Ahead(0, 1000);                                         // a short horizon: half the step
        CHECK(Near(Deg(a.sweep), 30.f, 0.05f));
        c.Hold(500);
        a = c.Ahead(0, 1000);                                         // the hold first
        CHECK(Near(Deg(a.sweep), 15.f, 0.05f));
        // a step one way, the continuous turn the other: the arc covers both ends
        LightClock m(0.f, 20.f, 1, 1);
        m.TurnTo(Rad(-40.f), 1000);
        a = m.Ahead(0, 4000);                                         // -40, then +60 by turn: from -40 to +20
        CHECK(Gap(a.from, Rad(-40.f)) < 0.05f && Near(Deg(a.sweep), 60.f, 0.1f));
        a = m.Ahead(0, 2000);                                         // -40, then +20: from -40 to 0
        CHECK(Gap(a.from, Rad(-40.f)) < 0.05f && Near(Deg(a.sweep), 40.f, 0.1f));
        // no step: the old shape (from = the bearing, a signed sweep)
        LightClock n(Rad(30.f), 12.f, 1, -1);
        a = n.Ahead(0, 5000);
        CHECK(Gap(a.from, Rad(30.f)) < 0.01f && Near(Deg(a.sweep), -60.f, 0.05f));
    }

    // Olaf turns toward the most players: 120 degrees, 10 yd.
    void TestBestCover()
    {
        Vec2 const olaf{ 0.f, 0.f };
        std::vector<Vec2> players{ { 5.f, 0.5f }, { 4.f, 2.f }, { 6.f, -1.f }, { -5.f, 0.f } };
        CoverPick p = BestCover(olaf, players, 120.f, 10.f, kPi);
        CHECK(p.count == 3);
        CHECK(InLight(olaf, p.bearing, 120.f, 10.f, players[0]) && InLight(olaf, p.bearing, 120.f, 10.f, players[1])
            && InLight(olaf, p.bearing, 120.f, 10.f, players[2]));
        // out of reach players do not count; none in reach keeps the bearing
        std::vector<Vec2> far{ { 30.f, 0.f }, { 0.f, 40.f } };
        p = BestCover(olaf, far, 120.f, 10.f, Rad(33.f));
        CHECK(p.count == 0 && Gap(p.bearing, Rad(33.f)) < 0.01f);
        // a tie goes to the smallest turn: one player east, one west, the cone at 20 degrees: the east player's edge
        // candidate (30 degrees, a 10 degree turn) beats its middle (20) and the west player (160)
        std::vector<Vec2> two{ { 5.f, 0.f }, { -5.f, 0.f } };
        p = BestCover(olaf, two, 60.f, 10.f, Rad(20.f));
        CHECK(p.count == 1 && Gap(p.bearing, Rad(30.f)) < 0.1f && InLight(olaf, p.bearing, 60.f, 10.f, two[0]));
        // two players 100 degrees apart fit one 120 degree cone (the edge candidates find it)
        std::vector<Vec2> wide{ { 5.f * std::cos(Rad(0.f)), 5.f * std::sin(Rad(0.f)) },
            { 5.f * std::cos(Rad(100.f)), 5.f * std::sin(Rad(100.f)) } };
        p = BestCover(olaf, wide, 120.f, 10.f, Rad(200.f));
        CHECK(p.count == 2);
    }

    // STAGE-HEROIC-11 fix A: the look-ahead's own length when set, else the light's (every other user: 0).
    void TestLookAheadReach()
    {
        CHECK(Near(LookAheadReachYd(30.f, 0.f), 30.f, 0.001f));
        CHECK(Near(LookAheadReachYd(10.f, 0.f), 10.f, 0.001f));
        CHECK(Near(LookAheadReachYd(30.f, 60.f), 60.f, 0.001f));
        CHECK(Near(LookAheadReachYd(30.f, -1.f), 30.f, 0.001f));
    }
}

namespace
{
    // F24: Ghamoo-ra's Spout, a 45 by 4 yd jet, one turn in 16 s (22.5 degrees a second).
    float constexpr kSpoutLen = 45.f;
    float constexpr kSpoutWidth = 4.f;

    void TestInLineLight()
    {
        Vec2 const apex{ 0.f, 0.f };
        CHECK(InLineLight(apex, 0.f, kSpoutLen, kSpoutWidth, { 10.f, 1.9f }));
        CHECK(InLineLight(apex, 0.f, kSpoutLen, kSpoutWidth, { 10.f, -2.f }));        // the edge
        CHECK(!InLineLight(apex, 0.f, kSpoutLen, kSpoutWidth, { 10.f, 2.1f }));
        CHECK(!InLineLight(apex, 0.f, kSpoutLen, kSpoutWidth, { -0.5f, 0.f }));       // behind the apex
        CHECK(InLineLight(apex, 0.f, kSpoutLen, kSpoutWidth, { 45.f, 0.f }));
        CHECK(!InLineLight(apex, 0.f, kSpoutLen, kSpoutWidth, { 45.2f, 0.f }));
        // turned 90 degrees (toward +y, west): the line runs along +y
        CHECK(InLineLight(apex, Rad(90.f), kSpoutLen, kSpoutWidth, { 1.5f, 30.f }));
        CHECK(!InLineLight(apex, Rad(90.f), kSpoutLen, kSpoutWidth, { 30.f, 1.5f }));
        // a cone of the same length is 0 wide at the apex (FF flag 14): the line covers the inner band, the cone not
        CHECK(InLineLight(apex, 0.f, kSpoutLen, kSpoutWidth, { 5.f, 1.8f }));
        CHECK(!InLight(apex, 0.f, 5.f, kSpoutLen, { 5.f, 1.8f }));
    }

    // Every point the line covers while it turns through `arc` is in the look ahead's zones.
    std::uint32_t SweepMisses(LightArc const& arc, LineSweep const& w)
    {
        std::uint32_t misses = 0;
        Vec2 const apex{ 0.f, 0.f };
        int constexpr kSteps = 120;
        for (int i = 0; i <= kSteps; ++i)
        {
            float const b = arc.from + arc.sweep * static_cast<float>(i) / kSteps;
            for (float along = 0.f; along <= kSpoutLen - 0.1f; along += 0.5f)
                for (float across = -kSpoutWidth / 2.f; across <= kSpoutWidth / 2.f + 1e-3f; across += 0.5f)
                {
                    Vec2 const p{ along * std::cos(b) - across * std::sin(b),
                        along * std::sin(b) + across * std::cos(b) };
                    if (!InLineSweep(apex, w, kSpoutLen, kSpoutWidth, p))
                        ++misses;
                }
        }
        return misses;
    }

    void TestLineSweep()
    {
        // 1.5 s ahead at 22.5 degrees a second (rule 103's teaching warning): 33.75 degrees
        LightClock turning(0.f, 22.5f, 1, 1);
        LightArc const arc = turning.Ahead(0, 1500);
        CHECK(Near(Deg(arc.sweep), 33.75f, 0.01f));
        LineSweep const w = LineSweptZones(arc, kSpoutLen, kSpoutWidth);
        CHECK(Near(w.sector.angleDeg, 33.75f, 0.01f) && !w.sector.Full());
        CHECK(Near(w.reachYd, std::hypot(45.f, 2.f), 0.01f));
        CHECK(Near(Deg(w.startBearing), 0.f) && Near(Deg(w.endBearing), 33.75f, 0.01f));
        CHECK(SweepMisses(arc, w) == 0);
        Vec2 const apex{ 0.f, 0.f };
        // the floor the jet reaches in 1.5 s is marked; behind it and past the horizon is not
        CHECK(InLineSweep(apex, w, kSpoutLen, kSpoutWidth, Advance(apex, Rad(30.f), 10.f)));
        CHECK(InLineSweep(apex, w, kSpoutLen, kSpoutWidth, Advance(apex, Rad(33.f), 44.f)));
        CHECK(!InLineSweep(apex, w, kSpoutLen, kSpoutWidth, Advance(apex, Rad(-20.f), 10.f)));
        CHECK(!InLineSweep(apex, w, kSpoutLen, kSpoutWidth, Advance(apex, Rad(60.f), 10.f)));
        // the inner band (5 yd from him) beside the line's start: the end line's width covers it
        CHECK(InLineSweep(apex, w, kSpoutLen, kSpoutWidth, { 5.f, -1.5f }));

        // clockwise (the direction alternates per Spout)
        LightClock cw(Rad(90.f), 22.5f, 1, -1);
        LightArc const back = cw.Ahead(0, 2000);
        CHECK(Near(Deg(back.sweep), -45.f, 0.01f));
        LineSweep const wb = LineSweptZones(back, kSpoutLen, kSpoutWidth);
        CHECK(SweepMisses(back, wb) == 0);
        CHECK(InLineSweep(apex, wb, kSpoutLen, kSpoutWidth, Advance(apex, Rad(50.f), 20.f)));
        CHECK(!InLineSweep(apex, wb, kSpoutLen, kSpoutWidth, Advance(apex, Rad(100.f), 20.f)));

        // a reversal: a 1 s stop, then the other way
        LightClock rev(0.f, 22.5f, 1, 1);
        rev.Reverse(1000);
        LightArc const after = rev.Ahead(0, 3000);
        CHECK(Near(Deg(after.sweep), -45.f, 0.01f));
        CHECK(SweepMisses(after, LineSweptZones(after, kSpoutLen, kSpoutWidth)) == 0);

        // still (held): the line alone, no sector
        LightClock held(Rad(45.f), 0.f, 1, 1);
        LineSweep const still = LineSweptZones(held.Ahead(0, 3000), kSpoutLen, kSpoutWidth);
        CHECK(Near(still.sector.angleDeg, 0.f));
        CHECK(InLineSweep(apex, still, kSpoutLen, kSpoutWidth, Advance(apex, Rad(45.f), 30.f)));
        CHECK(!InLineSweep(apex, still, kSpoutLen, kSpoutWidth, Advance(apex, Rad(55.f), 30.f)));

        // the whole Spout (16 s): a full circle
        LineSweep const whole = LineSweptZones(turning.Ahead(0, 16000), kSpoutLen, kSpoutWidth);
        CHECK(whole.sector.Full());
        CHECK(InLineSweep(apex, whole, kSpoutLen, kSpoutWidth, Advance(apex, Rad(200.f), 40.f)));
    }

#ifdef KIT_LIGHTS_BM_PARITY
    // The judge's line is the registry's: InLineLight against MechanicGeometry.h's Contains for a Line, |dz| 0.
    void TestLineParity()
    {
        namespace Geo = BossMechanics::Geo;
        BossMechanics::Shape const line = BossMechanics::Shape::Line(kSpoutLen, kSpoutWidth);
        std::uint32_t disagree = 0;
        std::uint32_t n = 0;
        for (float o : { 0.f, 0.7f, 1.9f, 3.1f, 4.4f, 5.9f })
        {
            Geo::Pose const pose{ 3.f, -2.f, 0.f, o };
            for (float x = -50.f; x <= 50.f; x += 0.7f)
                for (float y = -50.f; y <= 50.f; y += 0.7f)
                {
                    bool const kit = InLineLight({ 3.f, -2.f }, o, kSpoutLen, kSpoutWidth, { x, y });
                    bool const bm = Geo::Contains(line, pose, Geo::Vec3{ x, y, 0.f });
                    if (kit != bm)
                        ++disagree;
                    ++n;
                }
        }
        CHECK(n > 100000);
        CHECK(disagree == 0);
    }
#endif
}

int main()
{
    TestTurnTo();
    TestTurnToAhead();
    TestBestCover();
    TestClock();
    TestAhead();
    TestSector();
    TestInLight();
    TestSectorCovers();
    TestLatch();
    TestLookAheadReach();
    TestInLineLight();
    TestLineSweep();
#ifdef KIT_LIGHTS_BM_PARITY
    TestLineParity();
#endif
    return Report("kit_lights_test");
}
