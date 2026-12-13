// Host tests for TheLongColdLogic.h, amnennar_hard_mode.cpp and go_coldbringers_phylactery.cpp (D6H, The Long Cold
// and the Coldbringer's Phylactery): the spell slice and the tag block, the entry and the key, every value at least
// heroic, section 7 #12 A's two branches, the Cast Down clock, Deepening Cold's arithmetic against the spec's numbers,
// the ramp storms' stations (section 7 #25 A: every station keeps a 5.5 yd lane; two storms never pinch one), the walks
// and the bots' ramp bounds, the Phylactery's refusals (section 7 #27 A) and the source rules (bots refused, the
// instance flag first, the registrations, the per-player storm slow, the sightline constant wired to the climb).
#include "../src/RazorfenDowns/TheLongColdLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace TheLongCold;
namespace R = RazorfenDownsRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenDowns";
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

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    float Dist2(Vec2 a, Vec2 b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    // The distance from p to the segment ab.
    float PointSegment(Vec2 p, Vec2 a, Vec2 b)
    {
        float const dx = b.x - a.x;
        float const dy = b.y - a.y;
        float const len2 = dx * dx + dy * dy;
        float t = len2 > 0.f ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / len2 : 0.f;
        t = std::clamp(t, 0.f, 1.f);
        return Dist2(p, { a.x + t * dx, a.y + t * dy });
    }

    float SegmentSegment(Chord const& u, Chord const& v)
    {
        // The chords never cross (checked separately through the endpoints' distances: crossing would read 0 here).
        return std::min({ PointSegment(u.a, v.a, v.b), PointSegment(u.b, v.a, v.b), PointSegment(v.a, u.a, u.b),
            PointSegment(v.b, u.a, u.b) });
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 221980 && kSpellSlice.last == 222079);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed == 8 && kSpellsUsed <= kSpellSlice.Size());
        CHECK(SPELL_CAST_DOWN == 221980 && SPELL_DEEPENING_COLD == 221981 && SPELL_COLD_HIT == 221982);
        CHECK(SPELL_RAMP_STORM_LOOK == 221983 && SPELL_RAMP_STORM_HIT == 221984 && SPELL_RAMP_STORM_CHILL == 221985);
        CHECK(SPELL_COLD_CHANNEL == 221986 && SPELL_PHYLACTERY_GLOW == 221987);
        CHECK(kTagBlock.first == 1170 && kTagBlock.last == 1189);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsLongCold.first == kTagBlock.first && R::kDrillTagsLongCold.last == kTagBlock.last);
        // G1's drill row 8 numbers (1170-1173), 1174 live-only.
        CHECK(TAG_RAMP_STORM == 1170 && TAG_RAMP_NOVA == 1171 && TAG_RAMP_SHADOW_NOVA == 1172 && TAG_STRAGGLER == 1173);
        CHECK(TAG_DEEPENING_COLD == 1174 && kTagBlock.Contains(TAG_DEEPENING_COLD));
        CHECK(Tune::kWarnFloorMs >= 1500);
        CHECK(NPC_RAMP_STORM == 301992 && NPC_PHYLACTERY_GLOW == 301995 && NPC_RAMP_SPECTRE == 8585);
        CHECK(YELL_ARMED == 10 && YELL_CAST_DOWN_1 == 11 && YELL_CAST_DOWN_2 == 12 && EMOTE_RESUME == 13);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_AMNENNAR && kSlot == 3);
        CHECK(std::string(kKey) == R::kLongColdKey);
        CHECK(kEntry == 7358);
    }

    void TestNumbers()
    {
        // The hard mode is at least heroic on every value (memory rule): his health first.
        // User ruling STAGE-D6H Q1 D: 560,000 -> about 400,000.
        CHECK(Tune::kHealth == 400000 && Tune::kHealth >= R::Health::kAmnennar.heroic);
        Amnennar::AmnennarNumbers const heroic = Amnennar::NumbersFor(true);
        Amnennar::AmnennarNumbers const lc = LongColdNumbers(heroic);
        CHECK(Amnennar::NumbersAtLeast(lc, heroic));
        // The same ruling's caps (D&D 3, drifting storms 4), each raised to the heroic's own peak at its kill if
        // higher (the pinned basis: kill 115 s, 1 Death and Decay live, 4 storms drifting under heroic's own cap of 4,
        // section 10 #49 B): 3 and 4.
        CHECK(Tune::kDecayCapRuled == 3 && Tune::kStormCapRuled == 4);
        CHECK(Amnennar::HeroicPeakLiveDecays() == 1 && Amnennar::HeroicPeakDriftingStorms() == 4);
        CHECK(Tune::kMaxLiveDecays == 3 && Tune::kMaxDriftingStorms == 4);
        CHECK(lc.maxLiveDecays == 3 && lc.maxDriftingStorms == 4);
        CHECK(heroic.maxLiveDecays == 0 && heroic.maxDriftingStorms == 4);     // heroic: storms 4, decays no cap
        CHECK(Amnennar::CapsAtLeastHeroic(lc) && Amnennar::CapsAtLeastHeroic(heroic));
        Amnennar::AmnennarNumbers below = lc;
        below.maxDriftingStorms = 3;                                            // under the heroic's 4
        CHECK(!Amnennar::CapsAtLeastHeroic(below));
        CHECK(LongColdNumbers(Amnennar::NumbersFor(false)).maxDriftingStorms == 4);
        CHECK(lc.decayLifeMs == 0 && heroic.decayLifeMs != 0);      // ruling 27: never fades
        // A pull that somehow started below heroic is raised to heroic.
        CHECK(Amnennar::NumbersAtLeast(LongColdNumbers(Amnennar::NumbersFor(false)), heroic));
        CHECK(Tune::kRampStormPct >= heroic.stormPct && Tune::kRampNovaYd >= heroic.novaYd);
        CHECK(RampNovaPct(lc, false) >= heroic.novaPct && RampNovaPct(lc, true) >= heroic.shadowNovaPct);
        CHECK(Near(RampNovaPct(lc, false), 50.f));
        CHECK(Tune::kRampStormSlowPct == 30 && Tune::kRampStormSlowMs > Tune::kRampStormTickMs);
        CHECK(Tune::kColdStackAmount == 255);
        CHECK(kPhylacteryEntry == 301590 && R::kGameObjectsReservation.Contains(kPhylacteryEntry));
        CHECK(std::string(kPhylacteryKey) == R::kPhylacteryKey);
        CHECK(R::PhylacteryOpen(true, R::kGongNotRung) && !R::PhylacteryOpen(false, R::kGongNotRung));
    }

    // Section 7 #12 A: both branches (the constant is the default; the orchestrator flips it).
    void TestSightline()
    {
        CHECK(!kLandingSeesAmnennar);
        CHECK(!UntargetableWhileOut(false));
        CHECK(UntargetableWhileOut(true));
        CHECK(UntargetableWhileOut(kLandingSeesAmnennar) == kLandingSeesAmnennar);
    }

    void TestCastDown()
    {
        // Section 10 #55 B, refined: the first at 40 s; the second 52 s after climb 1 ends, never mid-climb.
        CHECK(Tune::kCastDown1AtMs == 40000 && Tune::kCastDown2AfterClimb1Ms == 52000);
        CHECK(CastDownDue(0, 0, kClimbNotEnded) == kClimbs && CastDownDue(39999, 0, kClimbNotEnded) == kClimbs);
        CHECK(CastDownDue(40000, 0, kClimbNotEnded) == 0 && CastDownDue(200000, 0, kClimbNotEnded) == 0);
        // Climb 1 still running (or never ended): no second Cast Down at any clock (the old 115 s cut is gone).
        CHECK(CastDownDue(115000, 1, kClimbNotEnded) == kClimbs && CastDownDue(999999, 1, kClimbNotEnded) == kClimbs);
        // A clean climb 1 ends at 63 s (40 + 2 + 21): the second at 115 s, the spec's old mark.
        CHECK(Tune::kCastDown1AtMs + Tune::kCastDownWarnMs + 21000 + Tune::kCastDown2AfterClimb1Ms == 115000);
        CHECK(CastDownDue(114999, 1, 63000) == kClimbs && CastDownDue(115000, 1, 63000) == 1);
        // A slow climb 1 (ends at 100 s): the second waits until 152 s.
        CHECK(CastDownDue(151999, 1, 100000) == kClimbs && CastDownDue(152000, 1, 100000) == 1);
        // The 90 s safety (ends at 132 s): 184 s.
        CHECK(CastDownDue(183999, 1, 132000) == kClimbs && CastDownDue(184000, 1, 132000) == 1);
        CHECK(CastDownDue(999999, 2, 63000) == kClimbs);
        RazorfenDownsKit::ClimbTuning const t = ClimbTuningFor();
        CHECK(t.warnMs == 2000 && t.firstStackMs == 5000 && t.stackEveryMs == 5000);
        CHECK(Near(t.reachYd, 15.f) && t.maxMs == Tune::kClimbMaxMs && t.maxMs > 0);
        CHECK(t.warnMs >= Tune::kWarnFloorMs);
        Point3 const l1 = LandingOf(0);
        Point3 const l2 = LandingOf(1);
        CHECK(Near(l1.x, R::kLanding1.x) && Near(l2.x, R::kLanding2.x) && Near(l2.y, R::kLanding2.y));
    }

    // LC2 against the spec's worked numbers (S "Deepening Cold": 21 s 34%, 28 s 65%; 31 s 81%, 40 s 140%).
    void TestDeepeningCold()
    {
        CHECK(Near(ColdCostPct(5), 0.f));
        CHECK(Near(ColdCostPct(6), 1.f));
        CHECK(Near(ColdCostPct(21), 34.f));
        CHECK(Near(ColdCostPct(28), 65.f));
        CHECK(Near(ColdCostPct(31), 81.f));
        CHECK(Near(ColdCostPct(40), 140.f));
        CHECK(ColdSlowPct(1) == 2 && ColdSlowPct(10) == 20 && ColdSlowPct(50) >= 100);   // section 10 #58 B
    }

    // The station spacing floor (D6H: 14 yd; section 10 #61 B's climb 2 first pair: 12 yd).
    constexpr float kStationMinGapYd = 12.f;

    template <std::size_t N>
    void CheckStations(std::array<Station, N> const& stations, float rampEnd, float minPairYd, Point3 landing)
    {
        float lastS = -100.f;
        for (std::size_t i = 0; i < N; ++i)
        {
            Station const& st = stations[i];
            // Section 7 #25 A: the storm hugging one wall leaves at least 5.5 yd of lane.
            CHECK(LaneAtWallYd(st) >= Tune::kLaneMinYd);
            CHECK(st.s > lastS && st.s < rampEnd);
            // 14-20 yd apart; climb 2's first pair 12 yd (section 10 #61 B moved its first station to s 16, clear of
            // landing 2; the pair check below still holds the lane between them).
            if (i)
                CHECK(st.s - lastS >= kStationMinGapYd && st.s - lastS <= 20.f);
            lastS = st.s;
            Chord const c = PinnedChord(st);
            float const len = Dist2(c.a, c.b);
            CHECK(Near(len, st.leftYd + st.rightYd - 2.f * Tune::kRampStormInsetYd, 0.05f));
            CHECK(len > 2.f * Tune::kRampStormRadiusYd);
            CHECK(InRampBounds(st.at));
            CHECK(InRampBounds({ c.a.x, c.a.y, st.at.z }) && InRampBounds({ c.b.x, c.b.y, st.at.z }));
            // The drift stays clear of the climb's own landing spot: its edge at least 5.5 yd off (a lane). Section
            // 10 #61 B: climb 2's first storm, at s 16, passes 11.0 yd from landing 2 (at s 10 it was 5.4 yd).
            if (std::fabs(landing.z - st.at.z) <= 6.f)
                CHECK(PointSegment(landing.XY(), c.a, c.b) >= Tune::kRampStormRadiusYd + Tune::kLaneMinYd);
            // Two storms on the same level never pinch the lane between them below 5.5 yd.
            for (std::size_t j = i + 1; j < N; ++j)
                if (std::fabs(stations[j].at.z - st.at.z) <= 6.f)
                    CHECK(SegmentSegment(c, PinnedChord(stations[j])) >= minPairYd);
        }
    }

    void TestStations()
    {
        CHECK(kClimb1Stations.size() == 7 && kClimb2Stations.size() == 10);
        float const pair = 2.f * Tune::kRampStormRadiusYd + Tune::kLaneMinYd;      // 10.5
        CheckStations(kClimb1Stations, kClimb1RampEndYd, pair, LandingOf(0));
        CheckStations(kClimb2Stations, kClimb2RampEndYd, pair, LandingOf(1));
        // Section 10 #61 B: climb 2's first station at s 16 (the walk's s 16 point), the rest unchanged.
        CHECK(Near(kClimb2Stations[0].s, 16.f) && Near(kClimb2Stations[1].s, 28.f));
        CHECK(Near(kClimb2Stations[0].at.x, kClimb2Walk[2].at.x) && Near(kClimb2Stations[0].at.y, kClimb2Walk[2].at.y));
        CHECK(PointSegment(LandingOf(1).XY(), PinnedChord(kClimb2Stations[0]).a, PinnedChord(kClimb2Stations[0]).b)
            >= 10.5f);
        // Every other pair is still 14 yd or more apart.
        for (std::size_t i = 1; i < kClimb1Stations.size(); ++i)
            CHECK(kClimb1Stations[i].s - kClimb1Stations[i - 1].s >= 14.f);
        for (std::size_t i = 2; i < kClimb2Stations.size(); ++i)
            CHECK(kClimb2Stations[i].s - kClimb2Stations[i - 1].s >= 14.f);
        CHECK(Near(Tune::kRampStormRadiusYd * 2.f, 5.f));
    }

    template <std::size_t N>
    void CheckWalk(std::array<WalkPoint, N> const& walk)
    {
        for (std::size_t i = 0; i < N; ++i)
        {
            CHECK(Near(walk[i].s, 8.f * float(i)));
            CHECK(InRampBounds(walk[i].at));
            if (i)
                CHECK(Dist2(walk[i].at.XY(), walk[i - 1].at.XY()) <= 8.5f);
        }
    }

    template <std::size_t N, std::size_t W>
    void CheckSpectres(std::array<SpectreStart, N> const& starts, std::array<WalkPoint, W> const& walk)
    {
        for (std::size_t i = 0; i < N; ++i)
        {
            bool onWalk = false;
            for (WalkPoint const& w : walk)
                onWalk = onWalk || Near(w.s, starts[i].s);
            CHECK(onWalk && starts[i].s > kSpectreHoldYd);
            if (i)
                CHECK(starts[i].s > starts[i - 1].s && FirstGlowMs(i) > FirstGlowMs(i - 1));
            CHECK(FirstGlowMs(i) >= Tune::kWarnFloorMs);
        }
    }

    void TestWalksAndSpectres()
    {
        CheckWalk(kClimb1Walk);
        CheckWalk(kClimb2Walk);
        // The walks start at their landings.
        CHECK(Dist2(kClimb1Walk[0].at.XY(), LandingOf(0).XY()) <= 1.5f);
        CHECK(Dist2(kClimb2Walk[0].at.XY(), LandingOf(1).XY()) <= 1.5f);
        CheckSpectres(kClimb1Spectres, kClimb1Walk);
        CheckSpectres(kClimb2Spectres, kClimb2Walk);
        std::size_t shadow1 = 0;
        std::size_t shadow2 = 0;
        for (SpectreStart const& s : kClimb1Spectres)
            shadow1 += s.shadow ? 1 : 0;
        for (SpectreStart const& s : kClimb2Spectres)
            shadow2 += s.shadow ? 1 : 0;
        CHECK(kClimb1Spectres.size() == 3 && shadow1 == 0);      // spec: 3 frost
        CHECK(kClimb2Spectres.size() == 5 && shadow2 == 2);      // spec: 5, 2 of them shadow
        // The spiral's lower level (z 26-39) is out of the bots' bounds.
        CHECK(!InRampBounds({ 2400.f, 960.f, 35.f }) && !InRampBounds({ 2300.f, 960.f, 45.f }));
        // The summit is reached on the walks (ArrivalArena): the arrival region exists on both.
        R::Arena const summit = ArrivalArena();
        CHECK(summit.Contains(kClimb1Walk[14].at.XY(), kClimb1Walk[14].at.z));
        CHECK(summit.Contains(kClimb2Walk[22].at.XY(), kClimb2Walk[22].at.z));
        CHECK(!summit.Contains(kClimb1Walk[0].at.XY(), kClimb1Walk[0].at.z));
        // R-1-C n-3, RF-1 m2: the ramp's inner edge under the room (climb 1 s 88-104, y about 988.5, z 52.0-53.2) is
        // inside neither the arrival nor AmnennarArena() (the guard runs mid-climb); every ramp walk point before the
        // room stays out of both, and the two share the room's south edge.
        CHECK(!R::AmnennarArena().Contains(Vec2{ 2405.16f, 988.5f }, 52.5f));
        CHECK(!summit.Contains(Vec2{ 2405.16f, 988.5f }, 52.5f));
        for (float x = 2390.f; x <= 2420.f; x += 2.f)
            for (float z = 52.f; z <= 53.21f; z += 0.4f)
                CHECK(!R::AmnennarArena().Contains(Vec2{ x, 988.2f }, z));
        CHECK(R::AmnennarArena().Contains(Vec2{ 2405.16f, 987.9f }, 54.f));
        CHECK(summit.Contains(Vec2{ 2405.16f, 987.9f }, 54.f));
        // His summit floor stays inside: his spawn, the exit, the end NPC and climb 1's walk from s 112 on.
        CHECK(R::AmnennarArena().Contains(R::kAmnennarSpawn.XY(), R::kAmnennarSpawn.z));
        CHECK(R::AmnennarArena().Contains(R::kAmnennarExit.XY(), R::kAmnennarExit.z));
        CHECK(R::AmnennarArena().Contains(R::kEndNpcSpot.XY(), R::kEndNpcSpot.z));
        for (WalkPoint const& w : kClimb1Walk)
            if (w.s >= 112.f)
                CHECK(R::AmnennarArena().Contains(w.at.XY(), w.at.z));
        for (WalkPoint const& w : kClimb1Walk)
            if (w.s <= 104.f)
                CHECK(!R::AmnennarArena().Contains(w.at.XY(), w.at.z));
        for (WalkPoint const& w : kClimb1Walk)
            if (w.s <= 104.f)
                CHECK(!summit.Contains(w.at.XY(), w.at.z));
        for (WalkPoint const& w : kClimb2Walk)
            if (w.s <= 168.f)
                CHECK(!summit.Contains(w.at.XY(), w.at.z));
    }

    void TestPhylactery()
    {
        // Section 7 #27 A: 12 yd of either landing, the same level.
        CHECK(NearLanding(R::kLanding1) && NearLanding(R::kLanding2));
        CHECK(NearLanding({ R::kLanding1.x + 11.5f, R::kLanding1.y, R::kLanding1.z }));
        CHECK(!NearLanding({ R::kLanding1.x + 12.5f, R::kLanding1.y, R::kLanding1.z }));
        CHECK(!NearLanding({ R::kLanding2.x, R::kLanding2.y, R::kLanding2.z + 7.f }));
        CHECK(!NearLanding({ 2400.f, 965.f, 55.f }));       // the summit
        // Refusals in order: bot, dead, combat, closed, then hostiles (arming only).
        CHECK(RefusalFor(true, false, true, false, true, 3) == Refusal::Bot);
        CHECK(RefusalFor(false, false, true, false, true, 3) == Refusal::Dead);
        CHECK(RefusalFor(false, true, true, false, true, 3) == Refusal::InCombat);
        CHECK(RefusalFor(false, true, false, false, true, 3) == Refusal::Closed);
        CHECK(RefusalFor(false, true, false, true, true, 3) == Refusal::Hostiles);
        CHECK(RefusalFor(false, true, false, true, false, 3) == Refusal::None);     // an undo is never refused for it
        CHECK(RefusalFor(false, true, false, true, true, 0) == Refusal::None);
        for (Refusal r : { Refusal::Dead, Refusal::InCombat, Refusal::Closed, Refusal::Hostiles })
            CHECK(std::string(RefusalNotice(r)).size() > 10);
        CHECK(ActionFor(false) == kActionArm && ActionFor(true) == kActionUndo);
        CHECK(WantedFor(ActionFor(false)) == 1 && WantedFor(ActionFor(true)) == 0);
        CHECK(kPhylacteryTextOpen == 900190 && kPhylacteryTextArmed == 900191);
        CHECK(GlowWanted(true, 1, DungeonKit::State::NotStarted));
        CHECK(!GlowWanted(false, 1, DungeonKit::State::NotStarted));
        CHECK(!GlowWanted(true, 0, DungeonKit::State::NotStarted) && !GlowWanted(true, 1, DungeonKit::State::Done));
        CHECK(GlowWanted(true, 1, DungeonKit::State::InProgress));
    }

    void TestSource()
    {
        std::string const package = ReadFile(SourceDir() / "amnennar_hard_mode.cpp");
        CHECK(!package.empty());
        CHECK(Has(package, "RazorfenDownsTest::RegisterBoss(TheLongCold::kKey, TestCommands())"));
        CHECK(Has(package, "void AddSC_amnennar_hard_mode_rework()"));
        CHECK(Has(package, "AmnennarRework::RegisterAmnennarHardMode("));
        CHECK(Has(package, "SetBodyHealth(boss, LC::Tune::kHealth);"));
        CHECK(Has(package, "fight.Numbers() = LC::LongColdNumbers(before);"));
        // Section 7 #12 A: the constant reaches the climb.
        CHECK(Has(package, "bool _landingSees = LC::kLandingSeesAmnennar;"));
        CHECK(Has(package, "spec.untargetableWhileOut = LC::UntargetableWhileOut(_landingSees);"));
        // Gear HM-Q1 A: the storm's slow is a per-player rider (a unit aura the Greaves can cut), never an area aura.
        CHECK(Has(package, ".Rider(LC::SPELL_RAMP_STORM_CHILL)"));
        CHECK(Has(package, "ZTolerance(LC::Tune::kRampStormZToleranceYd)"));
        CHECK(Has(package, "spec.stackSpell = LC::SPELL_DEEPENING_COLD;"));
        // Bots never fight it: no package code reads a bot flag to change the fight.
        CHECK(!Has(package, "IsBotPlayer"));
        // R-1-C M-1: the climbers are the climb's own list; the climb aura is the one D6's summit shapes exclude.
        CHECK(Has(package, "bool OnClimb(Player const* player) const override"));
        CHECK(Has(package, "_climb.Tracker().Climbing()"));
        CHECK(Has(package, "uint32 ClimbAura() const override { return LC::SPELL_DEEPENING_COLD; }"));
        // R-1-C n-3: the arrival is the room, not AmnennarArena()'s box.
        CHECK(Has(package, "spec.arrival = LC::ArrivalArena();") && !Has(package, "spec.arrival = AmnennarArena()"));
        // R-1-C m-2 and n-2: Deepening Cold ticks the climb's climbers only, and its one-shot hits are not tracked.
        std::size_t const tick = package.find("void ColdTick(AmnennarFight& fight)");
        CHECK(tick != std::string::npos);
        std::string const tickBody = package.substr(tick, package.find("MechanicHandle OnRampGlow", tick) - tick);
        CHECK(Has(tickBody, "_climb.Tracker().Climbing()") && !Has(tickBody, "FightPlayers()"));
        CHECK(!Has(tickBody, "fight.Track("));
        // Section 10 #55 B: no cut. The Cast Down clock reads climb 1's end and waits while a climb runs; the old
        // cut path is gone.
        CHECK(!Has(package, "longcold-climb-cut") && !Has(package, "EndRamp(fight, \"cut\")"));
        CHECK(Has(package, "LC::CastDownDue(fight.ClockMs(), _castDowns, _climb1EndMs)"));
        CHECK(Has(package, "if (!_climb.Active())"));
        CHECK(Has(package, "_climb1EndMs = _fight->ClockMs();"));
        CHECK(Has(package, "if (_castDowns >= LC::kClimbs || _climb.Active())"));
        // R-1-C n-1: totems and vehicles are never moved with their owner.
        CHECK(Has(package, "!unit->IsTotem()") && Has(package, "!unit->IsVehicle()"));
        std::string const go = ReadFile(SourceDir() / "go_coldbringers_phylactery.cpp");
        CHECK(!go.empty());
        // Rule 34: bots never use the Phylactery; the refusal runs at both the menu and the choice.
        CHECK(Has(go, "bool const bot = IsBotPlayer(player);"));
        CHECK(Has(go, "if (Refused(player, instance, !armed, \"hello\"))"));
        CHECK(Has(go, "if (Refused(player, instance, wanted != 0, \"select\"))"));
        // Rule 98: the instance flag first, then the yell and the line.
        std::size_t const flag = go.find("instance->SetData(DATA_LONG_COLD_ARMED, wanted);");
        std::size_t const yell = go.find("ai->Talk(TheLongCold::YELL_ARMED);");
        CHECK(flag != std::string::npos && yell != std::string::npos && flag < yell);
        CHECK(Has(go, "RegisterDungeonReworkGameObjectAI(go_coldbringers_phylactery, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(go, "void AddSC_go_coldbringers_phylactery_rework()"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestNumbers();
    TestSightline();
    TestCastDown();
    TestDeepeningCold();
    TestStations();
    TestWalksAndSpectres();
    TestPhylactery();
    TestSource();
    return Report("razorfen_downs_the_long_cold_test");
}
