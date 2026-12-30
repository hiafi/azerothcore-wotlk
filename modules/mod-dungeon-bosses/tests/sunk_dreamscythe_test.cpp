// Host tests for DreamscytheLogic.h and boss_dreamscythe_rework.cpp (D1, Dreamscythe): the spell slice, the tag block
// (G1-TAGS-READY's numbers) and the creature slice, the entry and the key, the health, the cycle (rule 20), the frames
// and the hall (NAVMESH 5.1), the throws on the floor, Turn Back's cluster table, the Gale's and the breath's advances,
// the line (never back, never past it), Driven Out's heal cap, No Way Back (rule 148, RB-121's ceiling), the heroic
// pool's spot, the bots' bounds, and the source rules (NoAssist before UpdateVictim, the registration, the bars, the
// summary line, the descriptor, no combat movement, the throws through ThrowFrom).
#include "../src/SunkenTemple/DreamscytheLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace Dreamscythe;
namespace R = SunkenTempleRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "SunkenTemple";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Has(std::string const& text, std::string const& what)
    {
        return text.find(what) != std::string::npos;
    }

    bool Near(float a, float b, float eps = 0.05f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 223600 && kSpellSlice.last == 223679);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(SPELL_ACID_BREATH == 223600 && SPELL_NO_WAY_BACK == 223615 && kSpellsUsed == 16);
        CHECK(kTagBlock.first == 1410 && kTagBlock.last == 1429);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        // G1-TAGS-READY's numbers (one tag per mechanic on both difficulties).
        CHECK(TAG_ACID_BATH == 1410 && TAG_ACID_BREATH == 1411 && TAG_ACID_LANE == 1412 && TAG_TURN_BACK == 1413);
        CHECK(TAG_TURN_BACK_ALONE == 1414 && TAG_GALE == 1415 && TAG_GALE_FAR == 1416 && TAG_ACID_POOL == 1417);
        CHECK(TAG_DRIVEN_OUT == 1418 && TAG_ADVANCE == 1419);
        CHECK(kCreatureSlice.first == 302125 && kCreatureSlice.last == 302129);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(NPC_DREAM_STALKER == 302125);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_DREAMSCYTHE && kSlot == 1);
        CHECK(kEntry == 5721);
        CHECK(std::string(kKey) == R::kKeyDreamscythe);
        CHECK(TEXT_TURN_BACK_YELL == 0 && TEXT_AGGRO == 1 && TEXT_DEATH == 6);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealth.normal == R::Health::kDreamscythe.normal);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    // Rule 20, rule 7: the spec's 30 s cycle; every warning past the floor; the beats in order.
    void TestCycle()
    {
        CHECK(BeatAtMs(0, Beat::BreathFirst) == 3000 && BeatAtMs(0, Beat::BreathSecond) == 10000);
        CHECK(BeatAtMs(0, Beat::TurnBack) == 15000 && BeatAtMs(0, Beat::TurnBack) + Tune::kTurnBackCastMs == 18000);
        CHECK(BeatAtMs(0, Beat::Gale) == 23000 && BeatAtMs(0, Beat::Gale) + Tune::kGaleChannelMs == 29000);
        CHECK(BeatAtMs(2, Beat::Gale) == 83000);        // the spec's third Gale "at 83 sec"
        CHECK(CycleOf(29999) == 0 && CycleOf(30000) == 1 && CycleOf(89999) == 2);
        CHECK(Tune::kBreathCastMs == 2000 && Tune::kTurnBackCastMs == 3000);
        CHECK(Tune::kGustCount == 4 && Tune::kGustGapMs == 1500);
        // The busy share of a cycle (bars and the channel): 13 of 30 s.
        CHECK(2 * Tune::kBreathCastMs + Tune::kTurnBackCastMs + Tune::kGaleChannelMs == 13000);
        for (std::size_t i = 1; i < kBeats.size(); ++i)
            CHECK(BeatOffsetMs(kBeats[i - 1]) < BeatOffsetMs(kBeats[i]));
    }

    // The frames (rule 158): the north line is 87 yd out, round the bend at 41 (NM 5.1); the south one 41 yd down
    // the bend toward the pair.
    void TestFrames()
    {
        Frame const n = NorthFrame();
        Frame const s = SouthFrame();
        CHECK(n.north && !s.north);
        CHECK(Near(n.bendS, 41.07f, 0.1f) && Near(n.lineS, 87.16f, 0.1f) && Near(s.lineS, 41.0f, 0.1f));
        CHECK(Near(n.bearing, DungeonKit::kTwoPi - 0.233f, 0.01f) && Near(s.bearing, 2.516f, 0.01f));  // [0, 2pi)
        CHECK(Near(n.castOut.x, R::kStairBTop.x));
        // GA-m3: a south pull's cast-out lands at R2's spot while the pair lives, at their spot once both are dead.
        CHECK(Near(s.castOut.x, R::kRingRehomes[1].x) && Near(s.castOut.y, R::kRingRehomes[1].y));
        CHECK(Near(SouthFrame(true).castOut.x, R::kPairSpot.x) && Near(SouthFrame(true).castOut.y, R::kPairSpot.y));
        CHECK(Near(FrameForPull(PointAt(n, -20.f), true).castOut.x, R::kPairSpot.x));
        CHECK(Near(FrameForPull(PointAt(n, -20.f), false).castOut.x, R::kRingRehomes[1].x));
        // Both cast-out spots lie past their line and on the hall (a cast-out player is off the runway).
        CHECK(PastLine(n, n.castOut.XY()) && PastLine(s, s.castOut.XY()) && PastLine(s, R::kPairSpot.XY()));
        CHECK(DungeonKit::Distance(s.castOut.XY(), R::kPairSpot.XY()) > 50.f);
        CHECK(Near(AlongS(n, R::kMistLine.XY()), n.lineS) && Near(Lateral(n, R::kMistLine.XY()), 0.f));
        Vec2 const p = PointAt(n, 10.f, 3.f);
        CHECK(Near(AlongS(n, p), 10.f) && Near(Lateral(n, p), 3.f));
        // Positive lateral is left of the door bearing: on the north frame, west (+y).
        CHECK(PointAt(n, 0.f, 3.f).y > R::kDreamscytheSpot.y);
        // The deep side read at the pull: the door side of the north frame is north; behind him is south.
        CHECK(FrameForPull(PointAt(n, 20.f)).north);
        CHECK(!FrameForPull(PointAt(n, -20.f)).north);
        CHECK(PastLine(n, PointAt(n, n.lineS + 1.f)) && !PastLine(n, PointAt(n, n.lineS - 1.f)));
        CHECK(n.bent && !s.bent);
        // Round the bend: s and lateral hold on both legs; the door bearing turns from one leg's to the other's.
        CHECK(Near(AlongS(n, PointAt(n, 60.f, 3.f)), 60.f, 0.01f) && Near(Lateral(n, PointAt(n, 60.f, 3.f)), 3.f));
        CHECK(DungeonKit::Distance(PointAt(n, n.bendS), R::kRunwayBend.XY()) < 0.01f);
        CHECK(DoorBearing(n, 10.f, 15.f) == n.bearing && DoorBearing(n, 50.f, 15.f) == n.bearing2);
        float const across = DoorBearing(n, n.bendS - 5.f, 10.f);
        CHECK(Near(across, DungeonKit::BearingTo(PointAt(n, n.bendS - 5.f), PointAt(n, n.bendS + 5.f))));
        CHECK(DoorBearing(s, 10.f, 15.f) == s.bearing);
        CHECK(!PastLine(s, PointAt(s, 40.5f)) && PastLine(s, PointAt(s, 41.5f)));
    }

    // The hall: his spot, both lines, stair B's top and the north runway's middle are on it.
    void TestHall()
    {
        CHECK(DungeonKit::PointInPolygon(Hall(), R::kDreamscytheSpot.XY()));
        CHECK(DungeonKit::PointInPolygon(Hall(), R::kMistLine.XY()));
        CHECK(DungeonKit::PointInPolygon(Hall(), kSouthLine.XY()));
        CHECK(DungeonKit::PointInPolygon(Hall(), R::kStairBTop.XY()));
        Frame const n = NorthFrame();
        for (float s = 0.f; s <= n.lineS; s += 5.f)
            CHECK(DungeonKit::PointInPolygon(Hall(), PointAt(n, s)));
        Frame const so = SouthFrame();
        for (float s = 0.f; s <= so.lineS; s += 5.f)
            CHECK(DungeonKit::PointInPolygon(Hall(), PointAt(so, s)));
        // NM 5.1: about 15.5 yd across at his spot, 12.5 at the line.
        CHECK(DungeonKit::PointInPolygon(Hall(), { -506.f, 14.f }));
        CHECK(DungeonKit::PointInPolygon(Hall(), { -506.f, 0.f }));
        CHECK(!DungeonKit::PointInPolygon(Hall(), { -506.f, -3.f }));
        CHECK(!DungeonKit::PointInPolygon(Hall(), { -466.f, 5.f }));
        // The west alcove beside him is floor (a throw there stops at its wall).
        CHECK(DungeonKit::PointInPolygon(Hall(), { -504.f, 25.f }));
    }

    // Throws stop short of the wall, never leave the floor, and a point off the hall is not thrown.
    void TestThrows()
    {
        Frame const n = NorthFrame();
        Vec2 const mid = PointAt(n, 10.f);
        CHECK(Near(ClampThrow(Hall(), mid, n.bearing, 15.f), 15.f));
        // Near stair B's end the hall stops the throw.
        Vec2 const far = { -412.f, 12.f };
        float const d = ClampThrow(Hall(), far, n.bearing, 40.f);
        CHECK(d > 0.f && d < 40.f);
        CHECK(DungeonKit::PointInPolygon(Hall(), DungeonKit::Advance(far, n.bearing, d)));
        CHECK(ClampThrow(Hall(), { -506.f, -8.f }, n.bearing, 10.f) == 0.f);     // off the hall
        CHECK(ClampThrow(Hall(), mid, n.bearing, 0.f) == 0.f);
        // No safe corner at the bend: a gust moves everyone standing 2 yd or more off the walls along the runway.
        for (float s = 5.f; s <= n.lineS - 2.f; s += 1.f)
            for (float lat = -5.f; lat <= 5.f; lat += 1.f)
            {
                Vec2 const at = PointAt(n, s, lat);
                bool clear = true;
                for (int i = 0; i < 16; ++i)
                    clear = clear && DungeonKit::PointInPolygon(Hall(),
                        DungeonKit::Advance(at, float(i) * DungeonKit::kTwoPi / 16.f, 2.f));
                if (!clear)
                    continue;
                float const bearing = DoorBearing(n, AlongS(n, at), Tune::kGustYd);
                CHECK(ClampThrow(Hall(), at, bearing, Tune::kGustYd) >= 3.f);
            }
        // A throw toward the door never lands behind the throw's start.
        Vec2 const landed = R::ThrowLanding(DungeonKit::Advance(mid, n.bearing + DungeonKit::kPi, 1.f), mid, 8.f,
            n.bearing);
        CHECK(Near(AlongS(n, landed), 18.f));
    }

    // GA-M1: past the line is out of his reach: no hit, no throw, no cast-out again; a throw from the runway that
    // lands past the line casts out. Stair B's top (a cast-out's landing, still inside the hall) is off the runway.
    void TestRunway()
    {
        Frame const n = NorthFrame();
        Frame const s = SouthFrame();
        CHECK(OnRunway(n, PointAt(n, 0.f)) && OnRunway(n, PointAt(n, n.lineS - 0.1f)));
        CHECK(OnRunway(n, PointAt(n, -20.f)));
        CHECK(!OnRunway(n, R::kStairBTop.XY()) && DungeonKit::PointInPolygon(Hall(), R::kStairBTop.XY()));
        CHECK(!OnRunway(s, s.castOut.XY()));
        CHECK(CastOutDue(n, PointAt(n, n.lineS - 3.f), PointAt(n, n.lineS + 2.f)));
        CHECK(!CastOutDue(n, PointAt(n, 38.f), PointAt(n, 43.f)));      // the old line, now the bend
        // The old loop: thrown again from stair B's top (1.5 yd to the wall) is never a second cast-out.
        Vec2 const top = R::kStairBTop.XY();
        CHECK(!CastOutDue(n, top, DungeonKit::Advance(top, n.bearing2, 1.5f)));
        // A group of four on the runway and one at stair B: the cluster counts read the runway only.
        std::vector<Vec2> const all{ PointAt(n, 5.f), PointAt(n, 5.f, 1.f), PointAt(n, 6.f), PointAt(n, 6.f, -1.f),
            top };
        std::vector<Vec2> runway;
        for (Vec2 const& p : all)
            if (OnRunway(n, p))
                runway.push_back(p);
        CHECK(runway.size() == 4);
        for (std::uint32_t c : ClusterCounts(runway))
            CHECK(c == 4);
    }

    // GA-m1: a walk that ended short of its point is sent again; one that arrived is done.
    void TestWalk()
    {
        Frame const n = NorthFrame();
        CHECK(StoppedShort(PointAt(n, 3.f), PointAt(n, 6.f)));
        CHECK(!StoppedShort(PointAt(n, 5.5f), PointAt(n, 6.f)));
        CHECK(Tune::kArriveYd < Tune::kBreathAdvanceYd && Tune::kWalkRelaunches >= 1);
    }

    // GA-m2: the west alcove behind him is bath on a north pull; the strip never reaches his spot or the runway.
    void TestAlcove()
    {
        Frame const n = NorthFrame();
        for (Vec2 const p : { Vec2{ -513.5f, 20.f }, Vec2{ -513.5f, 31.f }, Vec2{ -494.5f, 20.f },
            Vec2{ -494.5f, 31.f }, Vec2{ -504.f, 25.5f }, Vec2{ -517.f, 26.f } })
            CHECK(InAlcoveStrip(p));
        // Every hall vertex of the alcove and its mouth (x >= -518, y >= 19.5, behind him) is covered.
        for (Vec2 const& v : Hall())
            if (v.x >= -514.f && v.x <= -494.f && v.y >= 19.5f)
                CHECK(InAlcoveStrip(v));
        CHECK(!InAlcoveStrip(R::kDreamscytheSpot.XY()));
        for (float s = 0.f; s <= n.lineS; s += 2.f)
            for (float lat : { -7.f, 0.f, 7.f })
                CHECK(!InAlcoveStrip(PointAt(n, s, lat)));
        // The strip starts behind him on the north frame (the alcove is not on the runway's floor ahead).
        CHECK(AlongS(n, kAlcoveStripStart) < 0.f);
    }

    // Turn Back's shared table (spec): 5+ 15% / 2 yd, 4 20% / 4, 3 25% / 7, 2 35% / 11, alone 50% (heroic 75%) / 15.
    void TestTurnBack()
    {
        CHECK(TurnBackPct(1, false) == 50.f && TurnBackPct(1, true) == 75.f);
        CHECK(TurnBackPct(2, false) == 35.f && TurnBackPct(2, true) == 35.f);
        CHECK(TurnBackPct(3, false) == 25.f && TurnBackPct(4, false) == 20.f && TurnBackPct(5, false) == 15.f);
        CHECK(TurnBackPct(9, true) == 15.f);
        CHECK(TurnBackThrowYd(1) == 15.f && TurnBackThrowYd(2) == 11.f && TurnBackThrowYd(3) == 7.f);
        CHECK(TurnBackThrowYd(4) == 4.f && TurnBackThrowYd(5) == 2.f && TurnBackThrowYd(7) == 2.f);
        // Rule 153: heroic never below normal.
        for (std::uint32_t c = 1; c <= 6; ++c)
            CHECK(TurnBackPct(c, true) >= TurnBackPct(c, false));
        // Clusters counted before anyone moves, itself included.
        std::vector<Vec2> const group{ { 0.f, 0.f }, { 1.f, 0.f }, { 2.f, 0.f }, { 20.f, 0.f }, { 23.f, 0.f } };
        std::vector<std::uint32_t> const counts = ClusterCounts(group);
        CHECK(counts[0] == 3 && counts[1] == 3 && counts[2] == 3 && counts[3] == 2 && counts[4] == 2);
        std::vector<Vec2> const alone{ { 0.f, 0.f }, { 10.f, 0.f } };
        CHECK(ClusterCounts(alone)[0] == 1);
        // The ladder: a lane hit then Turn Back alone is 90% (spec "Chain"); one failure never passes 50%.
        CHECK(Tune::kBreathPct.normal + TurnBackPct(1, false) == 90.f);
        CHECK(Tune::kBreathPct.normal <= 50.f && TurnBackPct(1, false) <= 50.f);
    }

    // The advances: the breath 3 yd a hit, the Gale 2 yd a far player (10 at most), never back, never past the line.
    void TestAdvance()
    {
        CHECK(BreathAdvanceYd(0) == 0.f && BreathAdvanceYd(3) == 9.f);
        CHECK(GaleAdvanceYd(0) == 0.f && GaleAdvanceYd(2) == 4.f);
        CHECK(GaleAdvanceYd(5) == 10.f && GaleAdvanceYd(9) == 10.f);
        CHECK(AdvanceTo(0.f, 3.f, 41.f) == 3.f);
        CHECK(AdvanceTo(10.f, -5.f, 41.f) == 10.f);         // never back
        CHECK(AdvanceTo(39.f, 15.f, 41.f) == 41.f);         // he stops at the line
        CHECK(ReachStepYd(5.f, 20.f) == 12.f && ReachStepYd(5.f, 6.f) == 0.f && ReachStepYd(5.f, -10.f) == 0.f);
        // The spec's clean group: 4 yd of the 40; a ragged one: 31 (three together twice 14, two lagging twice 8,
        // three breath hits 9).
        CHECK(2.f * TurnBackThrowYd(3) + 2.f * GaleAdvanceYd(2) + BreathAdvanceYd(3) == 31.f);
        // The lost floor: none until he has stepped past the gap; then his spawn's back to 2 yd behind him.
        CHECK(LostStripLength(0.f) == 0.f && LostStripLength(0.5f) == 0.f && LostStripLength(10.f) == 10.f);
        // Round the bend: one strip up to it, a second past it; both cover the floor he left, none reaches him.
        Frame const n = NorthFrame();
        auto const inStrip = [](LostStrip const& strip, float width, Vec2 p)
        {
            float const ahead = Ahead(strip.start, strip.bearing, p);
            return ahead >= 0.f && ahead <= strip.length
                && std::abs(Leftward(strip.start, strip.bearing, p)) <= width / 2.f;
        };
        for (float s = 5.f; s <= n.lineS; s += 1.f)
        {
            std::array<LostStrip, 2> const strips = LostStrips(n, s);
            CHECK((strips[1].length > 0.f) == (s > n.bendS + Tune::kLostGapYd));
            for (LostStrip const& strip : strips)
                CHECK(!inStrip(strip, n.lostWidth, PointAt(n, s)));
            if (s < n.bendS || s > n.bendS + Tune::kLostGapYd)
                for (float back = 0.f; back <= s - Tune::kLostGapYd - 0.1f; back += 1.f)
                    for (float lat : { -7.f, 0.f, 7.f })
                    {
                        if (s < n.bendS && back > n.bendS - Tune::kLostBendGapYd)
                            continue;
                        Vec2 const p = PointAt(n, back, lat);
                        // The bend's inside corner ahead of the second strip's front is not lost yet.
                        if (s > n.bendS && AlongLastLeg(n, p) > s - Tune::kLostGapYd)
                            continue;
                        CHECK(inStrip(strips[0], n.lostWidth, p) || inStrip(strips[1], n.lostWidth, p));
                    }
        }
        CHECK(LostStrips(SouthFrame(), 30.f)[1].length == 0.f);
    }

    // Acid Breath: the tank's half; a middle tank gets the random half.
    void TestLane()
    {
        CHECK(LaneSide(3.f, -1) == 1 && LaneSide(-3.f, 1) == -1);
        CHECK(LaneSide(0.2f, 1) == 1 && LaneSide(0.2f, -1) == -1);
        CHECK(Tune::kLaneWidthYd == 7.f && Tune::kLaneLengthYd == 15.f && Tune::kLaneOffsetYd * 2.f == 7.f);
        CHECK(Tune::kBreathPct.heroic >= Tune::kBreathPct.normal);
        CHECK(Tune::kLanePct.heroic >= Tune::kLanePct.normal && Tune::kLaneMs.heroic >= Tune::kLaneMs.normal);
        CHECK(Tune::kBathPct.normal == 25.f && Tune::kBathPct.heroic == 50.f);
    }

    // Driven Out: 5 heals on normal (15%), heroic no design cap (the logged ceiling).
    void TestDrivenOut()
    {
        CHECK(DrivenOutHeals(0, false) && DrivenOutHeals(4, false) && !DrivenOutHeals(5, false));
        CHECK(DrivenOutHeals(5, true) && DrivenOutHeals(29, true) && !DrivenOutHeals(30, true));
        CHECK(Tune::kDrivenOutHeals.normal * Tune::kDrivenOutHealPct == 15.f);
    }

    // No Way Back (rule 148): x1.5 a cycle on heroic (the spec's 2, 3, 4.5 yd and 5, 7.5, 11 yd), 1 on normal; the
    // ceiling (RB-121) holds the factor.
    void TestNoWayBack()
    {
        CHECK(ThrowFactor(0, false) == 1.f && ThrowFactor(5, false) == 1.f);
        CHECK(Near(TurnBackThrowYd(5) * ThrowFactor(1, true), 3.f) && Near(TurnBackThrowYd(5) * ThrowFactor(2, true),
            4.5f));
        CHECK(Near(Tune::kGustYd * ThrowFactor(1, true), 7.5f) && Near(Tune::kGustYd * ThrowFactor(2, true), 11.25f));
        CHECK(Near(ThrowFactor(Tune::kNoWayBackCeilingSteps, true), ThrowFactor(Tune::kNoWayBackCeilingSteps + 4,
            true)));
        CHECK(!NoWayBackAtCeiling(Tune::kNoWayBackCeilingSteps - 1));
        CHECK(NoWayBackAtCeiling(Tune::kNoWayBackCeilingSteps));
        CHECK(Tune::kNoWayBackCeilingSteps * Tune::kCycleMs >= 240000u);      // past any kill (rule 20: ~90 s)
    }

    // The heroic pool: 10 yd behind the farthest along the runway, kept on the floor.
    void TestPool()
    {
        Frame const n = NorthFrame();
        Vec2 const farthest = PointAt(n, 20.f);
        Vec2 const spot = PoolSpot(n, Hall(), farthest);
        CHECK(Near(AlongS(n, spot), 30.f, 0.1f));
        Vec2 const atEnd = { -412.f, 12.f };
        Vec2 const kept = PoolSpot(n, Hall(), atEnd);
        CHECK(DungeonKit::PointInPolygon(Hall(), kept));
        CHECK(Tune::kPoolRadiusYd == 3.f && Tune::kPoolBehindYd == 10.f && Tune::kPoolPct == 25.f);
    }

    // The bots' bounds: the hall on his side of the line (rule 12).
    void TestBounds()
    {
        for (Frame const& f : { NorthFrame(), SouthFrame() })
        {
            std::vector<Vec2> const bounds = BoundsPolygon(f);
            CHECK(bounds.size() >= 3);
            for (Vec2 const& v : bounds)
                CHECK(AlongLastLeg(f, v) <= f.lineS - Tune::kBoundsLineMarginYd + 0.01f);
            CHECK(DungeonKit::PointInPolygon(std::span<Vec2 const>(bounds), f.origin));
            CHECK(DungeonKit::PointInPolygon(std::span<Vec2 const>(bounds), PointAt(f, f.lineS - 3.f)));
            CHECK(!DungeonKit::PointInPolygon(std::span<Vec2 const>(bounds), PointAt(f, f.lineS + 1.f)));
        }
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_dreamscythe_rework.cpp");
        CHECK(!text.empty());
        {
            std::size_t const update = text.find("void UpdateAI(",
                text.find("struct boss_dreamscythe_rework : public"));
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_dreamscythe_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "BossAI(creature, SLOT_DREAMSCYTHE)"));
        }
        CHECK(Has(text, "SunkenTempleTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_dreamscythe_rework()"));
        // He never chases; every bar through the latch; rule 156's summary on a kill and an evade; the descriptor;
        // the throws through P3's ThrowFrom on the hall; the registry shapes inside the bounds (rule 12).
        CHECK(Has(text, "me->SetCombatMovement(false);"));
        CHECK(Has(text, "_bars.Start(me, tank, kBreathBar)") && Has(text, "_bars.Start(me, tank, kTurnBackBar)"));
        CHECK(Has(text, "LogSummary(me, kKey, Acore::StringFormat(\"end=kill"));
        CHECK(Has(text, "LogSummary(me, kKey, Acore::StringFormat(\"end=evade"));
        CHECK(Has(text, "Mechanic::Describe(me,"));
        CHECK(Has(text, "ThrowFrom(player, from, d, Hall(), bearing)"));
        // GA-M1: the hits, throws, counts and the pool read the runway; GA-n1: a throw returns what landed.
        CHECK(Has(text, "std::vector<Player*> const players = RunwayPlayers();"));
        CHECK(Has(text, "for (Player* player : RunwayPlayers())"));
        CHECK(Has(text, "CastOutDue(_frame, at, landing)") && Has(text, "return r.distance;"));
        CHECK(Has(text, "FrameForPull(") && Has(text, "PairDone()"));
        CHECK(Has(text, "CoverAlcove();") && Has(text, "StoppedShort(DungeonKit::PlaneOf(me), target)"));
        CHECK(Has(text, ".Within(_bounds)"));
        CHECK(Has(text, "Mechanic::ZoneSet(me,"));
        CHECK(Has(text, ".Weakened()"));
        CHECK(Has(text, "SPELL_TURN_BACK_HIT") && Has(text, "DungeonKit::RefFlatOn(me, player, pct)"));
        // No stray "cancel" in what players read (LS N21): only the API's Cancel calls.
        CHECK(!Has(text, "\"cancel") && !Has(text, "cancel\""));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestCycle();
    TestFrames();
    TestRunway();
    TestWalk();
    TestAlcove();
    TestHall();
    TestThrows();
    TestTurnBack();
    TestAdvance();
    TestLane();
    TestDrivenOut();
    TestNoWayBack();
    TestPool();
    TestBounds();
    TestSource();
    return Report("sunk_dreamscythe_test");
}
