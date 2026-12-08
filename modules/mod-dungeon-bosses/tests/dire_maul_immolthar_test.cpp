// Host tests for ImmoltharLogic.h (Dire Maul D9, Immol'thar 11496): the spell slice, creatures, objects, texts and the
// West drill tags (544-548); the tuning against the Build spec (docs/dungeons/dire-maul-2-west.md IM1-IM11) and the
// handoff's digest (heroic Snap 70%, ruling 62); his basin (the floor polygon, the 60 yd leash); the five pylons
// (14 yd, s7 #22 A: clear of the Dreadsteed ritual objects, on the floor); the snap lanes; the counts (the spec's
// heroic table, the growth, the hard mode pull, the marks); every part's numbers by count (the heroic enrage at 40 s
// loose); the Eye spots; the Portal's throw (under 2 s, at his feet); the Summoners' sectors (the 18 live spawns, 3 or
// 4 behind each pylon); the beat clock and the Snap delay; the health latch; the rule 18 numbers; the file pins
// (NoAssist in all three UpdateAIs, the slot, the arena guard, rule 47, the registrations, the hooks' registry, no
// cooldown API).
#include "../src/DireMaul/ImmoltharLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulImmolthar;
using DungeonKit::Distance;

namespace
{
    std::string ReadSource(char const* file)
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "DireMaul" / file);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Contains(std::string const& text, char const* what)
    {
        return text.find(what) != std::string::npos;
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    // The 18 Highborne Summoners (creature 247831-247848, live rows 2026-12-07).
    std::vector<Vec2> const kSummoners = {
        { -66.71f, 890.49f }, { -38.81f, 895.55f }, { -10.15f, 890.54f }, { 14.34f, 876.39f }, { 33.09f, 854.28f },
        { 42.94f, 828.33f }, { 43.00f, 798.12f }, { 32.74f, 770.63f }, { 14.64f, 749.16f }, { -10.64f, 734.39f },
        { -39.06f, 729.60f }, { -67.91f, 734.64f }, { -92.70f, 749.33f }, { -111.20f, 771.41f },
        { -121.36f, 799.40f }, { -120.87f, 827.41f }, { -110.42f, 855.41f }, { -92.05f, 876.47f },
    };

    void TestIds()
    {
        CHECK(kSpellsImmolthar.first == 217840 && kSpellsImmolthar.last == 217899);
        CHECK(SPELL_CHAIN_BEAM == 217840);
        CHECK(SPELL_GAZE == 217845);                    // the hooks name it (the forge's excludeAuras)
        CHECK(SPELL_PULSE_LOOK == 217840 + kSpellsUsed - 1);
        CHECK(SPELL_PULSE_LOOK <= kSpellsImmolthar.last);
        CHECK(NPC_PYLON_TRIGGER == 301680 && NPC_EYE == 301681);
        CHECK(DireMaulRework::NPC_IMMOLTHAR == 11496 && DireMaulRework::NPC_HIGHBORNE_SUMMONER == 11466);
        CHECK(GO_PYLON_LIT == 301506 && GO_PYLON_DARK == 301507 && GO_PYLON_SHATTERED == 301508);
        CHECK(PylonEntry(PylonStatus::Lit) == GO_PYLON_LIT);
        CHECK(PylonEntry(PylonStatus::Dark) == GO_PYLON_DARK);
        CHECK(PylonEntry(PylonStatus::Shattered) == GO_PYLON_SHATTERED);
        CHECK(PylonEntry(PylonStatus::None) == 0);
        CHECK(std::string(PylonStatusName(PylonStatus::Dark)) == "dark");
        CHECK(DireMaulRework::BOSS_IMMOLTHAR == 8);
        CHECK(EMOTE_FRENZY == 0 && EMOTE_STRAIN_FIRST == 1 && EMOTE_HM_SNAP == 6);
        CHECK(StrainEmote(Part::Sight) == 1 && StrainEmote(Part::Rage) == 5);
        CHECK(YELL_SUMMONER_LOOSE == 0 && YELL_SUMMONER_PULL == 1 && YELL_SUMMONER_HM_PULL == 2);
        CHECK(YELL_SUMMONER_SPENT == 3);
        // G1-W row 9: 544-549 are D9 / D9H's.
        for (std::uint32_t tag : { kTagForge, kTagPortal, kTagTrample, kTagChainSnap, kTagPulse })
            CHECK(tag >= 544 && tag <= 549);
        CHECK(kTagForge == 544 && kTagPortal == 545 && kTagTrample == 546 && kTagChainSnap == 547);
        CHECK(kTagPulse == 548);
        CHECK(PartOfPylon(3) == Part::Limbs && PylonOfPart(Part::Gate) == 2);
        CHECK(std::string(PartName(Part::Maw)) == "maw");
        CHECK(TierFor(false, true) == Tier::Normal);   // the hard mode is a heroic pull
        CHECK(TierFor(true, false) == Tier::Heroic);
        CHECK(TierFor(true, true) == Tier::HardMode);
        CHECK(std::string(TierName(Tier::HardMode)) == "hardmode");
    }

    void TestTuning()
    {
        CHECK(Tune::kBossHealth(Tier::Normal) == 240000 && Tune::kBossHealth(Tier::Heroic) == 340000);
        CHECK(Tune::kBossHealth(Tier::HardMode) == 630000);           // R7 (was 650,000, R1 B's 360,000)
        CHECK(Tune::kBossHealth(Tier::HardMode) >= Tune::kBossHealth(Tier::Heroic));
        CHECK(Tune::kEyeHealth(Tier::Normal) == 5000 && Tune::kEyeHealth(Tier::Heroic) == 5000);
        CHECK(Tune::kEyeHealth(Tier::HardMode) == 6000);
        CHECK(Tune::kChainMarks[0] == 90.f && Tune::kChainMarks[4] == 30.f);
        for (std::size_t i = 1; i < kPartCount; ++i)
            CHECK(Tune::kChainMarks[i] < Tune::kChainMarks[i - 1]);
        CHECK(Tune::kSnapPct(Tier::Normal) == 60.f && Tune::kSnapPct(Tier::Heroic) == 70.f);   // ruling 62
        CHECK(Tune::kSnapPct(Tier::HardMode) == 70.f);
        CHECK(Tune::kStrainMs == 3000 && Tune::kSnapWidthYd == 6.f && Tune::kSnapDelayMs == 4000);
        CHECK(Tune::kEyeEveryMs == 20000 && Tune::kEyeDistanceYd == 15.f && Tune::kEyeClusterYd == 5.f);
        CHECK(Tune::kGazePct(Tier::Normal) == 4.f && Tune::kGazePct(Tier::Heroic) == 6.f);
        CHECK(Tune::kGazeStepMs == 3000 && Tune::kGazeSlowPct == 40 && Tune::kGazeCastSlowPct == 50);
        CHECK(Tune::kBiteEveryMs == 20000 && Tune::kBiteMs == 10000 && Tune::kBiteTickMs == 2000);
        CHECK(Tune::kBiteTakenPct(Tier::Normal) == 30.f && Tune::kBiteTickPct(Tier::Normal) == 9.f);
        CHECK(Tune::kBiteTakenPct(Tier::HardMode) == 40.f && Tune::kBiteTickPct(Tier::HardMode) == 12.f);
        CHECK(Tune::kPortalPct(Tier::Normal) == 50.f && Tune::kPortalPct(Tier::Heroic) == 70.f);
        CHECK(Tune::kPortalPct(Tier::HardMode) == 80.f);
        CHECK(Tune::kPortalWarnMs == 2000 && Tune::kPortalRadiusYd == 6.f);
        CHECK(Tune::kTramplePct(Tier::Normal) == 60.f && Tune::kTramplePct(Tier::Heroic) == 80.f);
        CHECK(Tune::kTramplePct(Tier::HardMode) == 90.f);
        CHECK(Tune::kTrampleAfterPortalMs == 4000 && Tune::kTrampleCastMs == 3000 && Tune::kTrampleGapMs == 2000);
        CHECK(Tune::kFrenzyDamagePct(Tier::Normal) == 25.f && Tune::kFrenzyHastePct(Tier::Normal) == 40.f);
        CHECK(Tune::kFrenzyDamagePct(Tier::Heroic) == 30.f && Tune::kFrenzyHastePct(Tier::Heroic) == 50.f);
        CHECK(Tune::kHeroicLooseGrowthMs == 20000 && Tune::kHardModeGrowthMs == 17000);    // R7 (was 15 s, R1 B 18)
        CHECK(Tune::kHmChainHoldMs == 20000 && Tune::kHmPartReturnCount == 1);             // R7 (was 30 s, R1 B 60)
        CHECK(Tune::kPulseEveryMs == 2000 && Tune::kPulsePct == 30.f);
        // Hard mode at least heroic (the spec's list).
        for (auto const& n : { Tune::kSnapPct, Tune::kPortalPct, Tune::kTramplePct, Tune::kGazePct, Tune::kBiteTakenPct,
                 Tune::kBiteTickPct, Tune::kFrenzyDamagePct, Tune::kFrenzyHastePct })
        {
            CHECK(n(Tier::Heroic) >= n(Tier::Normal));
            CHECK(n(Tier::HardMode) >= n(Tier::Heroic));
        }
        CHECK(Tune::kHardModeGrowthMs < Tune::kHeroicLooseGrowthMs);
        // Warnings at least the 1.5 s floor (rule 13), the hard mode's first beats in order.
        CHECK(Tune::kStrainMs >= kWarningFloorMs && Tune::kPortalWarnMs >= kWarningFloorMs);
        CHECK(Tune::kHmFirstBiteMs < Tune::kHmFirstEyeMs && Tune::kHmFirstEyeMs < Tune::kHmFirstPortalMs);
    }

    void TestBasin()
    {
        Vec2 const c = Center();
        CHECK(InBasin(c));
        float const clearance = DistanceToBasinEdge(c);         // NAVMESH: 56.6 at him, the polygon 3 yd in
        CHECK(clearance > 50.f && clearance < 56.6f);
        CHECK(InBasinBand(c, kSpawn.z));
        CHECK(!InBasinBand(c, -24.f));                          // the Summoners' ring is above the band
        CHECK(!InBasin({ -140.f, 812.f }) && !InBasin({ 30.f, 812.f }));
        CHECK(InBasin({ -60.f, 760.f }) && InBasin({ -60.f, 865.f }));
        DungeonKit::Arena const arena = ImmoltharArena();
        CHECK(arena.Contains(c, kSpawn.z));
        // The loose leash reaches every arm (the far ends are 60 to 66 yd out).
        CHECK(kLooseLeashYd >= 60.f);
        for (Vec2 const& s : kSummoners)
            CHECK(!InBasin(s));                                 // the ring is outside the floor
    }

    void TestPylons()
    {
        for (std::uint32_t i = 0; i < kPartCount; ++i)
        {
            Vec2 const p = PylonSpot(i);
            CHECK(Near(Distance(p, Center()), kPylonRadiusYd));
            CHECK(OnFloor(p, 5.f));
            for (std::uint32_t j = i + 1; j < kPartCount; ++j)
                CHECK(Distance(p, PylonSpot(j)) > 15.f);        // 72 degrees apart at 14 yd: 16.5 yd
        }
        CHECK(Near(PylonSpot(0).x, -24.44f, 0.05f) && Near(PylonSpot(0).y, 815.59f, 0.05f));
        CHECK(PylonRitualClearance() >= 5.f);                   // s7 #22 A: no pylon on a ritual object
        CHECK(PylonSpot(5).x == PylonSpot(0).x);                // the index wraps
        // The lanes: from him to the pylon, never shorter than 6 yd.
        Lane const fromCenter = SnapLane(Center(), 2);
        CHECK(Near(Distance(fromCenter.from, fromCenter.to), kPylonRadiusYd));
        CHECK(OnLane(fromCenter, { (fromCenter.from.x + fromCenter.to.x) / 2.f,
            (fromCenter.from.y + fromCenter.to.y) / 2.f }, Tune::kSnapWidthYd / 2.f));
        CHECK(!OnLane(fromCenter, PylonSpot(0), Tune::kSnapWidthYd / 2.f));
        Lane const beside = SnapLane(PylonSpot(1), 1);           // held on top of his pylon (the hard mode)
        CHECK(Near(Distance(beside.from, beside.to), Tune::kSnapMinLengthYd));
        Vec2 const near = DungeonKit::Advance(PylonSpot(3), 0.5f, 2.f);
        CHECK(Distance(SnapLane(near, 3).from, SnapLane(near, 3).to) >= Tune::kSnapMinLengthYd - 0.01f);
    }

    void TestCounts()
    {
        // The spec's heroic table (H-A): after the chain at 90 / 75 / 60 / 45 / 30%.
        CHECK((CountsAfterChains(Tier::Heroic, 1) == Counts{ 1, 0, 0, 0, 0 }));
        CHECK((CountsAfterChains(Tier::Heroic, 2) == Counts{ 2, 1, 0, 0, 0 }));
        CHECK((CountsAfterChains(Tier::Heroic, 3) == Counts{ 3, 2, 1, 0, 0 }));
        CHECK((CountsAfterChains(Tier::Heroic, 4) == Counts{ 4, 3, 2, 1, 0 }));
        CHECK((CountsAfterChains(Tier::Heroic, 5) == Counts{ 5, 4, 3, 2, 1 }));
        CHECK((CountsAfterChains(Tier::Normal, 5) == Counts{ 1, 1, 1, 1, 1 }));
        CHECK((CountsAfterChains(Tier::Normal, 0) == Counts{}));
        // The chain steps the script runs reach the same table.
        Counts c{};
        for (std::uint32_t i = 0; i < kPartCount; ++i)
            HeroicChainStep(c, i);
        CHECK(c == CountsAfterChains(Tier::Heroic, 5));
        // Loose: every 20 s +1 to every part.
        CHECK(Grow(c) == 5);
        CHECK((c == Counts{ 6, 5, 4, 3, 2 }));
        // A bound part (count 0) does not grow (the hard mode's forged chain).
        Counts h = HardModePullCounts();
        CHECK((h == Counts{ 1, 1, 1, 1, 1 }));
        h[2] = 0;
        CHECK(Grow(h) == 4);
        CHECK((h == Counts{ 2, 2, 0, 2, 2 }));
        // The technical ceiling (rule 48).
        Counts top{ Tune::kCountCeiling, 1, 0, 0, 0 };
        CHECK(Grow(top) == 1 && top[0] == Tune::kCountCeiling);
        // The marks: one at a time, in order.
        CHECK(!NextChainCrossed(95.f, 0));
        CHECK(NextChainCrossed(90.f, 0) == 0u);
        CHECK(NextChainCrossed(50.f, 1) == 1u);                 // several passed: the next only
        CHECK(!NextChainCrossed(80.f, 1));
        CHECK(!NextChainCrossed(10.f, 5));
        // The hard mode at 17 s: 1 at the pull, 12 after 187 s (the spec's "with none it reaches 12").
        Counts hm = HardModePullCounts();
        for (std::uint32_t t = Tune::kHardModeGrowthMs; t <= 187000; t += Tune::kHardModeGrowthMs)
            Grow(hm);
        CHECK(hm[0] == 12);
    }

    void TestParts()
    {
        // IM3: normal one Eye a cast; heroic the count.
        CHECK(EyesPerCast(Tier::Normal, 4) == 1 && EyesPerCast(Tier::Heroic, 4) == 4);
        CHECK(EyesPerCast(Tier::Heroic, 0) == 0);
        CHECK(EyesPerCast(Tier::HardMode, 99) == Tune::kEyesPerCastCeiling);
        CHECK(GazePct(Tier::Normal, 0) == 4.f && GazePct(Tier::Normal, 2999) == 4.f);
        CHECK(GazePct(Tier::Normal, 3000) == 8.f);
        CHECK(GazePct(Tier::Heroic, 6000) == 18.f);
        // IM4: +10% and +3% a count past one on heroic and the hard mode only.
        CHECK(BiteTakenPct(Tier::Normal, 3) == 30.f && BiteTickPct(Tier::Normal, 3) == 9.f);
        CHECK(BiteTakenPct(Tier::Heroic, 1) == 40.f && BiteTakenPct(Tier::Heroic, 3) == 60.f);
        CHECK(BiteTickPct(Tier::HardMode, 4) == 21.f);
        // IM5: the count, at most the players.
        CHECK(PortalsPerCast(Tier::Normal, 3, 5) == 1 && PortalsPerCast(Tier::Heroic, 3, 5) == 3);
        CHECK(PortalsPerCast(Tier::Heroic, 7, 5) == 5 && PortalsPerCast(Tier::Heroic, 0, 5) == 0);
        // IM6: 10, 13, 16 yd, 2 s apart after the 3 s bar.
        CHECK(StompsPerTrample(Tier::Normal, 3) == 1 && StompsPerTrample(Tier::Heroic, 3) == 3);
        CHECK(StompRadius(0) == 10.f && StompRadius(1) == 13.f && StompRadius(2) == 16.f);
        CHECK(StompLandMs(0) == 3000 && StompLandMs(2) == 7000);
        CHECK(StompsPerTrample(Tier::HardMode, 99) == Tune::kStompCeiling);
        // IM7
        CHECK(FrenzyDamagePct(Tier::Normal, 1) == 25.f && FrenzyHastePct(Tier::Normal, 1) == 40.f);
        CHECK(FrenzyDamagePct(Tier::Heroic, 3) == 50.f && FrenzyHastePct(Tier::Heroic, 3) == 70.f);
        CHECK(FrenzyDamagePct(Tier::HardMode, 0) == 0.f);
        // The heroic enrage: 40 s after the last chain (two growth steps) he opens 7 Eyes a cast, a Portal under every
        // player and stomps four times out to 19 yd (the spec's line).
        Counts c = CountsAfterChains(Tier::Heroic, 5);
        for (std::uint32_t t = Tune::kHeroicLooseGrowthMs; t <= Tune::kHeroicEnrageMarkMs;
             t += Tune::kHeroicLooseGrowthMs)
            Grow(c);
        CHECK(EyesPerCast(Tier::Heroic, c[0]) == 7);
        CHECK(PortalsPerCast(Tier::Heroic, c[2], 5) == 5);
        CHECK(StompsPerTrample(Tier::Heroic, c[3]) == 4);
        CHECK(StompRadius(StompsPerTrample(Tier::Heroic, c[3]) - 1) == 19.f);
    }

    void TestSpots()
    {
        Vec2 const boss = Center();
        for (float bearing : { 0.f, 1.f, 2.5f, 4.f, 5.5f })
        {
            std::vector<Vec2> const one = EyeSpots(boss, bearing, 1);
            CHECK(one.size() == 1);
            CHECK(Near(Distance(one[0], boss), Tune::kEyeDistanceYd, 0.05f));
            std::vector<Vec2> const seven = EyeSpots(boss, bearing, 7);
            CHECK(seven.size() == 7);
            for (Vec2 const& a : seven)
            {
                CHECK(OnFloor(a, 3.f));
                for (Vec2 const& b : seven)
                    CHECK(Distance(a, b) <= Tune::kEyeClusterYd + 0.01f);
            }
        }
        // Near the edge: the spots are pulled back onto the floor.
        Vec2 const edge{ -8.f, 812.f };
        for (Vec2 const& s : EyeSpots(edge, 0.f, 5))
            CHECK(OnFloor(s, 3.f));
        CHECK(EyeSpots(boss, 0.f, 0).empty());
        // The Portal's landing: 4 yd from his center toward where the player stood; the throw is under 2 s.
        Vec2 const from{ boss.x + 20.f, boss.y };
        Vec2 const land = PortalLanding(boss, from);
        CHECK(Near(Distance(land, boss), Tune::kLandFromBossYd));
        CHECK(land.x > boss.x);
        CHECK(PortalLanding(boss, boss).x == boss.x + Tune::kLandFromBossYd);
        Throw const t = ThrowFor(Distance(from, land));
        CHECK(t.flightS < 2.f);                                 // "under 2 sec in the air"
        CHECK(Near(t.speedZ * t.speedZ / (2.f * Tune::kGravity), Tune::kThrowHeightYd));
        CHECK(Near(t.speedXY * t.flightS, Distance(from, land), 0.05f));
    }

    void TestSectors()
    {
        std::array<std::uint32_t, kPartCount> per{};
        for (Vec2 const& s : kSummoners)
        {
            std::uint32_t const sector = SectorOf(s);
            CHECK(sector < kPartCount);
            ++per[sector];
        }
        // Every chain has Summoners behind it (normal and heroic); 18 / 5 is 3 or 4 each.
        for (std::uint32_t n : per)
            CHECK(n >= 3 && n <= 4);
        CHECK(kSummoners.size() == 18);                         // the hard mode: two a snap, nine chains
        // A Summoner on pylon 0's bearing sits in sector 0.
        CHECK(SectorOf(DungeonKit::Advance(Center(), PylonBearingRad(0), 80.f)) == 0);
        CHECK(SectorOf(DungeonKit::Advance(Center(), PylonBearingRad(4) + 0.3f, 80.f)) == 4);
    }

    void TestClocks()
    {
        CHECK(NextDue(20000, 20000, 20000) == 40000);
        CHECK(NextDue(20000, 20000, 95000) == 105000);          // RB-17: late beats never bunch up
        // "A Snap delays both by 4 s": a beat inside the strain or the 4 s after it moves 4 s later.
        CHECK(DelayedBySnap(10000, 9000) == 14000);
        CHECK(DelayedBySnap(15900, 9000) == 19900);
        CHECK(DelayedBySnap(16000, 9000) == 16000);
        CHECK(DelayedBySnap(8000, 9000) == 8000);
        CHECK(DelayedBySnap(0, 0) == 0);
        ThresholdLatch latch;
        latch.Arm({ 20.f, 80.f, 50.f });
        CHECK(latch.Crossed(90.f).empty());
        std::vector<float> const first = latch.Crossed(49.f);
        CHECK(first.size() == 2 && first[0] == 80.f && first[1] == 50.f);
        CHECK(latch.Left() == 1);
        CHECK(latch.Crossed(10.f).size() == 1 && latch.Left() == 0);
    }

    void TestRule18()
    {
        // An Eye left alive: a player's health in about 11 s (normal), 9 s (heroic), the spec's "about 11 sec".
        CHECK(GazeSecondsTo(Tier::Normal, 100.f) == 11.f);
        CHECK(GazeSecondsTo(Tier::Heroic, 100.f) == 9.f);
        // An Eye by hand at 700 bot add DPS: 7 s (heroic and hard mode 7 / 9 s), well inside the 20 s cadence.
        CHECK(SecondsToBurn(Tune::kEyeHealth(Tier::Normal), 700.f, 1.f) < 8.f);
        CHECK(SecondsToBurn(Tune::kEyeHealth(Tier::HardMode), 700.f, 1.f) < 9.f);
        // Normal: the spec's group 2,900 at 0.85 is about 97 s; the bots' half about 195 s (designer question 8).
        float const human = SecondsToBurn(Tune::kBossHealth(Tier::Normal), 2900.f, 0.85f);
        CHECK(human > 90.f && human < 100.f);
        CHECK(SecondsToBurn(Tune::kBossHealth(Tier::Normal), 1450.f, 0.85f) > 190.f);
        // Each normal chain is 36,000 health: about 15 s at the spec's rate.
        CHECK(Near(SecondsToBurn(Tune::kBossHealth(Tier::Normal) * 15 / 100, 2900.f, 0.85f), 14.6f, 0.2f));
        // The hard mode (R7): 630,000 at the spec's 3,650 net is about 173 s (the original 650,000 about 178 s).
        CHECK(Near(SecondsToBurn(Tune::kBossHealth(Tier::HardMode), 3650.f, 1.f), 172.6f, 1.f));
    }

    void TestFilePins()
    {
        std::string const boss = ReadSource("boss_immolthar_rework.cpp");
        CHECK(!boss.empty());
        CHECK(Contains(boss, "BossAI(creature, BOSS_IMMOLTHAR)"));
        CHECK(Contains(boss, "public BossAI, public ImmoltharFight"));
        CHECK(Contains(boss, "ImmoltharArena()"));
        CHECK(Contains(boss, "SetFullHealth()"));                   // rule 47
        CHECK(Contains(boss, "OnBossPull(me, kKey, _hardMode)"));
        CHECK(Contains(boss, "IsHardModePull(instance, SECTION_WEST)"));
        CHECK(Contains(boss, "void AddSC_boss_immolthar_rework()"));
        CHECK(Contains(boss, "DireMaulTest::RegisterBoss(\"immolthar\""));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(boss_immolthar_rework"));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(npc_dm_eye_of_immolthar"));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(npc_dm_highborne_summoner"));
        // The hooks' registry and finder live here (ImmoltharFight.h).
        CHECK(Contains(boss, "void DireMaulImmolthar::RegisterImmoltharHardMode("));
        CHECK(Contains(boss, "ImmoltharFight* DireMaulImmolthar::FindImmoltharFight(Map* map)"));
        CHECK(Contains(boss, "\"hardmode-missing\""));
        // NoAssist first in all three UpdateAIs (rule 29).
        std::size_t count = 0;
        for (std::size_t at = boss.find("UpdateAI(uint32"); at != std::string::npos;
             at = boss.find("UpdateAI(uint32", at + 1))
        {
            std::size_t const brace = boss.find('{', at);
            std::size_t const next = boss.find_first_not_of(" \n", brace + 1);
            CHECK(boss.compare(next, 24, "DireMaulRework::NoAssist") == 0);
            ++count;
        }
        CHECK(count == 3);
        // The Summoners are never despawned (s7 #9 A): they die and stand back up.
        CHECK(!Contains(boss, "summoner->DespawnOrUnsummon") && Contains(boss, "Respawn(true)"));
        // The upstream cooldown APIs are not used.
        for (char const* api : { "HasSpellCooldown", "AddSpellCooldown", "RemoveSpellCooldown", "ModifySpellCooldown",
                 "GetSpellCooldownDelay", "_AddCreatureSpellCooldown", "RemoveAllSpellCooldown", "ProhibitSpellSchool",
                 "GetSpellCooldownMap" })
            CHECK(!Contains(boss, api));
        bool listed = false;
        for (char const* f : DireMaulRework::kBossFiles)
            listed = listed || std::string(f) == "boss_immolthar_rework.cpp";
        CHECK(listed);
        std::string const hooks = ReadSource("ImmoltharFight.h");
        CHECK(Contains(hooks, "class ImmoltharFight") && Contains(hooks, "class ImmoltharHardMode"));
        CHECK(Contains(hooks, "virtual bool ForgeChain(uint32 pylon, Player* by"));
    }
}

int main()
{
    TestIds();
    TestTuning();
    TestBasin();
    TestPylons();
    TestCounts();
    TestParts();
    TestSpots();
    TestSectors();
    TestClocks();
    TestRule18();
    TestFilePins();
    return Report("dire_maul_immolthar_test");
}
