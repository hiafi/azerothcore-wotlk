// Host tests for the shared kit's roamers and the two-way wall ray (Razorfen Downs KT-RFD, F29, F57, F69):
// DungeonKitRoamerLogic.h (the staggered glow, the random legs, the chase-then-roam clock) and
// DungeonKitWallRayLogic.h (the chord through a point, its polygon clip, the bearing pick, where chords meet), plus
// pins on the engine file (the circle canceled on every way out, the callbacks after the sweep, W15). Maraudon KT-MAR
// (F28): the wall-clipped segment (DungeonKitWallSegmentLogic.h: Razorlash's hedge from 6 yd to the first wall, at
// most 39 yd; heroic growth 5 yd per end per 10 s to a wall or another hedge, a sequence over N cycles, B12).
#include "DungeonKitRoamerLogic.h"
#include "DungeonKitWallRayLogic.h"
#include "DungeonKitWallSegmentLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace DungeonKit;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::filesystem::path KitDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Kit";
    }

    // A 40 x 20 room, x 0..40, y 0..20.
    Arena Room()
    {
        return Arena(ArenaRegion::Polygon({ { 0.f, 0.f }, { 40.f, 0.f }, { 40.f, 20.f }, { 0.f, 20.f } }, -5.f,
            5.f));
    }

    // An L-shaped room (concave): the long arm x 0..40, y 0..10, the short arm x 0..10, y 10..30.
    Arena LRoom()
    {
        return Arena(ArenaRegion::Polygon({ { 0.f, 0.f }, { 40.f, 0.f }, { 40.f, 10.f }, { 10.f, 10.f },
            { 10.f, 30.f }, { 0.f, 30.f } }, -5.f, 5.f));
    }

    // A deterministic 0..1 source.
    struct Seq
    {
        std::vector<float> values;
        std::size_t at = 0;
        float operator()() { return values[at++ % values.size()]; }
    };

    void TestStagger()
    {
        // none yet: half the period; one at 0: the other half
        CHECK(StaggerPhase({}, 12000) == 6000);
        CHECK(StaggerPhase({ 0 }, 12000) == 6000);
        // two at 0 and 6000 (one every 6 s): the third at 3000 (the first of the two widest gaps)
        CHECK(StaggerPhase({ 0, 6000 }, 12000) == 3000);
        // three at 0, 3000, 6000: the fourth in the widest gap 6000..12000 -> 9000 (four: one every 3 s)
        CHECK(StaggerPhase({ 0, 3000, 6000 }, 12000) == 9000);
        // the wrap gap counts: 1000 and 2000 -> the gap 2000..13000 -> 7500
        CHECK(StaggerPhase({ 2000, 1000 }, 12000) == 7500);
        // phases past the period are taken modulo it
        CHECK(StaggerPhase({ 12000 }, 12000) == 6000);
        CHECK(StaggerPhase({ 5 }, 0) == 0);
    }

    void TestGlowClock()
    {
        GlowClock g;
        CHECK(g.Update(1000) == GlowStep::None);    // not started
        g.Start(3000, 12000, 2000);
        CHECK(g.Active() && !g.Glowing() && g.NextGlowInMs() == 3000);
        CHECK(g.Update(2999) == GlowStep::None);
        CHECK(g.Update(1) == GlowStep::GlowStart);
        CHECK(g.Glowing() && g.NextGlowInMs() == 12000);
        CHECK(g.Update(1999) == GlowStep::None);
        CHECK(g.Update(1) == GlowStep::Fire);
        CHECK(!g.Glowing() && g.NextGlowInMs() == 10000);
        // the next glow 10 s after the fire: 12 s after the last glow start
        CHECK(g.Update(9999) == GlowStep::None);
        CHECK(g.Update(1) == GlowStep::GlowStart);
        // a long tick carries its overrun: 2500 into a 2000 glow fires with 500 already spent of the wait
        CHECK(g.Update(2500) == GlowStep::Fire);
        CHECK(g.NextGlowInMs() == 9500);
        g.Stop();
        CHECK(!g.Active() && g.Update(100000) == GlowStep::None);
        // glow longer than the period is clamped to it
        GlowClock h;
        h.Start(0, 1000, 5000);
        CHECK(h.Update(0) == GlowStep::GlowStart);
        CHECK(h.Update(1000) == GlowStep::Fire);
        CHECK(h.Update(0) == GlowStep::GlowStart);
    }

    void TestStaggerAcrossClocks()
    {
        // Amnennar's 55%: two spectres; the second joins 0 ms later and staggers by half the period, so the room
        // sees a nova every 6 s; at 30% two more join and the room sees one every 3 s.
        std::vector<GlowClock> clocks(1);
        clocks[0].Start(StaggerPhase({}, 12000));
        auto join = [&]()
        {
            std::vector<std::uint32_t> phases;
            for (GlowClock const& c : clocks)
                phases.push_back(c.NextGlowInMs());
            GlowClock c;
            c.Start(StaggerPhase(phases, 12000));
            clocks.push_back(c);
        };
        join();
        join();
        join();
        std::vector<std::uint32_t> fires;
        for (std::uint32_t t = 1; t <= 24000; ++t)
            for (GlowClock& c : clocks)
                if (c.Update(1) == GlowStep::Fire)
                    fires.push_back(t);
        CHECK(fires.size() == 8);
        for (std::size_t i = 1; i < fires.size(); ++i)
            CHECK(fires[i] - fires[i - 1] == 3000);
    }

    void TestArenaBoxAndCandidates()
    {
        Box2 const box = ArenaBox(LRoom());
        CHECK(Near(box.minX, 0.f) && Near(box.maxX, 40.f) && Near(box.minY, 0.f) && Near(box.maxY, 30.f));
        Arena circle(ArenaRegion::Circle({ 5.f, 5.f }, 2.f, -1.f, 1.f));
        Box2 const cb = ArenaBox(circle);
        CHECK(Near(cb.minX, 3.f) && Near(cb.maxX, 7.f) && Near(cb.minY, 3.f) && Near(cb.maxY, 7.f));
        CHECK(Near(ArenaBox(Arena()).maxX, 0.f));

        // draws outside the L (the empty corner x > 10, y > 10) are dropped; so is the wrong z
        Seq rand{ { 0.5f, 0.5f, 0.1f, 0.1f, 0.9f, 0.2f } };     // (20, 15) out, (4, 3) in, (36, 6) in
        std::vector<Vec2> const c = RoamCandidates(LRoom(), 0.f, 3, std::ref(rand));
        CHECK(c.size() == 2);
        CHECK(Near(c[0].x, 4.f) && Near(c[0].y, 3.f) && Near(c[1].x, 36.f) && Near(c[1].y, 6.f));
        Seq again{ { 0.1f } };
        CHECK(RoamCandidates(LRoom(), 50.f, 4, std::ref(again)).empty());
        CHECK(RoamCandidates(Arena(), 0.f, 4, std::ref(again)).empty());
    }

    void TestPickRoamLeg()
    {
        Vec2 const from{ 0.f, 0.f };
        std::vector<Vec2> const c{ { 3.f, 0.f }, { 30.f, 0.f }, { 12.f, 0.f }, { 15.f, 0.f } };
        // the first inside [8, 25]
        std::optional<Vec2> p = PickRoamLeg(from, c, 8.f, 25.f);
        CHECK(p && Near(p->x, 12.f));
        // the clean test skips 12
        p = PickRoamLeg(from, c, 8.f, 25.f, [](Vec2 v) { return v.x != 12.f; });
        CHECK(p && Near(p->x, 15.f));
        // none in band: the nearest to it (30 misses by 5, 3 by 5 too: the first kept)
        p = PickRoamLeg(from, { { 3.f, 0.f }, { 30.f, 0.f } }, 8.f, 25.f);
        CHECK(p && Near(p->x, 3.f));
        p = PickRoamLeg(from, { { 2.f, 0.f }, { 27.f, 0.f } }, 8.f, 25.f);
        CHECK(p && Near(p->x, 27.f));
        // no upper bound
        p = PickRoamLeg(from, { { 3.f, 0.f }, { 90.f, 0.f } }, 8.f, 0.f);
        CHECK(p && Near(p->x, 90.f));
        // nothing clean
        CHECK(!PickRoamLeg(from, c, 8.f, 25.f, [](Vec2) { return false; }));
        CHECK(!PickRoamLeg(from, {}, 8.f, 25.f));
    }

    void TestPingPongAndPhase()
    {
        bool towardB = false;
        Vec2 const a{ 0.f, 0.f };
        Vec2 const b{ 10.f, 0.f };
        CHECK(Near(PingPongNext(a, b, towardB).x, 10.f) && towardB);
        CHECK(Near(PingPongNext(a, b, towardB).x, 0.f) && !towardB);
        CHECK(Near(PingPongNext(a, b, towardB).x, 10.f));

        // normal storm: 12 s on its mark, then gone
        RoamPhaseClock n;
        n.Start(12000, AfterChase::End);
        CHECK(n.Phase() == RoamPhase::Chase);
        CHECK(n.Update(11999) == RoamPhase::Chase && n.ChaseLeftMs() == 1);
        CHECK(n.Update(1) == RoamPhase::Ended);
        CHECK(n.Update(5000) == RoamPhase::Ended);
        // heroic storm: then it drifts for the fight
        RoamPhaseClock h;
        h.Start(12000, AfterChase::Roam);
        CHECK(h.Update(12000) == RoamPhase::Roam);
        CHECK(h.Update(60000) == RoamPhase::Roam);
        // the mark died: the chase ends at once
        RoamPhaseClock gone;
        gone.Start(12000, AfterChase::Roam);
        CHECK(gone.Update(10, true) == RoamPhase::Roam && gone.ChaseLeftMs() == 0);
        // no chase: roaming from the start
        RoamPhaseClock spectre;
        spectre.Start(0, AfterChase::End);
        CHECK(spectre.Phase() == RoamPhase::Roam && spectre.Update(100000) == RoamPhase::Roam);
    }

    void TestWallReach()
    {
        CHECK(Near(WallReach(60.f, std::nullopt, std::nullopt, 0.f), 60.f));
        CHECK(Near(WallReach(60.f, 12.f, std::nullopt, 0.5f), 11.5f));
        CHECK(Near(WallReach(60.f, 12.f, 7.f, 0.5f), 6.5f));
        CHECK(Near(WallReach(60.f, std::nullopt, 7.f, 0.f), 7.f));
        CHECK(Near(WallReach(60.f, 0.2f, std::nullopt, 0.5f), 0.f));      // never below 0
        CHECK(Near(WallReach(60.f, -3.f, std::nullopt, 0.f), 0.f));
    }

    void TestWallChord()
    {
        Arena const room = Room();
        // through (10, 5), east: the room clips at x 40 (30 yd) and x 0 (10 yd); no mesh hit
        WallChord c = WallChordFrom({ 10.f, 5.f }, 0.f, 0.f, std::nullopt, std::nullopt, &room, 60.f);
        CHECK(c.valid && Near(c.frontYd, 30.f) && Near(c.backYd, 10.f) && Near(c.Length(), 40.f));
        CHECK(Near(c.b.x, 40.f) && Near(c.b.y, 5.f) && Near(c.a.x, 0.f, 0.02f) && Near(c.a.y, 5.f, 0.02f));
        CHECK(Near(c.aZ, 0.f) && Near(c.bZ, 0.f));
        // the mesh stops the front first (a pillar 6 yd east); inset 0.5 both ways
        c = WallChordFrom({ 10.f, 5.f }, 0.f, 0.f, 6.f, std::nullopt, &room, 60.f, 0.5f);
        CHECK(c.valid && Near(c.frontYd, 5.5f) && Near(c.backYd, 9.5f));
        // north (pi / 2): y 5 -> 20 (15) and back to 0 (5)
        c = WallChordFrom({ 10.f, 5.f }, 0.f, kPi / 2.f, std::nullopt, std::nullopt, &room, 60.f);
        CHECK(c.valid && Near(c.frontYd, 15.f) && Near(c.backYd, 5.f));
        // no room: the mesh and maxYd only
        c = WallChordFrom({ 10.f, 5.f }, 0.f, 0.f, 8.f, std::nullopt, nullptr, 25.f);
        CHECK(c.valid && Near(c.frontYd, 8.f) && Near(c.backYd, 25.f));
        // a point the room does not hold: refused
        c = WallChordFrom({ 50.f, 5.f }, 0.f, 0.f, std::nullopt, std::nullopt, &room, 60.f);
        CHECK(!c.valid);
        // the room's z band counts
        c = WallChordFrom({ 10.f, 5.f }, 20.f, 0.f, std::nullopt, std::nullopt, &room, 60.f);
        CHECK(!c.valid);
        // too short for minLength
        c = WallChordFrom({ 10.f, 5.f }, 0.f, kPi / 2.f, std::nullopt, std::nullopt, &room, 60.f, 0.f, 25.f);
        CHECK(!c.valid && Near(c.Length(), 20.f));
        // both sides closed: no chord
        c = WallChordFrom({ 10.f, 5.f }, 0.f, 0.f, 0.f, 0.f, nullptr, 60.f);
        CHECK(!c.valid);

        // the concave L: from (5, 5) east the ray runs the long arm to x 40; north it runs the short arm to y 30
        Arena const l = LRoom();
        c = WallChordFrom({ 5.f, 5.f }, 0.f, 0.f, std::nullopt, std::nullopt, &l, 60.f);
        CHECK(c.valid && Near(c.frontYd, 35.f) && Near(c.backYd, 5.f));
        c = WallChordFrom({ 5.f, 5.f }, 0.f, kPi / 2.f, std::nullopt, std::nullopt, &l, 60.f);
        CHECK(c.valid && Near(c.frontYd, 25.f) && Near(c.backYd, 5.f));
        // from (20, 5) north the inner corner's wall at y 10 stops it (the polygon clip keeps the segment holding
        // the point, never the far arm)
        c = WallChordFrom({ 20.f, 5.f }, 0.f, kPi / 2.f, std::nullopt, std::nullopt, &l, 60.f);
        CHECK(c.valid && Near(c.frontYd, 5.f) && Near(c.backYd, 5.f));
    }

    void TestBearingsAndPick()
    {
        std::vector<float> const b = ChordBearings(0.f, 4);
        CHECK(b.size() == 4 && Near(b[0], 0.f) && Near(b[1], kPi / 4.f) && Near(b[3], 3.f * kPi / 4.f));
        CHECK(ChordBearings(1.f, 0).size() == 1);

        Arena const room = Room();
        std::vector<WallChord> chords;
        for (float bearing : ChordBearings(kPi / 2.f, 2))      // north (20 long), then west-east (40 long)
            chords.push_back(WallChordFrom({ 10.f, 5.f }, 0.f, bearing, std::nullopt, std::nullopt, &room, 60.f));
        std::optional<std::size_t> pick = PickChord(chords, 15.f);
        CHECK(pick && *pick == 0);                  // the first long enough
        pick = PickChord(chords, 30.f);
        CHECK(pick && *pick == 1);                  // the first long enough is the second
        pick = PickChord(chords, 100.f);
        CHECK(pick && *pick == 1);                  // none: the longest
        chords[1].valid = false;
        pick = PickChord(chords, 100.f);
        CHECK(pick && *pick == 0);
        chords[0].valid = false;
        CHECK(!PickChord(chords, 0.f));
        CHECK(!PickChord({}, 0.f));
    }

    void TestChordsMeet()
    {
        Arena const room = Room();
        WallChord const ew = WallChordFrom({ 10.f, 5.f }, 0.f, 0.f, std::nullopt, std::nullopt, &room, 60.f);
        WallChord const ns = WallChordFrom({ 20.f, 10.f }, 0.f, kPi / 2.f, std::nullopt, std::nullopt, &room, 60.f);
        std::optional<Vec2> m = ChordsMeet(ew, ns);
        CHECK(m && Near(m->x, 20.f) && Near(m->y, 5.f));
        // parallel chords never meet
        WallChord const ew2 = WallChordFrom({ 10.f, 15.f }, 0.f, 0.f, std::nullopt, std::nullopt, &room, 60.f);
        CHECK(!ChordsMeet(ew, ew2));
        // segments that would cross only past an end
        CHECK(!SegmentsMeet({ 0.f, 0.f }, { 4.f, 0.f }, { 5.f, -1.f }, { 5.f, 1.f }));
        CHECK(SegmentsMeet({ 0.f, 0.f }, { 4.f, 4.f }, { 0.f, 4.f }, { 4.f, 0.f }).has_value());
        WallChord invalid;
        CHECK(!ChordsMeet(ew, invalid));
    }

    // ---- Maraudon KT-MAR (F28) ----

    // The hedge: the chord through the boss along the Lash's bearing gives both walls; the hedge is 6 yd out to the
    // front wall, at most 39 yd.
    void TestWallSegment()
    {
        // A long hall x 0..100, y 0..20: the boss at (20, 10) lashing east: front wall 80 yd, back wall 20 yd.
        Arena const hall(ArenaRegion::Polygon({ { 0.f, 0.f }, { 100.f, 0.f }, { 100.f, 20.f }, { 0.f, 20.f } }, -5.f,
            5.f));
        WallChord const east = WallChordFrom({ 20.f, 10.f }, 0.f, 0.f, std::nullopt, std::nullopt, &hall, 120.f);
        WallSegment full = SegmentOnChord(east, 6.f, 39.f);
        CHECK(full.valid && Near(full.lo, 6.f) && Near(full.hi, 45.f) && Near(full.Length(), 39.f));
        CHECK(Near(full.A().x, 26.f) && Near(full.B().x, 65.f) && Near(full.Mid().x, 45.5f));
        CHECK(Near(full.minT, -20.f) && Near(full.maxT, 80.f) && !full.LoAtWall() && !full.HiAtWall());
        // toward the near wall (north, 10 yd): 6 yd to 10 yd, 4 yd long
        WallChord const north = WallChordFrom({ 20.f, 10.f }, 0.f, kPi / 2.f, std::nullopt, std::nullopt, &hall, 120.f);
        WallSegment shortOne = SegmentOnChord(north, 6.f, 39.f);
        CHECK(shortOne.valid && Near(shortOne.Length(), 4.f) && shortOne.HiAtWall());
        CHECK(!SegmentOnChord(north, 6.f, 39.f, 10.f).valid);       // minLengthYd 10: refused
        // a mesh hit at 5 yd (nearer than the 6 yd start): no hedge
        WallChord const blocked = WallChordFrom({ 20.f, 10.f }, 0.f, 0.f, 5.f, std::nullopt, &hall, 120.f);
        CHECK(!SegmentOnChord(blocked, 6.f, 39.f).valid);
        // cut at another hedge (others), less the gap
        WallChord const across = WallChordFrom({ 40.f, 2.f }, 0.f, kPi / 2.f, std::nullopt, std::nullopt, &hall,
            120.f);
        WallSegment const crossing = SegmentOnChord(across, 0.f, 39.f);   // x = 40, y 2..20
        WallSegment cut = SegmentOnChord(east, 6.f, 39.f, 0.f, { crossing }, 1.f);
        CHECK(cut.valid && Near(cut.hi, 19.f));                          // the crossing at t 20, less 1 yd
        CHECK(Near(FirstCrossingAlong(full, full.lo, full.hi, { crossing }).value_or(-1.f), 20.f));
        CHECK(Near(FirstCrossingAlong(full, full.hi, full.lo, { crossing }).value_or(-1.f), 20.f));
        CHECK(!FirstCrossingAlong(full, 25.f, 45.f, { crossing }));
    }

    void TestSegmentGrowth()
    {
        Arena const hall(ArenaRegion::Polygon({ { 0.f, 0.f }, { 100.f, 0.f }, { 100.f, 20.f }, { 0.f, 20.f } }, -5.f,
            5.f));
        WallChord const east = WallChordFrom({ 20.f, 10.f }, 0.f, 0.f, std::nullopt, std::nullopt, &hall, 120.f);
        WallSegment hedge = SegmentOnChord(east, 6.f, 39.f);
        // 5 yd per end per step
        SegmentGrowth g = GrowSegment(hedge, 5.f, {});
        CHECK(Near(g.loGrewYd, 5.f) && Near(g.hiGrewYd, 5.f) && Near(hedge.lo, 1.f) && Near(hedge.hi, 50.f));
        CHECK(!g.loBlocked && !g.hiBlocked);
        // the near end passes the boss's spot (it is a line through him) and stops at the back wall
        for (int i = 0; i < 10; ++i)
            g = GrowSegment(hedge, 5.f, {});
        CHECK(Near(hedge.lo, -20.f) && Near(hedge.hi, 80.f) && g.Stopped() && hedge.LoAtWall() && hedge.HiAtWall());
        g = GrowSegment(hedge, 5.f, {});
        CHECK(Near(g.Grew(), 0.f) && g.Stopped());

        // B12, a heroic garden over N cycles: a cross hedge at x 60 stops the east end; cutting it lets it grow on.
        WallSegment lashA = SegmentOnChord(east, 6.f, 39.f);              // x 26..65
        WallChord const across = WallChordFrom({ 70.f, 2.f }, 0.f, kPi / 2.f, std::nullopt, std::nullopt, &hall,
            120.f);
        WallSegment lashB = SegmentOnChord(across, 0.f, 39.f);            // x = 70, y 2..20
        std::vector<WallSegment> garden{ lashB };
        for (int cycle = 0; cycle < 6; ++cycle)
        {
            GrowSegment(lashA, 5.f, garden);
            CHECK(lashA.hi <= 50.f + 0.01f);                             // never past the cross hedge at t 50
        }
        CHECK(Near(lashA.hi, 50.f) && Near(lashA.lo, -20.f));
        g = GrowSegment(lashA, 5.f, garden);
        CHECK(g.hiBlocked && g.loBlocked && Near(g.Grew(), 0.f));
        // with a gap the end holds 1 yd short, and stays there
        WallSegment gapped = SegmentOnChord(east, 6.f, 39.f);
        for (int cycle = 0; cycle < 4; ++cycle)
            GrowSegment(gapped, 5.f, garden, 1.f);
        CHECK(Near(gapped.hi, 49.f));
        // the cross hedge is cut (its root died): the end grows again, to the wall
        garden.clear();
        for (int cycle = 0; cycle < 8; ++cycle)
            GrowSegment(lashA, 5.f, garden);
        CHECK(Near(lashA.hi, 80.f) && lashA.HiAtWall());
        // an invalid segment never grows
        WallSegment none;
        g = GrowSegment(none, 5.f, {});
        CHECK(g.Stopped() && Near(g.Grew(), 0.f));
    }

    void TestEngineSource()
    {
        std::string const cpp = ReadFile(KitDir() / "DungeonKitRoamers.cpp");
        std::string const h = ReadFile(KitDir() / "DungeonKitRoamers.h");
        CHECK(!cpp.empty() && !h.empty());
        // the circle is canceled on Remove, Stop, a gone unit and a replaced glow
        CHECK(cpp.find("void Roamers::CancelCircle") != std::string::npos);
        CHECK(cpp.find("Mechanic::Cancel(owner, u.circle);") != std::string::npos);
        // W15: DespawnAll takes the guids before Stop empties the set
        std::size_t const despawn = cpp.find("void Roamers::DespawnAll");
        CHECK(despawn != std::string::npos
            && cpp.find("Guids();", despawn) < cpp.find("Stop(owner);", despawn));
        // the callbacks run after the sweep (they may add or remove units)
        CHECK(cpp.find("The callbacks run after the sweep") != std::string::npos);
        // the wall ray starts its raycast at the point itself, not at the reference object
        CHECK(cpp.find("CheckCollisionAndGetValidCoords(ref, from.x, from.y, z,") != std::string::npos);
        // lambdas keep guids only: no Unit* or Creature* captured by name in the header's member callbacks
        CHECK(h.find("Lambdas kept by these helpers capture guids only") != std::string::npos);
        // not included by DungeonKit.h (opt-in for old users)
        CHECK(ReadFile(KitDir() / "DungeonKit.h").find("DungeonKitRoamers.h") == std::string::npos);
        // KT-MAR (F28): the segment's walls are the wall ray's, long enough for the whole hedge
        CHECK(cpp.find("ray.maxYd = std::max(ray.maxYd, spec.startYd + spec.lengthYd);") != std::string::npos);
        CHECK(cpp.find("WallChord const chord = WallRay(ref, origin, bearing, ray);") != std::string::npos);
    }
}

int main()
{
    TestStagger();
    TestGlowClock();
    TestStaggerAcrossClocks();
    TestArenaBoxAndCandidates();
    TestPickRoamLeg();
    TestPingPongAndPhase();
    TestWallReach();
    TestWallChord();
    TestBearingsAndPick();
    TestChordsMeet();
    TestWallSegment();
    TestSegmentGrowth();
    TestEngineSource();
    return Report("kit_roamers_test");
}
