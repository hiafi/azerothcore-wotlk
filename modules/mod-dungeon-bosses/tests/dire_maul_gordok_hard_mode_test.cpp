// Host tests for Dire Maul D15H, Da Court (GordokHardModeLogic.h): the ids inside D15H's spell slice and the
// 301735-301749 creatures, G1-N's Da Court tags (this package's and every other WP's, apart), the knights' posts
// (on the 36 yd ring, apart, clear of the judge, inside the hall), the clock (the fixed round starts, the calls 5 s
// ahead, a late round's gap), each round's beats against the henchmen's contracts (D10's Door one beat before its
// Stomp, D13's spring on beats 9 and 11, D11's round ending on beat 9, D14's wave beats, D12's four chases), the
// gains and Mortal Strike's rounds, the numbers (HM1, HM13 with D13's GS5 values, at least heroic), sudden death's
// steps, rule 18 numbers (R15 B: sudden death at the spec's 245 s; the kill-time model reported), the Yank's
// geometry, the leap's pick; plus source checks on gordok_hard_mode.cpp (the factory and the `.dbtest` key, queue-only callbacks, Summon
// only through the fight, no cooldown API, no loot or kill-slot writes, no East or West state, the knights' AI) and
// that D15's and the henchmen's files name no D15H id.
#include "DireMaulKitLogic.h"
#include "DireMaulRework.h"
#include "FengusLogic.h"
#include "GordokHardModeLogic.h"
#include "GordokLogic.h"
#include "KreegLogic.h"
#include "KromcrushLogic.h"
#include "MoldarLogic.h"
#include "SlipkikLogic.h"
#include "check.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulCourt;
namespace GK = DireMaulGordok;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    std::filesystem::path DireMaulSrc()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "DireMaul";
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    bool Has(std::string const& text, std::string const& needle)
    {
        return text.find(needle) != std::string::npos;
    }

    std::vector<Step> StepsOf(std::uint32_t round, Act act)
    {
        std::vector<Step> out;
        for (Step const& s : RoundSteps(round))
            if (s.act == act)
                out.push_back(s);
        return out;
    }

    // ---- ids and tags -----------------------------------------------------------------------------------------------

    void TestIds()
    {
        CHECK(kSpellSlice.first == 218340 && kSpellSlice.last == 218459);
        CHECK(SPELL_OUT_OF_BOUNDS == 218340 && SPELL_YANK_MARK == 218341 && SPELL_YANK_HIT == 218342);
        CHECK(SPELL_YANK_TRAP_HIT == 218343 && SPELL_SUDDEN_LOOK == 218344);
        CHECK(kSpellsUsed == 5 && kSpellLast == kSpellSlice.first + kSpellsUsed - 1);
        for (std::uint32_t id = kSpellSlice.first; id <= kSpellLast; ++id)
        {
            CHECK(kSpellSlice.Contains(id));
            CHECK(!DireMaulRework::kSpellsGordok.Contains(id));
        }
        // Creatures: D15 / D15H share 301730-301749; D15 ends at 301734, D15H starts at 301735 (GordokLogic.h).
        CHECK(kCreatureFirst == GK::kCreatureHardModeFirst && kCreatureFirst == 301735);
        CHECK(kCreatureLast == 301739 && kCreatureLast <= 301749);
        CHECK(kCreatureFirst > GK::kCreatureLast);
        CHECK(DireMaulRework::kCreaturesReservation.Contains(kCreatureFirst));
        CHECK(DireMaulRework::kCreaturesReservation.Contains(kCreatureLast));
        CHECK(kKnightCount == 5 && kKnightEntries.size() == DireMaulRework::kFavorCount);
        for (std::uint32_t f = 0; f < kKnightCount; ++f)
        {
            CHECK(kKnightEntries[f] == kCreatureFirst + f);     // favor order
            CHECK(IsKnight(kKnightEntries[f]));
        }
        CHECK(!IsKnight(GK::NPC_LIGHTNING_TOTEM) && !IsKnight(DireMaulKromcrush::NPC_COURT_REAVER));
        CHECK(NPC_KNIGHT_FENGUS == kKnightEntries[DireMaulRework::FAVOR_FENGUS]);
        CHECK(NPC_KNIGHT_SLIPKIK == kKnightEntries[DireMaulRework::FAVOR_SLIPKIK]);
        CHECK(NPC_KNIGHT_KROMCRUSH == kKnightEntries[DireMaulRework::FAVOR_KROMCRUSH]);
    }

    void TestTags()
    {
        // G1-N's Da Court block (STAGE-G1-N-REPORT.md): 616 OutOfBounds, 631 KingYank, 632 KingYankCrossed (drill
        // only); 637-639 free for D15H: 637 the live Yank telegraph.
        CHECK(kTagOutOfBounds == 616 && kTagYank == 631 && kTagYankCrossed == 632 && kTagYankMark == 637);
        // Every other Da Court tag is another WP's: all distinct and inside 616-639.
        std::vector<std::uint32_t> const all{ kTagOutOfBounds, kTagYank, kTagYankCrossed, kTagYankMark,
            GK::TAG_TRIPLE_CHARGE, GK::TAG_AFTERSHOCK, GK::TAG_ROYAL_WHIRL, GK::TAG_KING_LEAP,
            DireMaulFengus::kTagCourtChase, DireMaulFengus::kTagCourtWhirl, DireMaulMoldar::kTagCourtLane,
            DireMaulMoldar::kTagCourtStomp, DireMaulMoldar::kTagCourtGather, DireMaulSlipkik::kTagCourtTrap,
            DireMaulSlipkik::kTagCourtWire, DireMaulSlipkik::kTagCourtSprung, DireMaulKreeg::TAG_COURT_MUG,
            DireMaulKreeg::TAG_COURT_WHIRL, DireMaulKromcrush::kTagCourtStomp, DireMaulKromcrush::kTagCourtCloseIn,
            DireMaulKromcrush::kTagCourtSplit, DireMaulKromcrush::kTagCourtCharge };
        std::set<std::uint32_t> const unique(all.begin(), all.end());
        CHECK(unique.size() == all.size());
        for (std::uint32_t t : all)
            CHECK(t >= 616 && t <= 639);
        CHECK(GK::TAG_TRIPLE_CHARGE == 617 && GK::TAG_KING_LEAP == 623);
        CHECK(DireMaulSlipkik::kTagCourtTrap == 626);   // the drag's traps (D13's mines)
    }

    // ---- the posts --------------------------------------------------------------------------------------------------

    void TestPosts()
    {
        Vec2 const middle = GK::kCircleCenter;
        for (std::uint32_t f = 0; f < kKnightCount; ++f)
        {
            Post const& p = kPosts[f];
            Vec2 const at{ p.x, p.y };
            CHECK(Near(DungeonKit::Distance(at, middle), kPostRadiusYd, 0.15f));
            CHECK(OutOfBounds(at));                                                 // on the edge, outside it
            CHECK(DungeonKit::Distance(at, GK::kHallCenter) < GK::kHallRadiusYd);   // inside the hall
            CHECK(p.z >= GK::kHallZMin && p.z <= GK::kHallZMax);
            CHECK(DungeonKit::Distance(at, GK::kJudgeSpot) >= 15.f);                // clear of Cho'Rush
            // facing the middle
            float const o = PostFacing(f);
            Vec2 const ahead = DungeonKit::Advance(at, o, kPostRadiusYd);
            CHECK(DungeonKit::Distance(ahead, middle) < 0.5f);
            for (std::uint32_t g = f + 1; g < kKnightCount; ++g)
                CHECK(DungeonKit::Distance(at, { kPosts[g].x, kPosts[g].y }) >= 40.f);  // 72 degrees: 42.3 yd
        }
        // Kromcrush on the south post (toward his arena), the lowest x.
        for (std::uint32_t f = 0; f < kKnightCount; ++f)
            CHECK(kPosts[DireMaulRework::FAVOR_KROMCRUSH].x <= kPosts[f].x);
        // The stock weapons by favor (the live DB, 2026-12-07).
        CHECK(kKnightEquipment[DireMaulRework::FAVOR_MOLDAR][0] == 10611);
        CHECK(kKnightEquipment[DireMaulRework::FAVOR_KROMCRUSH][0] == 5287);
    }

    // ---- the clock --------------------------------------------------------------------------------------------------

    void TestClock()
    {
        CHECK(Tune::kBeatMs == 2500 && Tune::kCallLeadMs == 5000);
        // R-1-GK M-1: a Royal Whirl (6.5 s) outlasts the call's lead, so the call's hold must end one (D15's
        // HoldKing, pinned in dire_maul_gordok_test).
        CHECK(GK::RoyalWhirlMs() > Tune::kCallLeadMs);
        CHECK(Tune::kRoundStartMs[0] == 20000 && Tune::kRoundStartMs[1] == 65000);
        CHECK(Tune::kRoundStartMs[2] == 115000 && Tune::kRoundStartMs[3] == 185000);
        CHECK(RoundFixedMs(0) == 20000 && RoundFixedMs(1) == 22500 && RoundFixedMs(2) == 0 && RoundFixedMs(3) == 30000);
        CHECK(RoundNominalMs(2) == 49000 && RoundNominalEndMs(2) == 164000);
        CHECK(RoundNominalEndMs(0) == 40000 && RoundNominalEndMs(1) == 87500 && RoundNominalEndMs(3) == 215000);
        // The spec's clock: round 1 20-40, round 2 65-90 (22.5 s of beats), round 3 115-161 (D14's 49 s: 164), the
        // final round 185-215.
        CHECK(RoundNominalEndMs(1) <= 90000 && RoundNominalEndMs(2) < Tune::kRoundStartMs[3] - Tune::kCallLeadMs);
        // The calls: 5 s ahead of the fixed starts.
        for (std::uint32_t r = 0; r < kRoundCount; ++r)
            CHECK(RoundCallMs(r, 0) == Tune::kRoundStartMs[r] - Tune::kCallLeadMs);
        CHECK(RoundCallMs(3, RoundNominalEndMs(2)) == 180000);
        // A late round (a `.dbtest` jump): the next call waits kMinBetweenMs after it, less the lead.
        CHECK(RoundCallMs(1, 70000) == 70000 + Tune::kMinBetweenMs - Tune::kCallLeadMs);
        // Each round's steps: in time order, inside the round, on its beats.
        for (std::uint32_t r = 0; r < kRoundCount; ++r)
        {
            std::uint32_t last = 0;
            CHECK(!RoundSteps(r).empty());
            for (Step const& s : RoundSteps(r))
            {
                CHECK(s.atMs >= last);
                last = s.atMs;
                if (r != 2)
                {
                    CHECK(s.atMs == BeatAtMs(s.beat));
                    CHECK(s.beat >= 1 && s.beat <= Tune::kRoundBeats[r]);
                    CHECK(s.atMs < RoundFixedMs(r));
                }
            }
        }
        CHECK(RoundSteps(4).empty());
        CHECK(BeatAtMs(1) == 0 && BeatAtMs(8) == 17500 && BeatAtMs(12) == 27500);
        // The gains (HM3-HM5) and the calls.
        CHECK(kRoundGains[0] == GK::KING_MOVE_TRIPLE_CHARGE && kRoundGains[1] == GK::KING_MOVE_AFTERSHOCK);
        CHECK(kRoundGains[2] == GK::KING_MOVE_ROYAL_WHIRL && kRoundGains[3] == GK::KING_MOVE_COUNT);
        for (std::uint32_t r = 0; r + 1 < kRoundCount; ++r)
            CHECK(GK::Gainable(kRoundGains[r]));
        CHECK(kRoundCalls[0] == GK::YELL_CHORUSH_ROUND_1 && kRoundCalls[3] == GK::YELL_CHORUSH_ROUND_LAST);
        // Ruling 108: Mortal Strike in a round only in round 3; the Fengus knight's controls in rounds 1 and 4.
        CHECK(!MortalStrikeIn(0) && !MortalStrikeIn(1) && MortalStrikeIn(2) && !MortalStrikeIn(3));
        CHECK(FengusChasesIn(0) && !FengusChasesIn(1) && !FengusChasesIn(2) && FengusChasesIn(3));
    }

    void TestRoundOne()
    {
        // Spec: Mol'dar's lanes on 1, 3, 5; the King's leaps on 2, 4, 6; the Door on 7; the full Stomp on 8.
        std::vector<Step> const lanes = StepsOf(0, Act::MoldarLane);
        CHECK(lanes.size() == 3 && lanes[0].beat == 1 && lanes[1].beat == 3 && lanes[2].beat == 5);
        std::vector<Step> const leaps = StepsOf(0, Act::KingLeap);
        CHECK(leaps.size() == 3 && leaps[0].beat == 2 && leaps[1].beat == 4 && leaps[2].beat == 6);
        std::vector<Step> const door = StepsOf(0, Act::MoldarDoor);
        std::vector<Step> const stomp = StepsOf(0, Act::KingStompLook);
        CHECK(door.size() == 1 && door[0].beat == 7 && stomp.size() == 1 && stomp[0].beat == 8);
        // D10's Door: its Stomp lands kDoorBeatMs after the call: on the King's stomp beat.
        CHECK(door[0].atMs + DireMaulMoldar::Court::kDoorBeatMs == stomp[0].atMs);
        // D12's chases: four of 5 s from beat 1 fill the round's 20 s.
        std::vector<Step> const chase = StepsOf(0, Act::FengusChase);
        CHECK(chase.size() == 1 && chase[0].beat == 1);
        CHECK(DireMaulFengus::CourtTotalMs(DireMaulFengus::Tune::kCourtChases) == RoundFixedMs(0));
        CHECK(DireMaulFengus::Tune::kCourtChases == 4);
        // A lane's run (2 s warning + the charge) fits between lanes two beats apart (the spec's 70 yd worst lane).
        CHECK(DireMaulMoldar::Court::kLaneWarnMs + 1700 <= 2 * Tune::kBeatMs);
    }

    void TestRoundTwo()
    {
        std::vector<Step> const web = StepsOf(1, Act::SlipkikWeb);
        CHECK(web.size() == 1 && web[0].beat == 1 && web[0].moveBeat == 1);
        CHECK(web[0].moveBeat != DireMaulSlipkik::Court::kBeatFinalRound);     // three triangles
        // D13's spring: kSpringMs after the call lands on beat 9.
        CHECK(web[0].atMs + DireMaulSlipkik::Court::kSpringMs == BeatAtMs(9));
        std::vector<Step> const kreeg = StepsOf(1, Act::KreegRound);
        CHECK(kreeg.size() == 1 && kreeg[0].beat == 4 && kreeg[0].moveBeat != DireMaulKreeg::Tune::kCourtBeatThrowOnly);
        // D11's full round: beat 4 to beat 9.
        CHECK(kreeg[0].atMs + DireMaulKreeg::Tune::kCourtRoundMs == BeatAtMs(9));
        // The Yank: the standing line from beat 1, the Yanks on 5 to 8; the last drag lands before the spring.
        std::vector<Step> const line = StepsOf(1, Act::YankLine);
        CHECK(line.size() == 1 && line[0].beat == 1);
        std::vector<Step> const yanks = StepsOf(1, Act::Yank);
        CHECK(yanks.size() == 4);
        for (std::size_t i = 0; i < yanks.size(); ++i)
            CHECK(yanks[i].beat == 5 + i);
        // The last drag starts (and detonates the traps it crosses) before the spring; a long flight may land just
        // after it (35 yd: 19.0 s + 1.27 s), but inside the round, so EndRound never drops a landing.
        CHECK(yanks.back().atMs + Tune::kYankMarkMs < BeatAtMs(9));
        CHECK(yanks.back().atMs + Tune::kYankMarkMs + YankFlightMs(35.f) + Tune::kYankLandSlackMs < RoundFixedMs(1));
        CHECK(Tune::kRoundBeats[1] == 9);
    }

    void TestRoundThreeAndFinal()
    {
        std::vector<Step> const wave = StepsOf(2, Act::KromcrushWave);
        CHECK(wave.size() == 1 && wave[0].atMs == 0 && wave[0].moveBeat == DireMaulKromcrush::Court::kBeatWaveOne);
        CHECK(kRoundThreeWaveTwoBeat == DireMaulKromcrush::Court::kBeatWaveTwo);
        CHECK(DireMaulKromcrush::Court::WaveOf(wave[0].moveBeat).reavers == 3);
        CHECK(DireMaulKromcrush::Court::WaveOf(kRoundThreeWaveTwoBeat).reavers == 5);
        CHECK(Tune::kWaveOneMs == 19500 && Tune::kWaveTwoMs == 29500);

        // The final round: chases and lanes from 1, leaps on 1 and 2, the web on 3 (two triangles, sprung on 11),
        // Kreeg's throw and three Reavers on 5, Triple Charge on 9, the Door on 11 and its Stomp on 12.
        CHECK(StepsOf(3, Act::FengusChase).size() == 1 && StepsOf(3, Act::FengusChase)[0].beat == 1);
        std::vector<Step> const lanes = StepsOf(3, Act::MoldarLane);
        CHECK(lanes.size() == 2 && lanes[0].beat == 1 && lanes[1].beat == 2);
        std::vector<Step> const leaps = StepsOf(3, Act::KingLeap);
        CHECK(leaps.size() == 2 && leaps[0].beat == 1 && leaps[1].beat == 2);
        std::vector<Step> const web = StepsOf(3, Act::SlipkikWeb);
        CHECK(web.size() == 1 && web[0].beat == 3 && web[0].moveBeat == DireMaulSlipkik::Court::kBeatFinalRound);
        CHECK(web[0].atMs + DireMaulSlipkik::Court::kSpringMs == BeatAtMs(11));
        std::vector<Step> const kreeg = StepsOf(3, Act::KreegRound);
        CHECK(kreeg.size() == 1 && kreeg[0].beat == 5 && kreeg[0].moveBeat == DireMaulKreeg::Tune::kCourtBeatThrowOnly);
        std::vector<Step> const reavers = StepsOf(3, Act::KromcrushWave);
        CHECK(reavers.size() == 1 && reavers[0].beat == 5
            && reavers[0].moveBeat == DireMaulKromcrush::Court::kBeatFinalRound);
        CHECK(!DireMaulKromcrush::Court::WaveOf(reavers[0].moveBeat).replay);
        std::vector<Step> const triple = StepsOf(3, Act::KingTriple);
        CHECK(triple.size() == 1 && triple[0].beat == 9);
        std::vector<Step> const door = StepsOf(3, Act::MoldarDoor);
        std::vector<Step> const stomp = StepsOf(3, Act::KingStompLook);
        CHECK(door.size() == 1 && door[0].beat == kFinalDoorBeat && kFinalDoorBeat == 11);
        CHECK(stomp.size() == 1 && stomp[0].beat == 12);
        CHECK(door[0].atMs + DireMaulMoldar::Court::kDoorBeatMs == stomp[0].atMs);
        // No Yank in the final round (round 2's only).
        CHECK(StepsOf(3, Act::Yank).empty() && StepsOf(0, Act::Yank).empty());
        // D12's chases end inside the round; D14's three strikes (12 s from beat 5) too.
        CHECK(DireMaulFengus::CourtTotalMs(DireMaulFengus::Tune::kCourtChases) <= RoundFixedMs(3));
        CHECK(reavers[0].atMs + 12000 <= RoundFixedMs(3));
    }

    // ---- the numbers ------------------------------------------------------------------------------------------------

    void TestNumbers()
    {
        // HM1
        CHECK(Near(Tune::kOutOfBoundsPct, 50.f) && Tune::kOutOfBoundsTickMs == 1000);
        CHECK(Tune::kOutOfBoundsWarnMs >= DireMaulRework::kWarningFloorMs);
        float const farSide = DungeonKit::Distance(GK::kCircleCenter, GK::kHallCenter) + GK::kHallRadiusYd;
        CHECK(Tune::kOutOfBoundsOuterYd > farSide);
        CHECK(Tune::kOutOfBoundsZToleranceYd >= 8.7f);      // the ring's floor climbs 8.7 yd (spec)
        CHECK(!OutOfBounds(GK::kCircleCenter));
        CHECK(!OutOfBounds({ GK::kCircleCenter.x + 34.9f, GK::kCircleCenter.y }));
        CHECK(OutOfBounds({ GK::kCircleCenter.x + 35.1f, GK::kCircleCenter.y }));
        CHECK(Tune::kCheatingGapMs == 10000);
        // HM13: 30% and the 1.5 s line; D13's GS5 drag numbers (SlipkikLogic.h, D13's).
        CHECK(Near(Tune::kYankPct, 30.f) && Tune::kYankMarkMs == 1500);
        CHECK(Tune::kYankMarkMs == DireMaulSlipkik::Tune::kYankMarkMs);
        CHECK(Near(Tune::kYankLandYd, DireMaulSlipkik::Tune::kYankLandYd));
        CHECK(Near(Tune::kYankSpeedXY, DireMaulSlipkik::Tune::kYankSpeedXY));
        CHECK(Near(Tune::kYankLineYd, DireMaulSlipkik::Tune::kYankLineYd));
        CHECK(Near(Tune::kYankStickYd, DireMaulSlipkik::Tune::kYankStickYd));
        CHECK(Tune::kYankRepickMs == DireMaulSlipkik::Tune::kYankRepickMs);
        CHECK(Near(Tune::kYankMaxRangeYd, DireMaulSlipkik::Tune::kYankMaxRangeYd));
        CHECK(Near(Tune::kYankTrapPct, DireMaulSlipkik::Court::kTrapPct));
        // Hard mode at least heroic (shared rule): the Yank against heroic Slip'kik's, health against heroic's, the
        // beat against the heroic tag team's.
        CHECK(Tune::kYankPct >= DireMaulSlipkik::Tune::kYankPct(true));
        CHECK(GK::Tune::kKingHealth(GK::Tier::HardMode) == 460000);
        CHECK(GK::Tune::kKingHealth(GK::Tier::HardMode) >= GK::Tune::kKingHealth(GK::Tier::Heroic));
        CHECK(Near(GK::Tune::kHardModeBeatPct, 90.f) && GK::Tune::kHardModeBeatPct >= GK::Tune::kBeatPct(true));
        CHECK(Tune::kYankTrapPct >= GK::Tune::kBeatPct(true));
    }

    void TestSudden()
    {
        CHECK(Tune::kSuddenDeathSpecMs == 245000 && Tune::kSuddenDeathMs == 245000);     // R15 B
        CHECK(Tune::kSuddenStepMs == 10000 && Near(Tune::kSuddenStepPct, 10.f));
        CHECK(Near(SuddenExtraPct(0), 10.f) && Near(SuddenExtraPct(9999), 10.f));
        CHECK(Near(SuddenExtraPct(10000), 20.f) && Near(SuddenExtraPct(95000), 100.f));
        CHECK(Near(SuddenExtraPct(100000000), float(GK::Tune::kAngerCeilingPct)));
        // The King's multiplier with it (D15's KingDamageMult: anger times Sloshed).
        CHECK(Near(GK::KingDamageMult(SuddenExtraPct(0), 0), 1.1f, 0.001f));
    }

    // ---- rule 18 numbers (R15 B: hard modes are human-only; the bot numbers are reported, not tuned to) -------------

    void TestRule18()
    {
        CHECK(Model::kBotGroupDps == 2775 && Model::kHealth == 460000);
        // The windows before the kill window: 0-20, 40-65, 87.5-115, 164-185 s; less 2 s each: 85.5 s of damage.
        CHECK(Model::kWindows[0].fromMs == 0 && Model::kWindows[0].toMs == 20000);
        CHECK(Model::kWindows[1].fromMs == 40000 && Model::kWindows[1].toMs == 65000);
        CHECK(Model::kWindows[2].fromMs == 87500 && Model::kWindows[2].toMs == 115000);
        CHECK(Model::kWindows[3].fromMs == 164000 && Model::kWindows[3].toMs == 185000);
        CHECK(Model::DamageMsBeforeKillWindow() == 85500);
        std::uint64_t const spec = Model::SpecKillMs();
        std::uint64_t const bots = Model::BotKillNoMarginMs();
        std::uint64_t const margin = Model::BotKillMs();
        std::printf("rule 18: spec group kill %.1f s, bots %.1f s, bots at 85%% %.1f s, sudden %u s (spec %u s)\n",
            double(spec) / 1000.0, double(bots) / 1000.0, double(margin) / 1000.0, Tune::kSuddenDeathMs / 1000,
            Tune::kSuddenDeathSpecMs / 1000);
        // The spec's group kills inside the spec's kill window (215-245 s), about 16 s before sudden death (R15 B).
        CHECK(spec > 215000 && spec < Tune::kSuddenDeathMs);
        CHECK(Tune::kSuddenDeathMs - spec < 20000);
        // Bots would kill about 81 s into sudden death (+90% by then). R15 B accepts it: bots never arm Da Court.
        CHECK(bots > Tune::kSuddenDeathMs + 60000);
        CHECK(bots > 325000 && bots < 328000);
        CHECK(margin > 360000 && margin < 362000);
        CHECK(Tune::kSuddenDeathMs % 5000 == 0);
        // Sudden death starts after the final round's nominal end (the kill window opens first).
        CHECK(Tune::kSuddenDeathMs > RoundNominalEndMs(kRoundCount - 1));
        // Bots by 245 s at 85%: below heroic's health, reported for the record (R15 B).
        std::uint64_t const dmgBy245 = std::uint64_t(Model::kBotGroupDps) * Model::kUptimePct * Model::kMarginPct
            * (Model::DamageMsBeforeKillWindow() + (Tune::kSuddenDeathSpecMs - RoundNominalEndMs(3)
            - Model::kRetargetMs)) / 10000 / 1000;
        CHECK(dmgBy245 < GK::Tune::kKingHealth(GK::Tier::Heroic));
        std::printf("rule 18: bots at 85%% deal %llu by 245 s (heroic health %u)\n",
            static_cast<unsigned long long>(dmgBy245), GK::Tune::kKingHealth(GK::Tier::Heroic));
    }

    // ---- the Yank's geometry and the leap's pick --------------------------------------------------------------------

    void TestYankGeometry()
    {
        Vec2 const king{ 830.f, 480.f };
        Vec2 const far{ 860.f, 480.f };
        Vec2 const land = YankLanding(king, far);
        CHECK(Near(land.x, 832.5f) && Near(land.y, 480.f));
        CHECK(Near(DungeonKit::Distance(king, YankLanding(king, { 830.f, 500.f })), Tune::kYankLandYd));
        CHECK(Near(YankLanding(king, king).x, king.x));
        // Traps on the drag (from the player to the landing), in the order met; a trap off the path is not.
        std::vector<FloorTrap> const traps{ { 1, { 850.f, 480.f }, 4.f }, { 2, { 840.f, 483.5f }, 4.f },
            { 3, { 845.f, 490.f }, 4.f }, { 4, { 870.f, 480.f }, 4.f } };
        std::vector<std::uint32_t> const met = TrapsOnDrag(far, land, traps);
        CHECK(met.size() == 2 && met[0] == 1 && met[1] == 2);
        CHECK(TrapsOnDrag(far, land, {}).empty());
        // A trap the player stands in at the start is on the drag too (within its radius of the path's start).
        std::vector<FloorTrap> const under{ { 7, { 861.f, 481.f }, 4.f } };
        CHECK(TrapsOnDrag(far, land, under).size() == 1);
        CHECK(YankFlightMs(30.f) == 1100 && YankFlightMs(0.f) == 100);
    }

    void TestLeap()
    {
        std::vector<std::size_t> c = LeapCandidates({ false, true, false });
        CHECK(c.size() == 2 && c[0] == 0 && c[1] == 2);
        c = LeapCandidates({ true });
        CHECK(c.size() == 1 && c[0] == 0);     // only the chased one left: he is the pick
        CHECK(LeapCandidates({}).empty());
    }

    // ---- the source -------------------------------------------------------------------------------------------------

    void TestSource()
    {
        std::string const cpp = ReadFile(DireMaulSrc() / "gordok_hard_mode.cpp");
        CHECK(!cpp.empty());
        CHECK(Has(cpp, "void AddSC_gordok_hard_mode()"));
        CHECK(Has(cpp, "DireMaulGordok::RegisterGordokHardMode("));
        CHECK(Has(cpp, "char constexpr kKey[] = \"court\";") && Has(cpp, "DireMaulTest::RegisterBoss(kKey"));
        CHECK(Has(cpp, "!fight.Heroic() || !fight.HardMode()"));
        CHECK(Has(cpp, "RegisterDungeonReworkCreatureAI(npc_dm_court_knight"));
        // The knights: passive, never assisting, unhurt, the Fengus knight's SpellHit forwarded (D12's contract).
        std::size_t const knight = cpp.find("struct npc_dm_court_knight");
        CHECK(knight != std::string::npos);
        std::string const ai = knight == std::string::npos ? std::string() : cpp.substr(knight);
        CHECK(Has(ai, "DireMaulRework::NoAssist(me);") && Has(ai, "REACT_PASSIVE") && Has(ai, "damage = 0;"));
        CHECK(Has(ai, "FengusCourtSpellHit(me, caster, spell)"));
        CHECK(Has(cpp, "d.ignores.emplace_back(entry)") && Has(cpp, "entry != NPC_KNIGHT_FENGUS"));
        // The henchmen's moves through the shared registry, with the knights as owners; every run canceled.
        for (char const* move : { "MOVE_FENGUS_CHASE", "MOVE_MOLDAR_LANE", "MOVE_MOLDAR_DOOR", "MOVE_SLIPKIK_WEB",
                 "MOVE_KREEG_ROUND", "MOVE_KROMCRUSH_ORDERS" })
            CHECK(Has(cpp, move));
        CHECK(Has(cpp, "DireMaulHenchmen::RunHenchmanMove(move, args)"));
        CHECK(Has(cpp, "FengusCourtCancel(c)") && Has(cpp, "SlipkikCourtCancel(c)")
            && Has(cpp, "KromcrushCourtCancel(c)"));
        // The yielded henchmen hidden and shown again.
        CHECK(Has(cpp, "real->SetVisible(false)") && Has(cpp, "real->SetVisible(true)"));
        CHECK(cpp.find("void OnEnd(") < cpp.find("ShowHenchmen(fight);\n            _landings.clear();"));
        // D15's switches: the King untargetable in rounds, his hold, Mortal Strike, the gains, sudden death.
        CHECK(Has(cpp, "fight.SetKingTargetable(false)") && Has(cpp, "fight.SetKingTargetable(true)"));
        CHECK(Has(cpp, "fight.HoldKing(true)") && Has(cpp, "fight.HoldKing(false)"));
        CHECK(Has(cpp, "fight.SetMortalStrike(MortalStrikeIn(_round))"));
        CHECK(Has(cpp, "fight.GainMove(gain)") && Has(cpp, "fight.SetExtraDamagePct(pct)"));
        CHECK(Has(cpp, "fight.Say(DireMaulGordok::YELL_KING_SUDDEN)"));
        CHECK(Has(cpp, "fight.ChoRushSay(kRoundCalls[_round])"));
        CHECK(Has(cpp, "fight.ChoRushSay(DireMaulGordok::YELL_CHORUSH_CHEATING, who)"));
        CHECK(Has(cpp, "DireMaulGordok::KING_MOVE_LEAP_STOMP") && Has(cpp, "DireMaulGordok::KING_MOVE_STOMP_LOOK")
            && Has(cpp, "DireMaulGordok::KING_MOVE_TRIPLE_CHARGE"));
        // The leap spares the chased player (D12's mark).
        CHECK(Has(cpp, "p->HasAura(DireMaulFengus::SPELL_MARK)"));
        // HM1: the burn, the tank included (R2), its OnHit only queues (rule 11).
        CHECK(Has(cpp, ".TankDamage(Tune::kOutOfBoundsPct)") && Has(cpp, ".Tag(kTagOutOfBounds)"));
        std::size_t const onHit = cpp.find(".OnHit([queue](Unit* hit)");
        CHECK(onHit != std::string::npos);
        std::string const hitBody = onHit == std::string::npos ? std::string()
            : cpp.substr(onHit, cpp.find("});", onHit) - onHit);
        CHECK(Has(hitBody, "q->push_back") && !Has(hitBody, "Mechanic::") && !Has(hitBody, "fight."));
        // HM13: BM-D3's clear line, the King's multiplier on the drag, the web's traps detonated.
        CHECK(Has(cpp, "DropSpotRule().ClearLine().KeepFarthest()") && Has(cpp, ".Tag(kTagYank)"));
        CHECK(Has(cpp, ".Tag(kTagYankMark)") && !Has(cpp, "kTagYankCrossed"));    // 632 is the drill's judge
        CHECK(Has(cpp, "fight.KingDamageMult()") && Has(cpp, "SPELL_YANK_HIT"));
        CHECK(Has(cpp, "DireMaulSlipkik::kTagCourtTrap") && Has(cpp, "Mechanic::Detonate(boss"));
        CHECK(Has(cpp, "DireMaulSlipkik::SPELL_ICE_ROOT"));
        // Units through the fight's Summon (D15 despawns them), never a raw summon.
        CHECK(Has(cpp, "fight.Summon(") && !Has(cpp, "SummonCreature(") && !Has(cpp, "SummonGameObject("));
        CHECK(Has(cpp, "fight.Track("));
        // The cooldown API (the upstream SpellHistory change).
        for (char const* api : { "HasSpellCooldown", "AddSpellCooldown", "RemoveSpellCooldown", "ModifySpellCooldown",
                 "GetSpellCooldownDelay", "_AddCreatureSpellCooldown", "RemoveAllSpellCooldown",
                 "ProhibitSpellSchool", "GetSpellCooldownMap", "GetSpellHistory" })
            CHECK(!Has(cpp, api));
        // Loot, the kill slot and the tribute are the instance's (section 3.7): the package never writes them.
        for (char const* write : { "SetData(", "SetBossState(", "DATA_HARD_MODE", "LootMode", "loot", "KilledMonster",
                 "RewardPlayerAndGroupAtEvent", "BOSS_DA_COURT" })
            CHECK(!Has(cpp, write));
        // Wings apart (ruling 12): no East or West state.
        for (char const* other : { "SECTION_EAST", "SECTION_WEST", "Alzzin", "Immolthar", "Prince", "IsHardModePull(" })
            CHECK(!Has(cpp, other));

        // D15's and the henchmen's files are theirs: they name no D15H id.
        for (char const* file : { "boss_king_gordok_rework.cpp", "GordokLogic.h", "GordokFight.h", "HenchmanMoves.h",
                 "boss_guard_moldar_rework.cpp", "kreeg_court_move.cpp", "boss_guard_fengus_rework.cpp",
                 "slipkik_court_move.cpp", "kromcrush_court_move.cpp" })
        {
            std::string const other = ReadFile(DireMaulSrc() / file);
            CHECK(!other.empty());
            CHECK(!Has(other, "#include \"GordokHardModeLogic.h\""));
            CHECK(!Has(other, "NPC_KNIGHT_") && !Has(other, "DireMaulCourt"));
        }
    }
}

int main()
{
    TestIds();
    TestTags();
    TestPosts();
    TestClock();
    TestRoundOne();
    TestRoundTwo();
    TestRoundThreeAndFinal();
    TestNumbers();
    TestSudden();
    TestRule18();
    TestYankGeometry();
    TestLeap();
    TestSource();
    return Report("dire_maul_gordok_hard_mode_test");
}
