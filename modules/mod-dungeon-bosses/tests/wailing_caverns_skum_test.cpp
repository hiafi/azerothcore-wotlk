// Wailing Caverns D5, Skum: the pure rules of SkumLogic.h (the slice and tags, the Static meters by difficulty, the
// drain, the Stampede lane clipped at the wall, the chains, Charged, the floor cells and their uniform pick, the Live
// Floor's quarters) and rule 76 (sections apart) on the boss file's source. Host compilers only; tests/run.sh lists it
// (a shared-file request of WP-D5).

#include "SkumLogic.h"
#include "check.h"
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>

using namespace WailingSkum;
using DungeonKit::Vec2;
namespace SM = DungeonKit::StaticMeter;

namespace
{
    std::string ReadSource(char const* relative)
    {
        std::string const here = __FILE__;
        std::string const dir = here.substr(0, here.find_last_of('/'));
        std::ifstream in(dir + "/" + relative);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 219670 && kSpellSlice.last == 219709);
        CHECK(SPELL_STATIC == 219670);
        CHECK(SPELL_LIVE_FLOOR_BURN == SPELL_STATIC + kSpellCount - 1);
        CHECK(kSpellCount <= kSpellSlice.Size());
        CHECK(NPC_SKUM_STALKER >= 301780 && NPC_SPARK_DISC <= 301784);
        CHECK(GO_STALAGMITE >= 301551 && GO_FALLING_STALACTITE <= 301553);
        std::set<std::uint32_t> tags;
        std::set<std::string> names;
        for (DrillTag const& t : kDrillTags)
        {
            CHECK(t.tag >= 690 && t.tag <= 699);    // HANDOFF s3.9 drill row 6
            tags.insert(t.tag);
            names.insert(t.drillName);
        }
        CHECK(tags.size() == kDrillTags.size());
        CHECK(names.size() == kDrillTags.size());
    }

    // Rule 81: the normal hits keep the teaching ladder (20% at 1 s, 30% at 1.5 s, 40% at 2 s, 50% at 3 s).
    float LadderCap(std::uint32_t warnMs)
    {
        if (warnMs >= 3000)
            return 50.f;
        if (warnMs >= 2000)
            return 40.f;
        if (warnMs >= 1500)
            return 30.f;
        return 20.f;
    }

    void TestTeachingTier()
    {
        CHECK(Tune::kPoolPct.normal <= LadderCap(Tune::kPoolWarnMs));
        CHECK(Tune::kStampedePct.normal <= LadderCap(Tune::kPawMs));
        CHECK(Tune::kBoltPct.normal <= LadderCap(Tune::kBoltCastMs));
        // the spec's value order on heroic: every number at least normal's
        CHECK(Tune::kPoolPct.heroic >= Tune::kPoolPct.normal);
        CHECK(Tune::kPoolTickPct.heroic >= Tune::kPoolTickPct.normal);
        CHECK(Tune::kStampedePct.heroic >= Tune::kStampedePct.normal);
        CHECK(Tune::kStampedeEveryMs.heroic <= Tune::kStampedeEveryMs.normal);
        CHECK(Tune::kBoltPct.heroic >= Tune::kBoltPct.normal);
        CHECK(Tune::kDischargePct.heroic >= Tune::kDischargePct.normal);
        CHECK(Tune::kDischargeBoltPct.heroic >= Tune::kDischargeBoltPct.normal);
        CHECK(Tune::kSkumDischargePct.heroic >= Tune::kSkumDischargePct.normal);
        // "Both stampede passes are 80%; no single failure kills."
        CHECK(2.f * Tune::kStampedePct.normal < 100.f);
    }

    void TestStaticMeter()
    {
        SM::Rules const normal = StaticRules(false);
        SM::Rules const heroic = StaticRules(true);
        CHECK(Near(normal.drainPerSec, 2.f) && Near(heroic.drainPerSec, 0.f));
        CHECK(Near(normal.dischargeAt, 20.f) && Near(heroic.dischargeAt, 20.f));

        // A sidestep of 5 yd is 5 Static; 5 s still drains 10 on normal, none on heroic.
        SM::Charge n;
        SM::Charge h;
        n.Step({ 0.f, 0.f }, 250, normal);
        h.Step({ 0.f, 0.f }, 250, heroic);
        n.Step({ 5.f, 0.f }, 250, normal);
        h.Step({ 5.f, 0.f }, 250, heroic);
        CHECK(n.Shown() == 5 && h.Shown() == 5);
        for (int i = 0; i < 20; ++i)
        {
            n.Step({ 5.f, 0.f }, 250, normal);
            h.Step({ 5.f, 0.f }, 250, heroic);
        }
        CHECK(n.Shown() == 0);
        CHECK(h.Shown() == 5);

        // A 20 yd run is a discharge (in 2 yd steps).
        SM::Charge run;
        run.Step({ 0.f, 0.f }, 250, normal);
        bool fired = false;
        for (int i = 1; i <= 10 && !fired; ++i)
            fired = run.Step({ 2.f * float(i), 0.f }, 250, normal);
        CHECK(fired);
        CHECK(run.Shown() == 0);

        // A teleport adds nothing.
        SM::Charge jump;
        jump.Step({ 0.f, 0.f }, 250, normal);
        CHECK(!jump.Step({ 30.f, 0.f }, 250, normal));
        CHECK(jump.Shown() == 0);

        // The stalagmite drain: 5 a second, from a capacity of 60.
        float const take = SM::DrainSpotTake(Tune::kStalagmiteHolds, 10.f, Tune::kDrainPerSec, Tune::kStaticSampleMs);
        CHECK(Near(take, 1.25f));
        CHECK(Near(SM::DrainSpotTake(0.5f, 10.f, Tune::kDrainPerSec, 250), 0.5f));
        CHECK(Near(SM::DrainSpotTake(60.f, 0.3f, Tune::kDrainPerSec, 250), 0.3f));

        // The drain trip's hysteresis and the bots' move cost.
        CHECK(Tune::kTripStartAbove == 12 && Tune::kMoveCostAbove == 12);
        // R-C8 B: normal keeps the move cost, heroic has none.
        CHECK(Tune::kMoveCostOn(false) && !Tune::kMoveCostOn(true));
        CHECK(!TripStarts(12) && TripStarts(13));
        // R-C3 C (heroic): above 4; R-C3 D: reach 20 - Static - 2.
        CHECK(Tune::kTripStartAboveHeroic == 4 && !TripStarts(4, true) && TripStarts(5, true));
        CHECK(Near(TripReachYd(5), 13.f) && TripReachYd(18) <= 0.f);
        CHECK(TripEnds(2) && !TripEnds(3));

        // His own discharge: capped on normal (15 s), uncapped on heroic.
        CHECK(SkumDischargeAllowed(false, 1000, 0, false));
        CHECK(!SkumDischargeAllowed(false, 14000, 0, true));
        CHECK(SkumDischargeAllowed(false, 15000, 0, true));
        CHECK(SkumDischargeAllowed(true, 100, 50, true));
    }

    void TestCharged()
    {
        CHECK(Near(ChargedMultiplier(0), 1.f));
        CHECK(Near(ChargedMultiplier(4), 1.2f));     // R-C6 A: +5% a stack
        CHECK(ChargedPeriod(12000, 0) == 12000);
        CHECK(ChargedPeriod(12000, 3) >= 10000);
        CHECK(ChargedPeriod(12000, 4) < 10000);     // S: "at 4 stacks it drops under 10 sec"
        CHECK(ChargedPeriod(12000, 60) == Tune::kChargedPeriodFloorMs);
        CHECK(ChargedPeriodFloored(12000, 60));
        CHECK(!ChargedPeriodFloored(12000, 2));
        CHECK(ChargedPeriod(2000, 10) == 2000);     // a period under the floor is never raised
        for (std::uint32_t s = 0; s < 300; ++s)
            CHECK(ChargedPeriod(30000, s) <= ChargedPeriod(30000, s == 0 ? 0 : s - 1));
        CHECK(StampedePeriod(false, 80.f, 0) == 20000);
        CHECK(StampedePeriod(true, 80.f, 0) == 20000);     // R-C9 B (was 15 s)
        CHECK(StampedePeriod(false, 20.f, 0) == 10000);
        CHECK(StampedePeriod(true, 20.f, 0) == 10000);
        CHECK(StampedePeriod(true, 80.f, 2) < 20000);
        // R-1-S m3: under 25% the due Stampede is pulled in to one Cornered period at once; a nearer one stands
        CHECK(CorneredDue(41000, 21000, 10000) == 31000);
        CHECK(CorneredDue(25000, 21000, 10000) == 25000);
        CHECK(CorneredDue(31000, 21000, 10000) == 31000);
    }

    // U6 B (2026-12-09): heroic walls drop two stalagmites per impact.
    void TestStalactitesPerImpact()
    {
        CHECK(Tune::kStalactitesPerImpact == 2);
        CHECK(Tune::kStalactitesPerImpact * 2 < Tune::kStalagmiteCeiling);
        std::string const cpp = ReadSource("../src/WailingCaverns/boss_skum_rework.cpp");
        CHECK(cpp.find("for (uint32 n = 0; n < Tune::kStalactitesPerImpact; ++n)\n"
            "                DropStalactite(\"wall\");") != std::string::npos);
    }

    // R-1-S M2, m3, m6 and n2 on the source: the park never follows the run; Cornered checked every tick before the
    // Stampede; the no-lane line once a cycle; the spell hooks chain to BossAI.
    void TestSourceFixes()
    {
        std::string const cpp = ReadSource("../src/WailingCaverns/boss_skum_rework.cpp");
        CHECK(cpp.find("Vec2 const skum = _run.phase != RunPhase::None ? _run.lane.from : DungeonKit::PlaneOf(me);")
            != std::string::npos);
        std::size_t const update = cpp.find("void UpdateAI(uint32 diff) override");
        CHECK(update != std::string::npos);
        CHECK(cpp.find("CheckCornered();", update) < cpp.find("StampedeMayStart(FloorActive())", update));
        CHECK(cpp.find("_cornered = false;") != std::string::npos);
        CHECK(cpp.find("if (!_noLaneLogged)") < cpp.find("Log(\"stampede-no-lane\""));
        CHECK(cpp.find("_noLaneLogged = false;") != std::string::npos);
        CHECK(cpp.find("BossAI::OnSpellCast(spell);") != std::string::npos);
        CHECK(cpp.find("BossAI::OnSpellFailed(spell);") != std::string::npos);
    }

    void TestRoomAndLanes()
    {
        Vec2 const spawn = WailingCavernsRework::kSkumSpawn.XY();
        CHECK(DungeonKit::PointInPolygon(std::span<Vec2 const>(RoomPolygon()), spawn));
        CHECK(DungeonKit::PointInPolygon(std::span<Vec2 const>(RoomPolygon()), kRoomCenter));
        CHECK(OnRoomFloor(spawn, WailingCavernsRework::kSkumSpawn.z));
        CHECK(!OnRoomFloor(spawn, -80.f));          // the z band (rule 5, RB-80)

        // s7 #19 A: from his spawn, every lane is clipped at the wall, never past the polygon; R-C9 A: at most 15 yd.
        float shortest = 1e9f;
        float longest = 0.f;
        for (int deg = 0; deg < 360; deg += 10)
        {
            float const o = float(deg) * DungeonKit::kPi / 180.f;
            std::optional<Lane> const lane = PlanLane(spawn, DungeonKit::Advance(spawn, o, 5.f), 0.f);
            CHECK(lane.has_value());
            if (!lane)
                continue;
            shortest = std::min(shortest, lane->length);
            longest = std::max(longest, lane->length);
            CHECK(lane->length <= Tune::kLaneMaxYd + 0.001f);
            CHECK(DungeonKit::PointInPolygon(std::span<Vec2 const>(RoomPolygon()), lane->end));
            // short of the cap the lane ends at the wall's inset; at the cap the wall lies farther ahead
            std::optional<float> const wall = DungeonKit::RayToPolygonEdge(std::span<Vec2 const>(RoomPolygon()),
                spawn, lane->bearing);
            CHECK(wall.has_value());
            if (wall && *wall - Tune::kLaneWallInsetYd < Tune::kLaneMaxYd)
                CHECK(EdgeDistance(lane->end) <= Tune::kLaneWallInsetYd + 0.05f);
            else
                CHECK(Near(lane->length, Tune::kLaneMaxYd));
            CHECK(Near(DungeonKit::Distance(lane->from, lane->end), lane->length, 0.05f));
        }
        // NM misfit 3: 12.5-27 yd to the wall from the spawn (the hull, less the 2 yd inset: about 9 to 30); the
        // longest now stop at the 15 yd cap (R-C9 A).
        CHECK(shortest >= 8.f && shortest <= Tune::kLaneMaxYd);
        CHECK(Near(longest, Tune::kLaneMaxYd));
        CHECK(Near(Tune::kLaneMaxYd, 15.f) && Tune::kStampedeEveryMs.heroic == 20000);
        CHECK(Tune::kFloorEveryMs == 40000);       // R-C10 A

        // A target on his own spot runs along his facing; off the polygon: no lane.
        std::optional<Lane> const own = PlanLane(spawn, spawn, 1.f);
        CHECK(own && Near(own->bearing, 1.f));
        CHECK(!PlanLane({ -200.f, -200.f }, { -201.f, -200.f }, 0.f));

        // The engine's vmap clip shortens a lane, never lengthens it.
        Lane const lane = *PlanLane(spawn, kRoomCenter, 0.f);
        Lane const clipped = ClipLane(lane, lane.length - 3.f);
        CHECK(Near(clipped.length, lane.length - 3.f));
        CHECK(Near(ClipLane(lane, lane.length + 5.f).length, lane.length));

        // Along and off the lane; a stalagmite breaks when his body reaches it inside the 8 yd.
        Vec2 const mid = DungeonKit::Advance(lane.from, lane.bearing, lane.length / 2.f);
        Vec2 const side = DungeonKit::Advance(mid, lane.bearing + DungeonKit::kPi / 2.f, 3.f);
        Vec2 const out = DungeonKit::Advance(mid, lane.bearing + DungeonKit::kPi / 2.f, 5.f);
        CHECK(Near(AlongLane(lane, mid), lane.length / 2.f, 0.05f));
        CHECK(Near(OffLane(lane, side), 3.f, 0.05f));
        CHECK(BreaksStalagmite(lane, side, lane.length / 2.f));
        CHECK(!BreaksStalagmite(lane, out, lane.length / 2.f));
        CHECK(!BreaksStalagmite(lane, side, lane.length / 2.f - Tune::kBreakAlongYd - 1.f));
        // DIAG-SKUM CLEAR6 bug 1: the park's stalagmite beside his start (ahead, behind or to the side, within 5 yd)
        // survives both passes; one just past 5 yd ahead still breaks when his body reaches it.
        for (float a : { 0.f, DungeonKit::kPi, DungeonKit::kPi / 2.f, 0.6f })
        {
            Vec2 const beside = DungeonKit::Advance(lane.from, lane.bearing + a, Tune::kBreakSkipStartYd - 0.5f);
            for (float body = 0.f; body <= lane.length; body += 0.5f)
                CHECK(!BreaksStalagmite(lane, beside, body));
        }
        Vec2 const ahead = DungeonKit::Advance(lane.from, lane.bearing, Tune::kBreakSkipStartYd + 0.5f);
        CHECK(BreaksStalagmite(lane, ahead, 0.f));

        CHECK(RunMs(18.f) == 1000);
        CHECK(RunMs(0.f) == 0);
    }

    void TestChains()
    {
        std::vector<ChainNode> nodes{ { 1, { 0.f, 0.f } }, { 2, { 5.f, 0.f } }, { 3, { 10.f, 0.f } },
            { 4, { 15.f, 0.f } }, { 5, { 40.f, 0.f } } };
        std::vector<std::size_t> normal = ChainOrder(nodes, 0, Tune::kBoltJumpYd, Tune::kBoltMaxJumps.normal);
        CHECK(normal.size() == 3);      // the target and 2 jumps
        std::vector<std::size_t> heroic = ChainOrder(nodes, 0, Tune::kBoltJumpYd, Tune::kBoltMaxJumps.heroic);
        CHECK(heroic.size() == 4);      // no limit, but 40 yd is out of reach
        CHECK(Near(ChainHitPct(0, 30.f, 1.25f), 30.f));
        CHECK(Near(ChainHitPct(2, 30.f, 1.25f), 46.875f));

        // A discharge: normal 15% on everyone within 8 yd of the carrier; heroic the chain 25, 31, 39, 49.
        std::vector<BoltHit> n = DischargeBolt(nodes, 1, false);
        CHECK(n.size() == 2);   // nodes 0 and 2 (5 yd); node 3 is 10 yd from the carrier
        for (BoltHit const& b : n)
            CHECK(Near(b.pct, 15.f) && b.node != 1);
        std::vector<ChainNode> huddle{ { 1, { 0.f, 0.f } }, { 2, { 3.f, 0.f } }, { 3, { 6.f, 0.f } },
            { 4, { 9.f, 0.f } }, { 5, { 12.f, 0.f } } };
        std::vector<BoltHit> h = DischargeBolt(huddle, 0, true);
        CHECK(h.size() == 4);
        if (h.size() == 4)
        {
            CHECK(Near(h[0].pct, 25.f) && Near(h[1].pct, 31.25f) && Near(h[2].pct, 39.0625f));
            CHECK(Near(h[3].pct, 48.828f, 0.01f));
        }
        CHECK(DischargeBolt(huddle, 9, true).empty());
    }

    void TestFloorCellsAndPicks()
    {
        std::vector<Vec2> const all = FloorCells(0.f);
        std::vector<Vec2> const four = FloorCells(Tune::kStalactiteYd);
        // NM: 1,289 sq yd of floor in a 99% hull
        CHECK(all.size() >= 1150 && all.size() <= 1400);
        CHECK(!four.empty() && four.size() < all.size());
        for (Vec2 const& c : four)
            CHECK(EdgeDistance(c) >= Tune::kStalactiteYd);

        // RB-103: the pick is uniform over the passing cells (every index of the passing list lands on its own cell).
        auto ok = [](Vec2 c) { return c.x > -285.f; };
        std::size_t passing = 0;
        for (Vec2 const& c : four)
            if (ok(c))
                ++passing;
        std::map<std::pair<float, float>, int> seen;
        for (std::size_t i = 0; i < passing; ++i)
        {
            std::optional<Vec2> const p = PickCell(four, ok, [i](std::size_t) { return i; });
            CHECK(p && ok(*p));
            if (p)
                ++seen[{ p->x, p->y }];
        }
        CHECK(seen.size() == passing);
        CHECK(!PickCell(four, [](Vec2) { return false; }, [](std::size_t) { return std::size_t(0); }));

        // Three pull stalagmites always fit (10 yd apart, 8 yd from his spawn).
        std::vector<Vec2> placed;
        Vec2 const spawn = WailingCavernsRework::kSkumSpawn.XY();
        std::vector<Vec2> const three = FloorCells(Tune::kDrainYd);
        for (std::uint32_t n = 0; n < Tune::kStalagmitesAtPull; ++n)
        {
            std::optional<Vec2> const p = PickCell(three, [&](Vec2 c)
            {
                return DungeonKit::Distance(c, spawn) >= Tune::kPullFromSkumYd
                    && ApartFromAll(c, placed, Tune::kPullApartYd);
            }, [](std::size_t k) { return k / 2; });
            CHECK(p.has_value());
            if (p)
                placed.push_back(*p);
        }
        CHECK(placed.size() == Tune::kStalagmitesAtPull);
        CHECK(NearestWithin(placed, placed.front(), 0.5f) == std::optional<std::size_t>(0));
        CHECK(!NearestWithin(placed, { 0.f, 0.f }, 3.f));
    }

    void TestQuarters()
    {
        for (std::uint32_t q = 0; q < kQuarters; ++q)
            CHECK(QuarterOf(DungeonKit::Advance(kRoomCenter, QuarterBearing(q), 6.f)) == q);
        std::array<int, kQuarters> cells{};
        for (Vec2 const& c : FloorCells(0.f))
            ++cells[QuarterOf(c)];
        // NM: the axis-aligned quarters are 207 to 418 sq yd
        for (int n : cells)
            CHECK(n >= 150 && n <= 470);
        for (std::uint32_t last = 0; last < kQuarters; ++last)
        {
            std::set<std::uint32_t> next;
            for (std::size_t i = 0; i < 3; ++i)
                next.insert(NextSafeQuarter(last, [i](std::size_t) { return i; }));
            CHECK(next.size() == 3);
            CHECK(next.count(last) == 0);
        }
        float far = 0.f;
        for (Vec2 const& v : RoomPolygon())
            far = std::max(far, DungeonKit::Distance(kRoomCenter, v));
        CHECK(FloorConeLength() > far);
        CHECK(!StampedeMayStart(true) && StampedeMayStart(false));
        CHECK(!FloorMayStart(true) && FloorMayStart(false));
    }

    // CLEAR1-DIAG-SKUM (CP-11, CP-21, CP-24): a drain trip takes the nearest clean stalagmite (none clean: no Stack);
    // the tank parks him with ParkTogether; the park is re-registered only when its spot moves.
    void TestTripCovers()
    {
        Vec2 const bot = DungeonKit::Advance(kRoomCenter, QuarterBearing(0), 4.f);
        Vec2 const nearLit = DungeonKit::Advance(kRoomCenter, QuarterBearing(1), 6.f);    // nearer, quarter 1
        Vec2 const farSafe = DungeonKit::Advance(kRoomCenter, QuarterBearing(0), 12.f);   // quarter 0
        std::vector<Vec2> const spots{ nearLit, farSafe };
        CHECK(DungeonKit::Distance(bot, nearLit) < DungeonKit::Distance(bot, farSafe));

        TripCovers covers;
        CHECK(NearestClean(spots, bot, covers) == std::optional<std::size_t>(0));
        // the floor warns or burns with quarter 0 safe: the lit one is skipped (Klethul's run 5 trip)
        covers.safeQuarter = 0;
        CHECK(!TripSpotClean(nearLit, covers) && TripSpotClean(farSafe, covers));
        CHECK(NearestClean(spots, bot, covers) == std::optional<std::size_t>(1));
        covers.safeQuarter.reset();

        // a pool: its radius plus the drain's (4 + 3 yd)
        covers.pools = { DungeonKit::Advance(nearLit, 0.f, Tune::kPoolRadiusYd + Tune::kDrainYd - 0.1f) };
        CHECK(!TripSpotClean(nearLit, covers));
        covers.pools = { DungeonKit::Advance(nearLit, 0.f, Tune::kPoolRadiusYd + Tune::kDrainYd + 0.1f) };
        CHECK(TripSpotClean(nearLit, covers));
        covers.pools.clear();

        // a falling stalactite: its marker plus the drain (4 + 3 yd)
        covers.falling = { DungeonKit::Advance(nearLit, 1.f, Tune::kStalactiteYd + Tune::kDrainYd - 0.1f) };
        CHECK(!TripSpotClean(nearLit, covers));
        covers.falling = { DungeonKit::Advance(nearLit, 1.f, Tune::kStalactiteYd + Tune::kDrainYd + 0.1f) };
        CHECK(TripSpotClean(nearLit, covers));
        covers.falling.clear();

        // the Stampede's lane, widened by the drain's radius on every side
        Lane lane;
        lane.from = { 0.f, 0.f };
        lane.bearing = 0.f;
        lane.length = 20.f;
        lane.end = { 20.f, 0.f };
        covers.lane = lane;
        float const half = Tune::kLaneWidthYd / 2.f + Tune::kDrainYd;
        CHECK(!TripSpotClean({ 10.f, half - 0.1f }, covers));
        CHECK(TripSpotClean({ 10.f, half + 0.1f }, covers));
        CHECK(!TripSpotClean({ 22.9f, 0.f }, covers) && TripSpotClean({ 23.1f, 0.f }, covers));
        CHECK(!TripSpotClean({ -2.9f, 0.f }, covers) && TripSpotClean({ -3.1f, 0.f }, covers));
        CHECK(!NearestClean({ { 10.f, 0.f }, { 5.f, 2.f } }, { 0.f, 0.f }, covers));
        CHECK(!NearestClean({}, bot, TripCovers{}));
        // R-C3 D: a clean stalagmite beyond the reach is skipped; the nearer one in reach is taken.
        CHECK(NearestClean({ { 30.f, 0.f } }, { 0.f, 0.f }, TripCovers{}, 13.f) == std::nullopt);
        CHECK(NearestClean({ { 30.f, 0.f }, { 0.f, 12.f } }, { 0.f, 0.f }, TripCovers{}, 13.f)
            == std::optional<std::size_t>(1));

        std::string const cpp = ReadSource("../src/WailingCaverns/boss_skum_rework.cpp");
        CHECK(cpp.find("NearestClean(spots, at, covers, reach)") != std::string::npos);
        CHECK(cpp.find("NearestWithin(spots, DungeonKit::PlaneOf(player), 1000.f)") == std::string::npos);
        CHECK(cpp.find("ref.ParkTogether(me).NoTelegraph().Eligible(tankOnly)") != std::string::npos);
        // DIAG-SKUM CLEAR6 bug 4: the park holds unless gone (or ineligible) or another is 4 yd nearer.
        CHECK(Near(Tune::kParkSwitchGainYd, 4.f));
        CHECK(ParkSwitches(std::nullopt, 10.f));
        CHECK(!ParkSwitches(8.f, 8.f));
        CHECK(!ParkSwitches(8.f, 4.5f));
        CHECK(ParkSwitches(8.f, 4.f));
        CHECK(ParkSwitches(12.f, 3.f));
        CHECK(cpp.find("if (!ParkSwitches(currentD, bestD))") != std::string::npos);
        CHECK(cpp.find("ref.Park(me)") == std::string::npos);
        // CP-24: two resets left, CancelPark's and Cleanup's
        std::size_t resets = 0;
        for (std::size_t at = cpp.find("_parkAt.reset();"); at != std::string::npos;
            at = cpp.find("_parkAt.reset();", at + 1))
            ++resets;
        CHECK(resets == 2);
        CHECK(cpp.find("Log(\"trip-start\"") != std::string::npos);
        CHECK(cpp.find("Log(\"trip-end\"") != std::string::npos);
        CHECK(cpp.find("\"carrier={} static={} trip={} pct={:.1f}") != std::string::npos);
    }

    // Rule 76 (sections apart): the boss reads no other section's state (no instance data, no other slot), and rule
    // 29 (NoAssist every tick).
    void TestSectionsApart()
    {
        std::string const cpp = ReadSource("../src/WailingCaverns/boss_skum_rework.cpp");
        CHECK(!cpp.empty());
        CHECK(cpp.find("WailingCavernsRework::NoAssist(me);") != std::string::npos);
        CHECK(cpp.find("GetBossState(") == std::string::npos);
        CHECK(cpp.find("SlotState(") == std::string::npos);
        CHECK(cpp.find("instance->GetData") == std::string::npos);
        CHECK(cpp.find("DATA_AWAKENING") == std::string::npos);
        CHECK(cpp.find("DATA_FRAGMENT") == std::string::npos);
        CHECK(cpp.find("BOSS_PYTHAS") == std::string::npos);
        CHECK(cpp.find("BOSS_SERPENTIS") == std::string::npos);
        CHECK(cpp.find("BossAI(creature, BOSS_SKUM)") != std::string::npos);
        // the kick: Chained Bolt cast untriggered, the one interrupt entry
        CHECK(cpp.find("me->CastSpell(target, SPELL_CHAINED_BOLT, false)") != std::string::npos);
        CHECK(cpp.find("d.interrupts.emplace_back(0u, uint32(SPELL_CHAINED_BOLT)") != std::string::npos);
        CHECK(cpp.find("if (Tune::kMoveCostOn(_heroic))\n            d.moveCosts.emplace_back(uint32(SPELL_STATIC), "
            "Tune::kMoveCostAbove)") != std::string::npos);
        std::string const logic = ReadSource("../src/WailingCaverns/SkumLogic.h");
        CHECK(logic.find("#include \"Kit/") == std::string::npos);
        CHECK(logic.find("FangLordDream.h") == std::string::npos);  // Skum is not a dream fight
    }
}

int main()
{
    TestSliceAndTags();
    TestTeachingTier();
    TestStaticMeter();
    TestCharged();
    TestStalactitesPerImpact();
    TestSourceFixes();
    TestRoomAndLanes();
    TestChains();
    TestFloorCellsAndPicks();
    TestQuarters();
    TestTripCovers();
    TestSectionsApart();
    return Report("wailing_caverns_skum_test");
}
