// Host tests for KamLogic.h (Stormwind Stockade D4, Kam Deepfury (1666)): the trails and the trail 2 bend, the 1 yd
// point-to-segment bomb rule, the spark speed per heroic round and its floor, the Singed convention and the heroic
// Singed schedule, the keg blast and burning floor sets, the bomb count, the shield's front half, the beat clocks, the
// park, the spell slice, the Slam against the bombs (R-1-B M-1, m-1, m-2: the rules, the two cadences, and the
// boss file's pins), the burning trail's strip against the stamp claim (CLEAR1 DIAG Q4), and the stamp's grace against
// a bomb relight (RF-CF m-5), and the fuse rope (PT1). Handoff section 5 `stockade_kam_test`.
#include "../src/Stockade/KamLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <span>
#include <sstream>
#include <string>

using namespace StockadeKam;
using DungeonKit::Distance;
using DungeonKit::Vec2;

namespace
{
    std::string ReadBossFile()
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Stockade"
            / "boss_kam_deepfury_rework.cpp");
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Near(float a, float b, float eps)
    {
        return std::fabs(a - b) <= eps;
    }

    // The room's floor box (NAVMESH 4: x 130.2 to 157.8, y -83.8 to -59.8) and the leash arena.
    bool InRoom(Vec2 p)
    {
        return p.x >= 130.2f && p.x <= 157.8f && p.y >= -83.8f && p.y <= -59.8f;
    }

    void TestSlice()
    {
        CHECK(kSpellSlice.first == 216750 && kSpellSlice.last == 216809);
        CHECK(SPELL_LIGHT_THE_TRAIL == 216750);
        CHECK(SPELL_FUSE_ROPE == 216769 && SPELL_FUSE_ROPE == 216750 + kSpellCount - 1);     // PT1
        CHECK(kSpellSlice.Contains(SPELL_LIGHT_THE_TRAIL + kSpellCount - 1));
        CHECK(!kSpellSlice.Contains(SPELL_DEFENSIVE_STANCE_STOCK));
        // The tags: the drill's four, Kam's own nine, all distinct.
        std::set<std::uint32_t> const tags{ TAG_SPARK, TAG_TRAIL, TAG_BOMB, TAG_LIT_SPARK, TAG_SPARK_SOAK,
            TAG_KEG_BLAST, TAG_STAMP, TAG_BURNING_FLOOR, TAG_BOMB_FIRE, TAG_MATCH_FLASH, TAG_SHIELD_FRONT, TAG_SLAM,
            TAG_PARK };
        CHECK(tags.size() == 13);
        CHECK(TAG_SPARK == 462 && TAG_TRAIL == 463 && TAG_BOMB == 464 && TAG_LIT_SPARK == 465);
        CHECK(kDrillTags.size() == 4);
        // The guards' lines sit in Kam's band of 301520 (30-39, the orchestrator's ruling).
        CHECK(SAY_GUARD_FUSE == 30 && SAY_GUARD_FREED == 31);
        CHECK(SAY_KEG_BLOWN < kGuardTextBandFirst);
        CHECK(StockadeRework::NPC_POWDER_SPARK == 301523 && StockadeRework::NPC_POWDER_KEG == 301524);
    }

    void TestTrails()
    {
        // Ruling 49 / gap 8: three starts, each to its keg (the trail's end is the keg spot).
        for (std::size_t i = 0; i < kKegCount; ++i)
        {
            CHECK(Distance(kTrails[i].End(), KegXY(i)) < 0.01f);
            CHECK(TrailOfKeg(KegXY(i)) == i);
            for (Vec2 const& p : kTrails[i].Points())
            {
                CHECK(InRoom(p));
                CHECK(!StockadeRework::InsideProp(p));
                CHECK(StockadeRework::KamArena().Contains(p, kTrailZ));
            }
            // Guard i kneels 1.5 yd room-side of keg i.
            StockadeRework::Point3 const& g = StockadeRework::kHostageSpots[StockadeRework::HostageBit(kKamTrio,
                std::uint32_t(i))];
            CHECK(Near(Distance(g.XY(), KegXY(i)), 1.5f, 0.01f));
        }
        float const l1 = DungeonKit::TrailLength(kTrails[0].Points());
        float const l2 = DungeonKit::TrailLength(kTrails[1].Points());
        float const l3 = DungeonKit::TrailLength(kTrails[2].Points());
        CHECK(Near(l1, 20.6f, 0.1f));
        CHECK(Near(l2, 22.8f, 0.1f));       // the bend adds 0.2 yd to the straight 22.6
        CHECK(Near(l3, 18.3f, 0.1f));
        CHECK(Near(l1 + l2 + l3, 61.7f, 0.2f));

        // Trail 2's bend: 1.7 yd west (floor side) of the off-mesh point (144.5, -79.6); the old straight line passed
        // through that point; the bend keeps 0.75 yd or more off prop B's corner (145.8, -77.8) on both legs.
        Vec2 const offMesh{ 144.5f, -79.6f };
        CHECK(DungeonKit::SegmentDistance({ 131.035f, -73.908f }, { 151.804f, -82.756f }, offMesh) < 0.1f);
        CHECK(Near(Distance(kTrail2Bend, offMesh), 1.7f, 0.05f));
        CHECK(Distance(kTrail2Bend, offMesh) > 1.25f);     // inside the mesh edge
        CHECK(kTrail2Bend.y > offMesh.y);
        Vec2 const propB{ 145.8f, -77.8f };
        std::span<Vec2 const> const t2 = kTrails[1].Points();
        CHECK(DungeonKit::NearestOnTrail(t2, propB).distance >= 0.75f);
        // ...and the legs stay out of the props' discs (rule 50).
        for (std::size_t i = 0; i < kKegCount; ++i)
            for (float a = 0.f; a <= DungeonKit::TrailLength(kTrails[i].Points()); a += 0.25f)
                CHECK(!StockadeRework::InsideProp(DungeonKit::PointAlong(kTrails[i].Points(), a)));

        // The spark speeds at 8 s (NAVMESH: 2.58, 2.82 straight, 2.28; trail 2 bent 2.85).
        CHECK(Near(DungeonKit::TrailSpeedFor(l1, 8000), 2.58f, 0.02f));
        CHECK(Near(DungeonKit::TrailSpeedFor(l2, 8000), 2.85f, 0.02f));
        CHECK(Near(DungeonKit::TrailSpeedFor(l3, 8000), 2.28f, 0.02f));

        // The polyline for a keg: Kam's own; the Sapper's (a keg elsewhere) is the straight line.
        CHECK(TrailPolyline(KegXY(1), kTrails[1].Start()).size() == 3);
        std::vector<Vec2> const straight = TrailPolyline({ 100.f, -100.f }, { 90.f, -100.f });
        CHECK(straight.size() == 2 && Near(DungeonKit::TrailLength(straight), 10.f, 0.01f));
        CHECK(TrailOfKeg({ 100.f, -100.f }) == kKegCount);
    }

    void TestSparkRun()
    {
        // A match-lit spark: the whole trail in 8 s, its blast warning 8.5 s.
        for (std::size_t i = 0; i < kKegCount; ++i)
        {
            std::span<Vec2 const> const pts = kTrails[i].Points();
            float const whole = DungeonKit::TrailLength(pts);
            CHECK(Near(RemainingYd(pts, kTrails[i].Start()), whole, 0.01f));
            std::uint32_t const run = SparkRunMs(whole, RemainingYd(pts, kTrails[i].Start()), 8000);
            CHECK(run >= 7990 && run <= 8010);
            CHECK(SparkWaitMs(run) == 0);
            CHECK(BlastWarnMs(run) == run + Tune::kBlastMarginMs);
            CHECK(!LitMidTrail(pts, kTrails[i].Start()));
        }
        // A bomb-lit spark halfway: half the time, mid-trail (the shake posts tag 465).
        std::span<Vec2 const> const t1 = kTrails[0].Points();
        float const whole = DungeonKit::TrailLength(t1);
        Vec2 const half = DungeonKit::PointAlong(t1, whole / 2.f);
        std::uint32_t const run = SparkRunMs(whole, RemainingYd(t1, half), 8000);
        CHECK(run >= 3990 && run <= 4010);
        CHECK(LitMidTrail(t1, half));
        // Rule 24: a spark lit next to its keg lies still first: the warning never under the floor.
        Vec2 const nearKeg = DungeonKit::PointAlong(t1, whole - 0.5f);
        std::uint32_t const shortRun = SparkRunMs(whole, RemainingYd(t1, nearKeg), 8000);
        CHECK(shortRun < kWarningFloorMs);
        CHECK(SparkWaitMs(shortRun) + shortRun == Tune::kMinSparkWarnMs);
        CHECK(BlastWarnMs(shortRun) >= kWarningFloorMs);
        // Every trail point at every heroic speed keeps the floor.
        for (std::uint32_t round = 0; round < 12; ++round)
            for (std::size_t i = 0; i < kKegCount; ++i)
            {
                std::span<Vec2 const> const pts = kTrails[i].Points();
                float const w = DungeonKit::TrailLength(pts);
                for (float a = 0.f; a <= w; a += 1.f)
                {
                    std::uint32_t const r = SparkRunMs(w, RemainingYd(pts, DungeonKit::PointAlong(pts, a)),
                        SparkMs(true, round));
                    CHECK(SparkWaitMs(r) + r >= Tune::kMinSparkWarnMs);
                }
            }
    }

    void TestHeroicSpeed()
    {
        // Normal: always 8 s. Heroic: 8, 7, 6, 5, 4, 3, 2 at 12, 32, 52 ... s, then the technical floor (rule 48).
        for (std::uint32_t r = 0; r < 10; ++r)
            CHECK(SparkMs(false, r) == 8000 && !SparkAtFloor(false, r));
        std::uint32_t const want[] = { 8000, 7000, 6000, 5000, 4000, 3000, 2000, 1000, 1000, 1000 };
        for (std::uint32_t r = 0; r < 10; ++r)
            CHECK(SparkMs(true, r) == want[r]);
        CHECK(!SparkAtFloor(true, 6) && SparkAtFloor(true, 7) && SparkAtFloor(true, 9));
        // The floor is reached at the eighth lighting: 12 + 7 x 20 = 152 s, past the spec's 100 s heroic fight.
        CHECK(Tune::kLightFirstMs + 7 * Tune::kLightEveryMs(true) == 152000);
        // The spec's 100 s: five rounds (12, 32, 52, 72, 92), the last at 4 s.
        CHECK(SparkMs(true, 4) == 4000);
    }

    void TestBombRule()
    {
        // Ruling 49: within 1 yd of a trail (point to segment) lights it; 1.01 yd does not.
        for (std::size_t i = 0; i < kKegCount; ++i)
        {
            std::span<Vec2 const> const pts = kTrails[i].Points();
            float const w = DungeonKit::TrailLength(pts);
            Vec2 const mid = DungeonKit::PointAlong(pts, w / 2.f);
            Vec2 const a = pts[0];
            Vec2 const b = pts[1];
            float const len = Distance(a, b);
            Vec2 const n{ -(b.y - a.y) / len, (b.x - a.x) / len };     // the first leg's normal
            Vec2 const at{ DungeonKit::PointAlong(pts, 2.f).x + n.x * 0.9f,
                DungeonKit::PointAlong(pts, 2.f).y + n.y * 0.9f };
            CHECK(DungeonKit::NearTrail(pts, at, Tune::kBombLightsYd));
            CHECK(TrailLitByLanding(at, KegBit(i)) == i);
            Vec2 const off{ DungeonKit::PointAlong(pts, 2.f).x + n.x * 1.05f,
                DungeonKit::PointAlong(pts, 2.f).y + n.y * 1.05f };
            CHECK(!DungeonKit::NearTrail(pts, off, Tune::kBombLightsYd));
            CHECK(TrailLitByLanding(off, KegBit(i)) == kKegCount);
            // Not lightable: the trail's bit is off (its guard dead, its keg blown, a spark on it).
            CHECK(TrailLitByLanding(mid, 0) == kKegCount);
            // The foot is on the trail and between its ends.
            Vec2 const foot = LandingFoot(i, at);
            CHECK(DungeonKit::NearestOnTrail(pts, foot).distance < 0.01f);
        }
        // Kam's spawn sits 0.52 yd off trail 1: a bomb on a tank there lights it (why the bots' park moves him).
        Vec2 const spawn = StockadeRework::kKamSpawn.XY();
        CHECK(Near(DungeonKit::NearestOnTrail(kTrails[0].Points(), spawn).distance, 0.52f, 0.05f));
        CHECK(TrailLitByLanding(spawn, kAllKegs) == 0);
        // The park keeps the tank's spot more than 1 yd off every trail, out of prop A.
        for (std::size_t i = 0; i < kKegCount; ++i)
            CHECK(DungeonKit::NearestOnTrail(kTrails[i].Points(), kParkSpot).distance >= kParkYd + 1.5f);
        CHECK(!StockadeRework::InsideProp(kParkSpot));
        CHECK(InRoom(kParkSpot));
    }

    void TestPicks()
    {
        // Normal: one lightable keg; heroic: every lightable one.
        CHECK(LightPicks(false, kAllKegs, 0).size() == 1);
        CHECK(LightPicks(true, kAllKegs, 0).size() == 3);
        CHECK(LightPicks(true, 0x5, 7).size() == 2);
        CHECK(LightPicks(false, 0, 3).empty() && LightPicks(true, 0, 3).empty());
        std::set<std::size_t> seen;
        for (std::uint32_t roll = 0; roll < 9; ++roll)
        {
            std::size_t const i = PickLightKeg(0x6, roll);
            CHECK(i == 1 || i == 2);
            seen.insert(i);
        }
        CHECK(seen.size() == 2);
        CHECK(PickLightKeg(0, 5) == kKegCount);
    }

    void TestSinged()
    {
        // Normal: 15 / 15, no Singed; heroic: 20 / 60.
        CHECK(!SingedApplies(Tune::kStampPct(false), Tune::kStampPct(false)));
        CHECK(SingedApplies(Tune::kStampPct(true), Tune::kSingedStampPct));
        CHECK(StampPct(15.f, 15.f, true) == 15.f);
        CHECK(StampPct(20.f, 60.f, false) == 20.f);
        CHECK(StampPct(20.f, 60.f, true) == 60.f);

        // G1 Q1 (open, not tuned): five players, three sparks every 20 s from 12 s, Singed 30 s. From the second
        // round on, three of five are Singed at each match, so one stamp a round is a 60% stamp (the spec's own
        // arithmetic: "three stamps a round against two players who are not Singed"), stamps landing 2 to 9 s after.
        for (std::uint32_t after : { 2000u, 5000u, 9000u })
        {
            std::vector<std::uint32_t> const forced = SingedStampsPerRound(5, 3, 5, Tune::kLightEveryMs(true),
                Tune::kSingedMs, after);
            CHECK(forced.size() == 5);
            CHECK(forced[0] == 0);
            for (std::size_t r = 1; r < forced.size(); ++r)
                CHECK(forced[r] == 1);
        }
        // After one blown keg (two trails left): no forced Singed stamp.
        std::vector<std::uint32_t> const two = SingedStampsPerRound(5, 2, 5, Tune::kLightEveryMs(true),
            Tune::kSingedMs, 5000);
        for (std::uint32_t f : two)
            CHECK(f == 0);
        // Four players (the tank kept out): two Singed stamps a round from the second round.
        std::vector<std::uint32_t> const four = SingedStampsPerRound(4, 3, 5, Tune::kLightEveryMs(true),
            Tune::kSingedMs, 5000);
        CHECK(four[0] == 0 && four[1] == 2 && four[4] == 2);
        // Singed outlasts the cadence: the designer's question stands as built.
        CHECK(Tune::kSingedMs > Tune::kLightEveryMs(true));
        CHECK(Tune::kSingedMs < 2 * Tune::kLightEveryMs(true));
    }

    void TestKegSets()
    {
        // KD2: the 8 yd blast and the 5 yd half circle opening into the room (keg 1 and 3 face south, keg 2 west).
        for (std::size_t i = 0; i < kKegCount; ++i)
        {
            Vec2 const keg = KegXY(i);
            Vec2 const into = DungeonKit::Advance(keg, KegFacing(i), 4.f);
            Vec2 const behind = DungeonKit::Advance(keg, KegFacing(i) + DungeonKit::kPi, 2.f);
            CHECK(InBlast(i, into) && InBurningFloor(i, into));
            CHECK(!InBurningFloor(i, behind));
            CHECK(InBlast(i, DungeonKit::Advance(keg, KegFacing(i), 7.9f)));
            CHECK(!InBlast(i, DungeonKit::Advance(keg, KegFacing(i), 8.1f)));
            CHECK(!InBurningFloor(i, DungeonKit::Advance(keg, KegFacing(i), 5.1f)));
            CHECK(InRoom(into));
            // Guard i stands in his keg's blast (only a blast kills him).
            StockadeRework::Point3 const& g = StockadeRework::kHostageSpots[StockadeRework::HostageBit(kKamTrio,
                std::uint32_t(i))];
            CHECK(InBlast(i, g.XY()));
        }
        CHECK(Near(KegFacing(0), DungeonKit::kPi, 0.01f) && Near(KegFacing(2), DungeonKit::kPi, 0.01f));
        CHECK(Near(KegFacing(1), DungeonKit::kPi / 2.f, 0.01f));
        // The floor look's centroid: 4r / 3pi.
        CHECK(Near(Tune::kFloorLookAheadYd, 4.f * Tune::kFloorYd / (3.f * DungeonKit::kPi), 0.01f));
    }

    void TestBombs()
    {
        // KD3: 1 + blown (normal), 2 + blown (heroic), one a player.
        CHECK(BombCount(false, 0, 5) == 1 && BombCount(false, 0x7, 5) == 4);
        CHECK(BombCount(true, 0, 5) == 2 && BombCount(true, 0x3, 5) == 4 && BombCount(true, 0x7, 5) == 5);
        CHECK(BombCount(true, 0x7, 3) == 3);
        CHECK(BombCount(false, 0, 0) == 0);
        CHECK(ThrowDelayMs(0.f) == Tune::kBombFlightMs);
        CHECK(ThrowDelayMs(30.f) == 0);
        CHECK(ThrowDelayMs(15.f) == 500);
        CHECK(!Tune::kBombWeakened && Tune::kBlastWeakened);    // s7 #28 A
        CHECK(Tune::kBombFirstMs(false) == 5000 && Tune::kBombEveryMs(true) == 3000);
    }

    void TestShieldAndClocks()
    {
        // KD4: the front half (180 degrees) is blocked; behind is not.
        Vec2 const boss{ 0.f, 0.f };
        CHECK(ShieldBlocks(boss, 0.f, { 5.f, 0.f }));
        CHECK(ShieldBlocks(boss, 0.f, { 0.1f, 4.f }));
        CHECK(!ShieldBlocks(boss, 0.f, { -0.1f, 4.f }));
        CHECK(!ShieldBlocks(boss, 0.f, { -5.f, 0.f }));
        CHECK(ShieldBlocks(boss, DungeonKit::kPi, { -30.f, 1.f }));
        // Rule 11: a beat due during a hold keeps its cadence, never starves.
        CHECK(NextDue(12000, 25000, 12000) == 37000);
        CHECK(NextDue(12000, 25000, 30000) == 42500);
        CHECK(NextDue(5000, 5000, 5100) == 10000);
        // SP: sparks from him at 12, 37 and 62 s (normal).
        std::uint32_t at = Tune::kLightFirstMs;
        at = NextDue(at, Tune::kLightEveryMs(false), at);
        CHECK(at == 37000);
        at = NextDue(at, Tune::kLightEveryMs(false), at);
        CHECK(at == 62000);
        CHECK(Tune::kShieldMs < Tune::kShieldEveryMs);
        CHECK(Tune::kSlamStunMs <= 2000);       // the 2 s loss-of-control limit
        CHECK(Tune::kSlamPct(false) == 15.f && Tune::kSlamPct(true) == 25.f);
        CHECK(Tune::kLightCastMs >= kWarningFloorMs && Tune::kBombFlightMs >= kWarningFloorMs);
    }

    // R-1-B M-1: the Slam and the volleys on one tank (the worst case: a bomb on him whenever he is eligible).
    void TestSlamAgainstBombs()
    {
        CHECK(Tune::kSlamBombGuardMs > Tune::kSlamStunMs);
        CHECK(SlamHoldFor(true, false) == SlamHold::None);
        CHECK(SlamHoldFor(false, false) == SlamHold::OutOfReach);
        CHECK(SlamHoldFor(false, true) == SlamHold::OutOfReach);
        CHECK(SlamHoldFor(true, true) == SlamHold::BombInAir);
        CHECK(BombSkipsSlamVictim(6000, 6000 + Tune::kSlamBombGuardMs));
        CHECK(BombSkipsSlamVictim(8000, 6000 + Tune::kSlamBombGuardMs));
        CHECK(!BombSkipsSlamVictim(6000 + Tune::kSlamBombGuardMs, 6000 + Tune::kSlamBombGuardMs));
        CHECK(!BombSkipsSlamVictim(9000, 0));
        for (bool heroic : { false, true })
            for (std::uint32_t tick : { 50u, 100u, 250u })
            {
                // The old build: the heroic grid puts every Slam in a volley's tick (6, 18, 30 s), the normal one has
                // the 5 s bomb in the air at the 6 s Slam.
                SlamBombSim const old = SimulateSlamBombs(heroic, false, 300000, tick);
                CHECK(old.clashes > 0);
                SlamBombSim const now = SimulateSlamBombs(heroic, true, 300000, tick);
                CHECK(now.clashes == 0);
                // The holds never starve the Slam (24 or 25 in 300 s at 12 s) nor the tank's bombs.
                CHECK(now.slams + 1 >= old.slams && now.slams >= 24);
                CHECK(now.volleysOnTank + now.slams >= old.volleysOnTank);
            }
        // Normal: the 6 s Slam waits for the 5 s bomb (lands 6.5 s) and lands at 7 s; the cadence keeps 18 s.
        SlamBombSim const normal = SimulateSlamBombs(false, true, 19000, 100);
        CHECK(normal.slams == 2 && normal.clashes == 0);
    }

    // R-1-B m-1, m-2, M-1: the boss file wires the rules (no engine in a host test: pinned by text).
    void TestBossFilePins()
    {
        std::string const text = ReadBossFile();
        CHECK(!text.empty());
        CHECK(text.find("me->SetFullHealth();") != std::string::npos);
        CHECK(text.find("SlamHoldFor(me->IsWithinMeleeRange(victim), Marked(victim->GetGUID()))") != std::string::npos);
        CHECK(text.find("BombSkipsSlamVictim(_now, _slamGuardUntil)") != std::string::npos);
        CHECK(text.find("_slamGuardUntil = _now + Tune::kSlamBombGuardMs;") != std::string::npos);
        // The Slam runs before the volley in his tick.
        std::size_t const slam = text.find("Slam();     // before the volley");
        std::size_t const volley = text.find("Volley(\"timer\");");
        CHECK(slam != std::string::npos && volley != std::string::npos && slam < volley);
    }

    // CLEAR1 DIAG Q4 (every claim "not-reached", all three guards dead): beside a binding strip the bots' margins leave
    // no spot inside the stamp's touch, so a burning trail's strip binds nobody. The boss file re-draws a trail's strip
    // when its spark starts (binds nobody) and when it is stamped (binds again).
    void TestStripsAndStamp()
    {
        CHECK(!ClaimClearsStrip(Tune::kSparkTouchYd, Tune::kTrailWidthYd, Tune::kBotMarginYd));
        CHECK(ClaimClearsStrip(4.f, Tune::kTrailWidthYd, Tune::kBotMarginYd));
        CHECK(ClaimClearsStrip(Tune::kSparkTouchYd, Tune::kTrailWidthYd, 0.f));     // G1's model had no margins
        CHECK(StripBinds(false) && !StripBinds(true));

        std::string const text = ReadBossFile();
        CHECK(text.find("bool const binds = StripBinds(_kegs[i].lit);") != std::string::npos);
        CHECK(text.find("nobody.roles = BossMechanics::Role::None;") != std::string::npos);
        CHECK(text.find("ref.Eligible(nobody);") != std::string::npos);
        std::size_t const lit = text.find("_kegs[i].lit = true;\n        DrawStrip(i);");
        CHECK(lit != std::string::npos);
        std::size_t const saved = text.find("++_stamped;");
        std::size_t const redraw = text.find("DrawStrip(i);   // lightable again");
        CHECK(saved != std::string::npos && redraw != std::string::npos && saved < redraw);
        // Every strip goes through DrawStrip (one Line registration in the file).
        std::size_t lines = 0;
        for (std::size_t at = text.find("Mechanic::Line("); at != std::string::npos;
            at = text.find("Mechanic::Line(", at + 1))
            ++lines;
        CHECK(lines == 1);
    }

    // PT1 (user 2026-12-18): the fuse is a rope (a Chain Anchor at every trail point holding the State chain from the
    // one before it), burned segment by segment behind the spark and back on a stamp; the strip stays the bots' shape
    // but no longer draws.
    void TestRope()
    {
        CHECK(RopeSegmentsMask(0) == 0 && RopeSegmentsMask(1) == 0);
        CHECK(RopeSegmentsMask(2) == 0x1 && RopeSegmentsMask(3) == 0x3);
        for (std::size_t i = 0; i < kKegCount; ++i)
            CHECK(RopeSegmentsMask(kTrails[i].Points().size()) == (i == 1 ? 0x3 : 0x1));

        // Trail 2 (two segments: 14.04 + 8.77 yd) lit at its start in 8 s: the first segment burns as the spark passes
        // the bend (about 4.92 s), the second as it reaches the keg.
        std::span<Vec2 const> const two = kTrails[1].Points();
        float const whole = DungeonKit::TrailLength(two);
        float const first = Distance(two[0], two[1]);
        std::uint32_t const bendMs = std::uint32_t(first / whole * float(Tune::kSparkMs));
        CHECK(BurnedSegments(two, 0.f, Tune::kSparkMs, 0) == 0);
        CHECK(BurnedSegments(two, 0.f, Tune::kSparkMs, bendMs - 100) == 0);
        CHECK(BurnedSegments(two, 0.f, Tune::kSparkMs, bendMs + 100) == 0x1);
        CHECK(BurnedSegments(two, 0.f, Tune::kSparkMs, Tune::kSparkMs - 100) == 0x1);
        CHECK(BurnedSegments(two, 0.f, Tune::kSparkMs, Tune::kSparkMs) == 0x3);
        // A heroic round's faster spark burns sooner.
        CHECK(BurnedSegments(two, 0.f, SparkMs(true, 2), SparkMs(true, 2)) == 0x3);
        // A bomb lit past the bend: the first segment never burns.
        float const past = first + 2.f;
        CHECK(BurnedSegments(two, past, Tune::kSparkMs, 60000) == 0x2);
        // A bomb next to the keg: the spark lies still (rule 24) before it runs, so nothing burns at once.
        float const nearKeg = whole - 0.5f;
        std::uint32_t const run = SparkRunMs(whole, 0.5f, Tune::kSparkMs);
        CHECK(SparkWaitMs(run) > 0);
        CHECK(BurnedSegments(two, nearKeg, Tune::kSparkMs, SparkWaitMs(run) / 2) == 0);
        CHECK(BurnedSegments(two, nearKeg, Tune::kSparkMs, SparkWaitMs(run) + run) == 0x2);
        // A one-segment trail.
        std::span<Vec2 const> const one = kTrails[0].Points();
        CHECK(BurnedSegments(one, 0.f, Tune::kSparkMs, Tune::kSparkMs / 2) == 0);
        CHECK(BurnedSegments(one, 0.f, Tune::kSparkMs, Tune::kSparkMs) == 0x1);

        std::string const text = ReadBossFile();
        // The strip: still registered for the bots, never drawn.
        CHECK(text.find(".NoTelegraph().Within(_bounds).Tag(TAG_TRAIL);") != std::string::npos);
        CHECK(text.find("Color(BossMechanics::Color::White)") == std::string::npos);
        // The rope: made at the pull, burned each tick, back on a stamp, gone at a blow, anchors his summons.
        std::size_t const drawn = text.find("        DrawTrails();\n        MakeRopes();");
        CHECK(drawn != std::string::npos);
        CHECK(text.find("me->SummonCreature(NPC_CHAIN_ANCHOR, OnFloor(p), TEMPSUMMON_MANUAL_DESPAWN)")
            != std::string::npos);
        CHECK(text.find("from->AddAura(SPELL_FUSE_ROPE, to);") != std::string::npos);
        CHECK(text.find("to->RemoveAurasDueToSpell(SPELL_FUSE_ROPE, from->GetGUID());") != std::string::npos);
        CHECK(text.find("DropIdleTricks();\n        BurnRopes();") != std::string::npos);
        CHECK(text.find("BurnedSegments(kTrails[i].Points(), k.litAlong, k.litSparkMs, _now - k.litAt)")
            != std::string::npos);
        std::size_t const redraw = text.find("DrawStrip(i);   // lightable again");
        std::size_t const back = text.find("SetRope(i, RopeSegmentsMask(_kegs[i].rope.size()));");
        CHECK(redraw != std::string::npos && back != std::string::npos && redraw < back);
        std::size_t const blown = text.find("k.blown = true;");
        std::size_t const gone = text.find("SetRope(i, 0);");
        CHECK(blown != std::string::npos && gone != std::string::npos && blown < gone);
        CHECK(text.find("_kegs[i].litAlong = DungeonKit::NearestOnTrail(kTrails[i].Points(), from).along;")
            != std::string::npos);
    }

    // RF-CF m-5, Designer question 1 (option b): a trail just saved by a stamp is safe from a bomb relight for the
    // bomb's flight plus a second, for everyone. A bomb on the trail's middle in the grace lights nothing; after it,
    // the trail lights again. The boss file stamps the time at Saved, masks the landing check, and logs the refusal.
    void TestStampGrace()
    {
        CHECK(Tune::kStampGraceMs >= Tune::kBombFlightMs + 1000);
        std::uint32_t const saved = 40000;
        CHECK(!InStampGrace(0, 1000));                              // never stamped this pull
        CHECK(InStampGrace(saved, saved));
        CHECK(InStampGrace(saved, saved + Tune::kBombFlightMs));    // a bomb thrown just before the stamp
        CHECK(InStampGrace(saved, saved + Tune::kStampGraceMs - 1));
        CHECK(!InStampGrace(saved, saved + Tune::kStampGraceMs));
        CHECK(!InStampGrace(saved, saved - 1));                     // a stale stamp from a later clock

        for (std::size_t i = 0; i < kKegCount; ++i)
        {
            std::span<Vec2 const> const pts = kTrails[i].Points();
            Vec2 const mid = DungeonKit::PointAlong(pts, DungeonKit::TrailLength(pts) / 2.f);
            std::uint8_t const grace = KegBit(i);
            CHECK(TrailLitByLanding(mid, BombLightableMask(kAllKegs, grace)) == kKegCount);
            CHECK(TrailLitByLanding(mid, BombLightableMask(kAllKegs, 0)) == i);
            CHECK(BombLightableMask(kAllKegs, grace) == std::uint8_t(kAllKegs & ~KegBit(i)));
        }
        CHECK(BombLightableMask(0, kAllKegs) == 0);

        std::string const text = ReadBossFile();
        std::size_t const stamped = text.find("++_stamped;");
        std::size_t const savedAt = text.find("_kegs[i].savedAt = _now;");
        CHECK(stamped != std::string::npos && savedAt != std::string::npos && stamped < savedAt);
        CHECK(text.find("TrailLitByLanding(p, BombLightableMask(LightableMask(), grace))") != std::string::npos);
        CHECK(text.find("InStampGrace(_kegs[i].savedAt, _now)") != std::string::npos);
        CHECK(text.find("\"refused why=grace trail={}") != std::string::npos);
        // The grace is bombs only: the match still picks from the plain lightable mask.
        CHECK(text.find("LightPicks(_heroic, LightableMask(), urand(0, 0xFFFF))") != std::string::npos);
    }
}

int main()
{
    TestSlice();
    TestTrails();
    TestSparkRun();
    TestHeroicSpeed();
    TestBombRule();
    TestPicks();
    TestSinged();
    TestKegSets();
    TestBombs();
    TestShieldAndClocks();
    TestSlamAgainstBombs();
    TestBossFilePins();
    TestStripsAndStamp();
    TestStampGrace();
    TestRope();
    return Report("stockade_kam_test");
}
