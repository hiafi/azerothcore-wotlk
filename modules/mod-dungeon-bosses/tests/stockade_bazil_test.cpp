// Host tests for BazilLogic.h (Stormwind Stockade D6, Bazil Thredd (1716)): wave sizes by the rescued count, Riled's
// cap, the marks' growth and split, the strike's "behind" spot on the hall's floor, the cloud set (nearest cloud, the
// Flurry's cone touching clouds, the ceiling), the dash slots between bombs, the health thresholds, the beat clock and
// the area leash in Hamhock's hall (s10 #20) and the door duel (PT1 ruling A). The hall numbers are D6's re-measure on
// the B0 mesh (BazilLogic.h).
#include "../src/Stockade/BazilLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace StockadeBazil;
using DungeonKit::Vec2;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    std::string ReadSource(char const* file)
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Stockade" / file);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Contains(std::string const& text, char const* what)
    {
        return text.find(what) != std::string::npos;
    }

    void TestSpellsAndTexts()
    {
        CHECK(StockadeRework::kSpellsBazil.first == 216870);
        CHECK(StockadeRework::kSpellsBazil.last == 216929);
        CHECK(SPELL_RALLY == 216870);
        CHECK(SPELL_GUARDED_STRIKE == 216888);
        CHECK(SPELL_GUARDED_STRIKE == StockadeRework::kSpellsBazil.first + kSpellsUsed - 1);
        for (std::uint32_t id = SPELL_RALLY; id <= SPELL_GUARDED_STRIKE; ++id)
            CHECK(StockadeRework::kSpellsBazil.Contains(id));
        // Rule 33: the stock group 0, D6's 9-13 below the hard mode's 14-17.
        CHECK(SAY_AGGRO == 0);
        CHECK(YELL_RALLY == 9 && EMOTE_SMOKE_BOMB == 10 && EMOTE_MARK == 11 && EMOTE_FLURRY == 12);
        CHECK(YELL_LAST_RALLY == 13);
        CHECK(kFirstHardModeText == 14);
        // The guard's band on the shared 301527: D6's 50-59 (D6H's 60-69).
        CHECK(GUARD_YELL_HOLD_DOOR >= 50 && GUARD_YELL_HOLD_DOOR <= 59);
        // G1's tags (src/MechanicDrill.h kStkTag*, owner G1): 470 smoke, 472 mark, 473 Flurry.
        CHECK(kTagSmoke == 470 && kTagShrouded == 471 && kTagMark == 472 && kTagFlurry == 473);
        CHECK(kTagAmbush >= 450 && kTagAmbush <= 479 && kTagGuardMark >= 450 && kTagGuardMark <= 479);
        CHECK(kKillRioter > kKillBazil);
    }

    void TestModes()
    {
        CHECK(ModeFor(false, false) == Mode::Normal);
        CHECK(ModeFor(false, true) == Mode::Normal);      // the hard mode is heroic only
        CHECK(ModeFor(true, false) == Mode::Heroic);
        CHECK(ModeFor(true, true) == Mode::HardMode);
        CHECK(!HeroicValues(Mode::Normal));
        CHECK(HeroicValues(Mode::Heroic) && HeroicValues(Mode::HardMode));
    }

    void TestWaves()
    {
        // Normal: 6 less one per three rescued; two at best (SP BT1).
        CHECK(WaveFor(Mode::Normal, 0, 0).coming == 6);
        CHECK(WaveFor(Mode::Normal, 0, 0).stopped == 0);
        CHECK(WaveFor(Mode::Normal, 0, 2).coming == 6);
        CHECK(WaveFor(Mode::Normal, 0, 3).coming == 5);
        CHECK(WaveFor(Mode::Normal, 0, 6).coming == 4);
        CHECK(WaveFor(Mode::Normal, 0, 9).coming == 3);
        CHECK(WaveFor(Mode::Normal, 0, 12).coming == 2);
        CHECK(WaveFor(Mode::Normal, 0, 12).stopped == 4);
        CHECK(WaveFor(Mode::Normal, 5, 12).coming == 2);      // normal never grows
        CHECK(WaveFor(Mode::Normal, 0, 40).coming == 2);      // a bad count is held at 12
        // Heroic: 6 + one per earlier Rally, no cap, less the guards' share. All 12: 2, 3, 4, 5 (SP heroic).
        CHECK(WaveFor(Mode::Heroic, 0, 12).coming == 2);
        CHECK(WaveFor(Mode::Heroic, 1, 12).coming == 3);
        CHECK(WaveFor(Mode::Heroic, 2, 12).coming == 4);
        CHECK(WaveFor(Mode::Heroic, 3, 12).coming == 5);
        // 9 guards: each wave one larger than with 12.
        CHECK(WaveFor(Mode::Heroic, 0, 9).coming == 3);
        CHECK(WaveFor(Mode::Heroic, 3, 9).coming == 6);
        CHECK(WaveFor(Mode::HardMode, 2, 0).coming == 8);
        // SP tuning: with all 12, the four heroic waves are 14 rioters (2 + 3 + 4 + 5).
        std::uint32_t total = 0;
        for (std::uint32_t r = 0; r < 4; ++r)
            total += WaveFor(Mode::Heroic, r, 12).coming;
        CHECK(total == 14);
        // Normal, no guards: 6 a wave, 3,600 health per 25 s (s3.6).
        CHECK(WaveFor(Mode::Normal, 0, 0).coming * StockadeRework::Health::kStockadeRioter.normal == 3600);
        // The technical ceiling (rule 48), logged when it cuts.
        Wave const big = WaveFor(Mode::Heroic, 100, 0);
        CHECK(big.want == Tune::kWaveCeiling && big.ceiling);
        CHECK(!WaveFor(Mode::Heroic, 10, 0).ceiling);
        for (std::uint32_t r = 0; r < 40; ++r)
            for (std::uint32_t g = 0; g <= 12; ++g)
            {
                Wave const w = WaveFor(Mode::Heroic, r, g);
                CHECK(w.coming + w.stopped == w.want);
                CHECK(w.coming <= Tune::kWaveCeiling);
            }
    }

    // STAGE-D6 rioter waves A (user 2026-12-06): normal as built; heroic about halved below 9 rescued guards, 9-12
    // unchanged; the hard mode always the full heroic body.
    void TestRioterHealth()
    {
        std::uint32_t const normal = StockadeRework::Health::kStockadeRioter.normal;
        std::uint32_t const heroic = StockadeRework::Health::kStockadeRioter.heroic;
        CHECK(normal == 600 && heroic == 7500);
        CHECK(Tune::kRioterFullHealthRescued == 9);
        for (std::uint32_t const count : { 0u, 8u, 9u, 12u })
        {
            CHECK(RioterHealth(Mode::Normal, count) == 600);
            CHECK(RioterHealth(Mode::HardMode, count) == 7500);
        }
        CHECK(RioterHealth(Mode::Heroic, 0) == 3750);
        CHECK(RioterHealth(Mode::Heroic, 8) == 3750);
        CHECK(RioterHealth(Mode::Heroic, 9) == 7500);
        CHECK(RioterHealth(Mode::Heroic, 12) == 7500);
        for (std::uint32_t g = 0; g <= 12; ++g)
        {
            std::uint32_t const h = RioterHealth(Mode::Heroic, g);
            CHECK(h == (g < 9 ? heroic / 2 : heroic));
            CHECK(h <= heroic && RioterHealth(Mode::Normal, g) == normal);
        }
        // Rule 18 numbers: the first heroic wave with no guards (6 rioters) is 22,500 (was 45,000); the fourth with 8
        // guards (7 rioters) 26,250 (was 52,500).
        CHECK(WaveFor(Mode::Heroic, 0, 0).coming * RioterHealth(Mode::Heroic, 0) == 22500);
        CHECK(WaveFor(Mode::Heroic, 3, 8).coming * RioterHealth(Mode::Heroic, 8) == 26250);
    }

    void TestRiled()
    {
        CHECK(NextRiled(Mode::Normal, 0).stacks == 1);
        CHECK(NextRiled(Mode::Normal, 2).stacks == 3);
        CHECK(NextRiled(Mode::Normal, 3).stacks == 3);        // normal cap 3
        CHECK(!NextRiled(Mode::Normal, 3).ceiling);
        CHECK(NextRiled(Mode::Heroic, 3).stacks == 4);        // heroic: no design cap
        CHECK(NextRiled(Mode::HardMode, 50).stacks == 51);
        CHECK(NextRiled(Mode::Heroic, Tune::kRiledCeiling).stacks == Tune::kRiledCeiling);
        CHECK(NextRiled(Mode::Heroic, Tune::kRiledCeiling).ceiling);
        CHECK(Tune::kRiledCeiling <= 255);    // rule 25: the client's counter
        CHECK(Near(Tune::kRiledPctPerStack * 3.f, 75.f));      // SP: "up to 75%"
    }

    void TestRioterSpots()
    {
        Vec2 const entry = StockadeRework::kRioterEntry.XY();
        std::set<std::pair<int, int>> seen;
        for (std::uint32_t i = 0; i < 16; ++i)
        {
            Vec2 const p = RioterSpot(i);
            float const d = DungeonKit::Distance(p, entry);
            CHECK(d <= Tune::kEntryRingOuterYd + 0.01f);
            CHECK(d < 2.f);     // inside the entry's 2.0 yd clearance (all floor, NAVMESH 7 re-measured)
            CHECK(LeashHolds(p, -34.6f));
            seen.insert({ int(std::lround(p.x * 100.f)), int(std::lround(p.y * 100.f)) });
        }
        CHECK(seen.size() == 16);   // no two of the first 16 on one spot
        CHECK(Near(RioterSpot(30).x, entry.x) && Near(RioterSpot(30).y, entry.y));
    }

    void TestMarks()
    {
        CHECK(MarkCount(Mode::Normal, 0) == 1);
        CHECK(MarkCount(Mode::Normal, 7) == 1);
        CHECK(MarkCount(Mode::Heroic, 0) == 1);
        CHECK(MarkCount(Mode::Heroic, 1) == 2);
        CHECK(MarkCount(Mode::Heroic, 4) == 5);     // the fifth cast (100 s) is every player
        CHECK(MarkCount(Mode::HardMode, 5) == 6);   // HM9: the sixth (120 s) spills onto a guard
        CHECK(MarkCount(Mode::Heroic, 100) == Tune::kMarksCeiling);
        CHECK(MarkCeilingReached(Mode::Heroic, Tune::kMarksCeiling));
        CHECK(!MarkCeilingReached(Mode::Heroic, Tune::kMarksCeiling - 1));
        CHECK(!MarkCeilingReached(Mode::Normal, 100));
        // The fifth mark's cast lands at 20 + 4 x 20 = 100 s (SP heroic).
        CHECK(Tune::kMarkFirstMs + 4 * Tune::kMarkEveryMs == 100000);
        MarkSplit const s5 = SplitMarks(5, 5);
        CHECK(s5.onPlayers == 5 && s5.extra == 0);
        MarkSplit const s7 = SplitMarks(7, 5);
        CHECK(s7.onPlayers == 5 && s7.extra == 2);
        MarkSplit const s2 = SplitMarks(2, 4);
        CHECK(s2.onPlayers == 2 && s2.extra == 0);
        CHECK(SplitMarks(3, 0).extra == 3);
        // Struck in turn 1.5 s apart after the 2 s mark.
        CHECK(StrikeDelayMs(0) == 2000);
        CHECK(StrikeDelayMs(1) == 3500);
        CHECK(StrikeDelayMs(4) == 8000);
        CHECK(StrikeDelayMs(0) >= StockadeRework::kWarningFloorMs);
    }

    void TestStrikeSpot()
    {
        Vec2 const c = StockadeRework::kHamhockHallCenter;
        // In the open: 2 yd past the spot, away from him.
        Vec2 const from{ c.x - 3.f, c.y };
        Vec2 const spot{ c.x + 2.f, c.y };
        Vec2 const s = StrikeSpot(from, spot);
        CHECK(Near(s.x, c.x + 4.f) && Near(s.y, c.y));
        // At the rim, the far side is off the disc: beside the spot instead (left or right), on the disc.
        Vec2 const rimSpot{ c.x + 14.5f, c.y };
        Vec2 const r = StrikeSpot(c, rimSpot);
        CHECK(OnHallFloor(r));
        CHECK(Near(DungeonKit::Distance(r, rimSpot), Tune::kBehindYd, 0.05f) || Near(r.x, rimSpot.x));
        // Every result anywhere on the hall's disc stays on it (rule 44).
        for (int i = 0; i < 36; ++i)
            for (float rad : { 0.f, 5.f, 10.f, 13.f, 14.9f })
            {
                Vec2 const p = DungeonKit::Advance(c, float(i) * DungeonKit::kTwoPi / 36.f, rad);
                for (int j = 0; j < 8; ++j)
                {
                    Vec2 const b = DungeonKit::Advance(p, float(j) * DungeonKit::kTwoPi / 8.f, 3.f);
                    CHECK(OnHallFloor(StrikeSpot(b, p)));
                }
            }
        // Boss on the spot: a fixed facing, still on the floor.
        CHECK(OnHallFloor(StrikeSpot(c, c)));
    }

    void TestClouds()
    {
        Vec2 const c = StockadeRework::kHamhockHallCenter;
        std::vector<CloudSpot> clouds{ { 1, { c.x + 6.f, c.y }, 5.f }, { 2, { c.x - 10.f, c.y }, 5.f },
            { 3, { c.x, c.y + 12.f }, 5.f } };
        CHECK(InsideAnyCloud(clouds, { c.x + 6.f, c.y + 4.9f }));
        CHECK(!InsideAnyCloud(clouds, { c.x, c.y }));
        CHECK(!InsideAnyCloud({}, c));
        CHECK(NearestCloud(clouds, c) == std::optional<std::size_t>(0));
        CHECK(NearestCloud(clouds, { c.x - 9.f, c.y }) == std::optional<std::size_t>(1));
        CHECK(!NearestCloud({}, c));

        // The Flurry: 90 degrees, 8 yd (s7 #24 A). Facing +x (north) from the center.
        std::vector<std::uint32_t> const north = CloudsTouchedBy(c, 0.f, clouds);
        CHECK(north.size() == 1 && north[0] == 1);
        std::vector<std::uint32_t> const south = CloudsTouchedBy(c, DungeonKit::kPi, clouds);
        CHECK(south.size() == 1 && south[0] == 2);      // center 10 yd away, rim 5 yd: inside 8 + 5
        // West: cloud 3 (center 12, 8 + 5 = 13 reaches it) and cloud 1 through the cone's right edge (4.2 yd off it).
        std::vector<std::uint32_t> const west = CloudsTouchedBy(c, DungeonKit::kPi / 2.f, clouds);
        CHECK(west.size() == 2 && west[0] == 1 && west[1] == 3);
        // A cloud beside the cone's edge, its center out of the arc: touched through the edge.
        CHECK(ConeTouchesCircle({ 0.f, 0.f }, 0.f, 90.f, 8.f, { 3.f, 5.5f }, 5.f));
        // ... and one well out of reach is not.
        CHECK(!ConeTouchesCircle({ 0.f, 0.f }, 0.f, 90.f, 8.f, { -8.f, 0.f }, 5.f));
        CHECK(!ConeTouchesCircle({ 0.f, 0.f }, 0.f, 90.f, 8.f, { 14.f, 0.f }, 5.f));
        CHECK(ConeTouchesCircle({ 0.f, 0.f }, 0.f, 90.f, 8.f, { 12.9f, 0.f }, 5.f));
        // The apex inside a cloud: touched whatever the facing (he stands in it).
        CHECK(ConeTouchesCircle({ 0.f, 0.f }, DungeonKit::kPi, 90.f, 8.f, { 2.f, 0.f }, 5.f));
        // Angles wrap.
        CHECK(ConeTouchesCircle({ 0.f, 0.f }, 6.2f, 90.f, 8.f, { 6.f, 0.3f }, 1.f));

        // The ceiling (rule 48): the oldest goes once the live ones reach it.
        std::vector<CloudSpot> many;
        for (std::uint32_t i = 0; i < Tune::kCloudCeiling; ++i)
            many.push_back({ 100 + i, c, 5.f });
        CHECK(CloudOverCeiling(many) == std::optional<std::uint32_t>(100));
        many.pop_back();
        CHECK(!CloudOverCeiling(many));
        CHECK(!CloudOverCeiling({}));
    }

    void TestBeats()
    {
        // SP: bombs at 8 s then every 15 s; dashes halfway between bombs.
        CHECK(Tune::kDashFirstMs == 15500);
        CHECK(DashSlotAtOrAfter(0) == 15500);
        CHECK(DashSlotAtOrAfter(15500) == 15500);
        CHECK(DashSlotAtOrAfter(15501) == 30500);
        CHECK(DashSlotAtOrAfter(61000) == 75500);
        for (std::uint64_t t = 0; t < 200000; t += 777)
        {
            std::uint64_t const s = DashSlotAtOrAfter(t);
            CHECK(s >= t);
            CHECK(s < t + Tune::kDashEveryMs || t < Tune::kDashFirstMs);
            CHECK((s - Tune::kDashFirstMs) % Tune::kDashEveryMs == 0);
            // never on a bomb: the bombs fall at 8 s + 15 s x n
            CHECK((s - Tune::kSmokeFirstMs) % Tune::kSmokeEveryMs != 0);
        }
        // RB-17: a late beat never starves the next one.
        CHECK(NextDue(10000, 25000, 10000) == 35000);
        CHECK(NextDue(10000, 25000, 40000) == 52500);
        // Normal: two clouds at most (25 s life, every 15 s).
        CHECK(Tune::kCloudLifeMs.normal / Tune::kSmokeEveryMs + 1 == 2);
        CHECK(Tune::kCloudLifeMs.heroic == 0);      // heroic: until a Flurry
        // The flurry's six ticks: 60% / 90% on the tank over 3 s (SP: "60% over 3 sec").
        CHECK(Near(float(Tune::kFlurryTicks) * Tune::kFlurryPct.normal, 60.f));
        CHECK(Near(float(Tune::kFlurryTicks) * Tune::kFlurryPct.heroic, 90.f));
        CHECK(Near(Tune::kFlurryConeDeg, 90.f) && Near(Tune::kFlurryLengthYd, 8.f));
        CHECK(Tune::kFlurryHeroicFirstMs == 12000 && Tune::kFlurryEveryMs == 12000);
        // SP numbers by mode.
        CHECK(Near(Tune::kBurstPct.Get(false), 8.f) && Near(Tune::kBurstPct.Get(true), 15.f));
        CHECK(Near(Tune::kChokePct.Get(false), 10.f) && Near(Tune::kChokePct.Get(true), 20.f));
        CHECK(Near(Tune::kMarkPct.Get(false), 40.f) && Near(Tune::kMarkPct.Get(true), 60.f));
        CHECK(Near(Tune::kAmbushPct, 60.f));
        CHECK(Tune::kRallyFirstMs == 10000 && Tune::kRallyEveryMs == 25000);
        CHECK(Tune::kSmokeFirstMs == 8000 && Tune::kSmokeEveryMs == 15000);
        CHECK(Tune::kMarkFirstMs == 20000 && Tune::kMarkEveryMs == 20000);
    }

    void TestThresholds()
    {
        ThresholdLatch latch;
        latch.Arm({ 20.f, 50.f, 70.f, 40.f });
        CHECK(latch.Left() == 4);
        CHECK(latch.Crossed(80.f).empty());
        std::vector<float> const a = latch.Crossed(65.f);
        CHECK(a.size() == 1 && Near(a[0], 70.f));
        std::vector<float> const b = latch.Crossed(10.f);      // a big hit crosses three, highest first
        CHECK(b.size() == 3 && Near(b[0], 50.f) && Near(b[1], 40.f) && Near(b[2], 20.f));
        CHECK(latch.Crossed(0.f).empty());     // each once per pull
        latch.Arm({ 50.f });
        CHECK(latch.Crossed(50.f).size() == 1);
        latch.Arm({ 50.f });
        latch.Clear();
        CHECK(latch.Left() == 0);
    }

    void TestLeashAndHall()
    {
        // s10 #20: his leash is Hamhock's hall, never his chamber or its door.
        CHECK(LeashHolds(StockadeRework::kHamhockHallCenter, -35.1f));
        CHECK(LeashHolds(kHallFightSpot.XY(), kHallFightSpot.z));
        CHECK(LeashHolds(StockadeRework::kRioterEntry.XY(), StockadeRework::kRioterEntry.z));
        CHECK(!LeashHolds(StockadeRework::kBazilSpawn.XY(), StockadeRework::kBazilSpawn.z));
        CHECK(!LeashHolds(StockadeRework::kBazilDoor.XY(), StockadeRework::kBazilDoor.z));    // r 16.9
        CHECK(!LeashHolds(StockadeRework::kInsurgentSpot.XY(), StockadeRework::kInsurgentSpot.z));
        CHECK(!LeashHolds(StockadeRework::kHallway.XY(), StockadeRework::kHallway.z));
        // His walk out passes through the pull arena (chamber, door neck, hall).
        StockadeRework::Arena const pull = StockadeRework::BazilPullArena();
        CHECK(pull.Contains(StockadeRework::kBazilSpawn.XY(), StockadeRework::kBazilSpawn.z));
        CHECK(pull.Contains(StockadeRework::kBazilDoor.XY(), StockadeRework::kBazilDoor.z));
        CHECK(pull.Contains(kHallFightSpot.XY(), kHallFightSpot.z));
        // The fight spot is the hall's center: 13.9 yd from the rioters' entry, 9 yd from the roster's back row.
        CHECK(Near(DungeonKit::Distance(kHallFightSpot.XY(), StockadeRework::kRioterEntry.XY()), 13.9f, 0.1f));
        for (StockadeRework::Point3 const& r : StockadeRework::kRosterSpots)
        {
            CHECK(DungeonKit::Distance(kHallFightSpot.XY(), r.XY()) >= 8.9f);
            CHECK(OnHallFloor(r.XY()));
        }
        // The hall's floor disc used for every spot is inside the leash.
        for (int i = 0; i < 72; ++i)
        {
            Vec2 const p = DungeonKit::Advance(StockadeRework::kHamhockHallCenter, float(i) * DungeonKit::kTwoPi / 72.f,
                Tune::kHallFloorRadiusYd);
            CHECK(LeashHolds(p, -35.f));
        }
    }
}

namespace
{
    // PT1 (user 2026-12-18, ruling A): the stopped rioter duels his guard at the door, then falls.
    void TestDoorDuel()
    {
        // The run: over when he arrived, or at the run's limit wherever he is.
        CHECK(!StopRunOver(false, 0) && !StopRunOver(false, Tune::kStopRunMaxMs - 1));
        CHECK(StopRunOver(true, 0) && StopRunOver(false, Tune::kStopRunMaxMs));
        // The duel: a few seconds (4 s to start), each side swinging every ~1.2 s, the guard half a swing after.
        CHECK(Tune::kStopDuelMs == 4000 && Tune::kStopSwingMs == 1200);
        CHECK(DuelBeatsDue(0) == 1 && !DuelBeatIsGuard(0));                 // the rioter swings first
        CHECK(DuelBeatsDue(Tune::kStopSwingMs / 2) == 2 && DuelBeatIsGuard(1));
        CHECK(DuelBeatsDue(Tune::kStopSwingMs) == 3 && !DuelBeatIsGuard(2));
        std::uint32_t rioter = 0;
        std::uint32_t guard = 0;
        for (std::uint32_t beat = 0; beat < DuelBeatsDue(Tune::kStopDuelMs * 3); ++beat)
            ++(DuelBeatIsGuard(beat) ? guard : rioter);
        CHECK(rioter == 4 && guard == 3);       // 0, 1.2, 2.4, 3.6 s and 0.6, 1.8, 3.0 s
        CHECK(DuelBeatsDue(Tune::kStopDuelMs - 1) == DuelBeatsDue(Tune::kStopDuelMs));     // no swing at the fall
        CHECK(!DuelOver(Tune::kStopDuelMs - 1) && DuelOver(Tune::kStopDuelMs));
        // The summon outlives the longest run and the duel.
        CHECK(StoppedDespawnMs() > Tune::kStopRunMaxMs + Tune::kStopDuelMs);
        // "Hold the door!" once per Rally.
        CHECK(HoldDoorYellDue(1, 0) && !HoldDoorYellDue(1, 1) && HoldDoorYellDue(2, 1) && !HoldDoorYellDue(0, 0));

        std::string const boss = ReadSource("boss_bazil_thredd_rework.cpp");
        CHECK(!boss.empty());
        CHECK(Contains(boss, "swinger->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK1H);"));
        CHECK(Contains(boss, "sCreatureTextMgr->SendChat(guard, GUARD_YELL_HOLD_DOOR);"));
        CHECK(Contains(boss, "_holdDoorYelledRally = stop.rally;"));
        CHECK(Contains(boss, "TEMPSUMMON_TIMED_DESPAWN,\n                StoppedDespawnMs());"));
        CHECK(Contains(boss, "rioter->SetReactState(REACT_PASSIVE);"));
        CHECK(Contains(boss, "UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC"));
        CHECK(Contains(boss, "rioter->KillSelf(false);"));
        CHECK(Contains(boss, "Log(\"door-duel\"") && Contains(boss, "Log(\"door-duel-fall\""));
        // The hard mode replaces the Rally: no stop, no duel (its guards unchanged).
        CHECK(Contains(boss, "if (!replaced)\n        {\n            wave = WaveFor("));
        CHECK(!Contains(boss, "kStopFallMs"));
    }
}

int main()
{
    TestSpellsAndTexts();
    TestModes();
    TestWaves();
    TestRioterHealth();
    TestRiled();
    TestRioterSpots();
    TestMarks();
    TestStrikeSpot();
    TestClouds();
    TestBeats();
    TestThresholds();
    TestLeashAndHall();
    TestDoorDuel();
    return Report("stockade_bazil_test");
}
