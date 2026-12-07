// Host tests for KreegLogic.h (Dire Maul D11, Stomper Kreeg 14322): the spell slice, helpers, mugs, texts and G1-N's
// drill tags; the tuning against the Build spec (docs/dungeons/dire-maul-3-north.md SK1-SK7) and the handoff's digest;
// the rounds (normal one mug, heroic Open Bar, the technical ceiling, the typed rounds); Sloshed and Drunk; the tally
// at 10% (hub ruling 73: a tie is his); the hall's floor against NAVMESH (spawn, tank spot, alcove); the mug ring (s7
// #33 (b): 12 to 18 yd off the tank spot, never in the alcove, widened to 10 to 22 yd); the throw and the Stagger on
// the floor (rule 44); Da Court's round (the throw inside the 34 yd bound, five mugs, the path's legs and beats); the
// file pins (NoAssist, the slot, the arena guard, rule 47, the Yield helper, the move's registration, wings apart).
#include "../src/DireMaul/KreegLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulKreeg;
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

    std::size_t First(std::size_t)
    {
        return 0;
    }

    // A deterministic spread of picks (a linear congruential walk).
    struct Walk
    {
        std::uint32_t state = 12345u;

        std::size_t operator()(std::size_t n)
        {
            state = state * 1103515245u + 12345u;
            return n ? std::size_t((state >> 8) % n) : 0;
        }
    };

    void TestIds()
    {
        CHECK(kSpellSlice.first == 218020 && kSpellSlice.last == 218079);
        CHECK(SPELL_STOMP_HIT == kSpellSlice.first);
        CHECK(SPELL_COURT_WHIRL_LOOK - SPELL_STOMP_HIT + 1 == kSpellCount);
        for (std::uint32_t id = SPELL_STOMP_HIT; id <= SPELL_COURT_WHIRL_LOOK; ++id)
            CHECK(kSpellSlice.Contains(id));
        // D11's creatures 301695-301699 and mugs 301512-301516 (handoff section 3.3).
        CHECK(NPC_FIREWATER_PUDDLE == 301695 && NPC_MUG_DISC == 301696);
        CHECK(GO_MUG_FIRST == 301512 && MugEntry(DRINK_EVERMURKY) == 301516);
        CHECK(MugEntry(DRINK_GROG) == DireMaulRework::GO_KREEG_MUG_FIRST);
        CHECK(MugEntry(DRINK_EVERMURKY) < DireMaulRework::GO_SLIPKIK_TRAP_FIRST);
        // The slot, its section and his favor (S0's contract).
        CHECK(DireMaulRework::NPC_KREEG == 14322);
        CHECK(DireMaulRework::BOSS_KREEG == 10);
        CHECK(DireMaulRework::SectionOf(DireMaulRework::BOSS_KREEG) == DireMaulRework::SECTION_NORTH);
        CHECK(DireMaulRework::FavorOfSlot(DireMaulRework::BOSS_KREEG) == DireMaulRework::FAVOR_KREEG);
        CHECK(DireMaulRework::kYieldChests[DireMaulRework::FAVOR_KREEG] == DireMaulRework::GO_YIELD_CHEST_KREEG);
        // Texts: 0-based as the spec prints them (line 0 stock).
        CHECK(EMOTE_FRENZY_STOCK == 0 && SAY_AGGRO == 1 && SAY_ANOTHER_ROUND == 2 && SAY_KREEGS == 3);
        CHECK(SAY_HEY == 4 && EMOTE_TALLY == 5 && SAY_KREEG_WINS == 6 && SAY_YIELD == 7 && SAY_DEATH == 8);
        // G1-N's tags (STAGE-G1-N-REPORT.md: Kreeg 558-563, 564-567 free for D11; Da Court 629, 630).
        CHECK(TAG_MUG == 558 && TAG_SPIT == 559 && TAG_WHIRLWIND == 560 && TAG_RUM == 561);
        CHECK(TAG_FIREWATER == 562 && TAG_LIT_SPIT == 563 && TAG_FIREWATER_CARRY == 564);
        CHECK(TAG_COURT_MUG == 629 && TAG_COURT_WHIRL == 630);
        for (std::uint32_t tag : kTags)
            CHECK(tag >= 550 && tag <= 639);
        // The drinks, their discs (WP-V's school discs) and names.
        CHECK(kDrinkCount == 5);
        CHECK(kDrinkDiscDisplays[DRINK_GROG] == 90850 && kDrinkDiscDisplays[DRINK_STOUT] == 90872);
        CHECK(kDrinkDiscDisplays[DRINK_RUM] == 90870 && kDrinkDiscDisplays[DRINK_FIREWATER] == 90874);
        CHECK(kDrinkDiscDisplays[DRINK_EVERMURKY] == 90927);
        CHECK(std::string(kDrinkNames[DRINK_STOUT]) == "Kreeg's Stout Beatdown");
    }

    void TestTuning()
    {
        // SK1
        CHECK(Tune::kRoundFirstMs == 8000 && Tune::RoundEveryMs(false) == 12000 && Tune::RoundEveryMs(true) == 15000);
        CHECK(Tune::kStompRadiusYd == 8.f && Tune::kStompThrowYd == 10.f);
        CHECK(Tune::StompPct(false) == 15.f && Tune::StompPct(true) == 25.f);
        CHECK(Tune::kRumStompRadiusYd == 16.f && Tune::kRumStompPct == 50.f);
        // SK2
        CHECK(Tune::kMugLifeMs == 5000 && Tune::kMugRingMinYd == 12.f && Tune::kMugRingMaxYd == 18.f);
        CHECK(Tune::kMugRingWideMinYd == 10.f && Tune::kMugRingWideMaxYd == 22.f);
        CHECK(Tune::kDrunkMs == 40000 && Tune::kDrunkPctPerStack == 10.f && Tune::kSloshedPctPerStack == 15.f);
        // SK4
        CHECK(Tune::kSpitFirstMs == 14000 && Tune::kSpitEveryMs == 18000 && Tune::kSpitCastMs == 2000);
        CHECK(Tune::kSpitLengthYd == 15.f && Tune::SpitPct(false) == 50.f && Tune::SpitPct(true) == 70.f);
        CHECK(Tune::kLitSpitPct == 90.f && Tune::kLitBurnMs == 10000);
        // SK5
        CHECK(Tune::kWhirlFirstMs == 20000 && Tune::kWhirlEveryMs == 20000 && Tune::kWhirlCastMs == 3000);
        CHECK(Tune::WhirlPct(false) == 60.f && Tune::WhirlPct(true) == 80.f);
        // SK6, SK7
        CHECK(Tune::kStaggerStacks == 3 && Tune::kStaggerEveryMs == 8000 && Tune::kStaggerYd == 5.f);
        CHECK(Tune::kContestPct == 10.f);
        // SK3 heroic drinks
        CHECK(Tune::kRumFuseMs == 4000 && Tune::kRumRadiusYd == 8.f && Tune::kRumPct == 70.f);
        CHECK(Tune::kFirewaterRadiusYd == 6.f && Tune::kFirewaterMs == 20000 && Tune::kFirewaterPct == 20.f);
        CHECK(Tune::kEvermurkyMs == 15000 && Tune::kEvermurkyHealingPct == 50.f && Tune::kEvermurkyHealPct == 5.f);
        // Rule 53: every warning at least 1.5 s; a normal failure at 50% or more.
        CHECK(Tune::kSpitCastMs >= Tune::kWarningFloorMs && Tune::kWhirlCastMs >= Tune::kWarningFloorMs);
        CHECK(Tune::kRumFuseMs >= Tune::kWarningFloorMs && Tune::kFirewaterCarryMs >= Tune::kWarningFloorMs);
        CHECK(Tune::SpitPct(false) >= 50.f && Tune::WhirlPct(false) >= 50.f);
        // Da Court HM12: a beat that hits is 90%; at or above heroic's 80% (the hard mode rule).
        CHECK(Tune::kCourtWhirlPctHardMode == 90.f && Tune::kCourtWhirlPctHardMode >= Tune::WhirlPct(true));
        CHECK(Tune::kCourtWhirlYd == 8.f && Tune::kCourtMugs == 5 && Tune::kCourtThrowYd == 10.f);
        CHECK(Tune::kCourtBeatMs == 2500 && Tune::kCourtRoundMs == 12500);
        CHECK(Tune::kCourtBoundYd < Tune::kCourtRadiusYd);
        // Idle emotes (stock row 0's lists).
        CHECK(Tune::kIdleEmoteStates[0] == 10 && Tune::kIdleEmoteStates[1] == 12 && Tune::kIdleEmoteStates[2] == 64);
    }

    void TestRounds()
    {
        // Normal: one mug a round, every 12 s from 8 s; about five in a 65 s fight (the spec's "about five mugs").
        CHECK(RoundMugCount(false, 0) == 1 && RoundMugCount(false, 7) == 1);
        CHECK(RoundStartMs(false, 0) == 8000 && RoundStartMs(false, 4) == 56000);
        std::uint32_t rounds = 0;
        while (RoundStartMs(false, rounds) <= 65000)
            ++rounds;
        CHECK(rounds == 5);
        // Heroic Open Bar: one more each round; five rounds in a 70 s fight are 15 mugs (the spec).
        std::uint32_t mugs = 0;
        for (std::uint32_t i = 0; i < 5; ++i)
            mugs += RoundMugCount(true, i);
        CHECK(mugs == 15);
        CHECK(RoundStartMs(true, 4) == 68000);
        // The Hard Stuff: typed from the second heroic round.
        CHECK(!RoundIsTyped(true, 0) && RoundIsTyped(true, 1) && !RoundIsTyped(false, 3));
        CHECK(PickDrink(false, Walk()) == DRINK_GROG);
        Walk walk;
        bool seen[kDrinkCount] = {};
        for (int i = 0; i < 200; ++i)
            seen[PickDrink(true, std::ref(walk))] = true;
        for (bool s : seen)
            CHECK(s);
        // The technical ceiling (rule 48): logged, not a design cap below it.
        CHECK(RoundMugCount(true, 10) == 11 && !MugCeilingReached(true, 10));
        CHECK(RoundMugCount(true, 11) == Tune::kMugCeiling && MugCeilingReached(true, 11));
        CHECK(RoundMugCount(true, 40) == Tune::kMugCeiling);
        CHECK(!MugCeilingReached(false, 40));
        // Stout: two stacks either way.
        CHECK(StacksOf(DRINK_STOUT) == 2 && StacksOf(DRINK_GROG) == 1 && StacksOf(DRINK_RUM) == 1);
        // NextDue never starves (rule 11).
        CHECK(NextDue(8000, 12000, 8000) == 20000);
        CHECK(NextDue(8000, 12000, 30000) == 36000);
    }

    void TestStacks()
    {
        // Five mugs left to him: 75% more damage and a 13 yd Whirlwind (the spec's "lazy play").
        CHECK(Near(DamageMult(5), 1.75f) && Near(WhirlRadius(5), 13.f));
        CHECK(Near(WhirlRadius(0), 8.f) && Near(DamageMult(0), 1.f));
        CHECK(!WhirlCeilingReached(31) && WhirlCeilingReached(32) && Near(WhirlRadius(60), Tune::kWhirlCeilingYd));
        // Drunk: 10% a stack (three mugs to one player: 30% off and a Stagger).
        CHECK(Near(DrunkOutput(1), 0.9f) && Near(DrunkOutput(3), 0.7f) && Near(DrunkOutput(12), 0.f));
        CHECK(3 >= Tune::kStaggerStacks);
    }

    void TestContest()
    {
        CHECK(DecideContest(3, 2) == ContestVerdict::Yield);
        CHECK(DecideContest(2, 2) == ContestVerdict::KreegWins);       // a tie is his
        CHECK(DecideContest(0, 0) == ContestVerdict::KreegWins);
        CHECK(DecideContest(1, 4) == ContestVerdict::KreegWins);
        CHECK(DecideContest(8, 7) == ContestVerdict::Yield);           // heroic: eight of fifteen
        CHECK(ContestDue(10.f) && ContestDue(3.f) && !ContestDue(10.5f));
        Tally t;
        t.Count(true);
        t.Count(true);
        t.Count(false);
        CHECK(t.players == 2 && t.kreeg == 1);
    }

    void TestFloor()
    {
        // NAVMESH North 2: he spawns in the alcove; the tank spot is 15 yd out in the hall (clearance 18.2).
        CHECK(InFloor(kSpawn) && !InHallProper(kSpawn));
        CHECK(InFloor(kTankSpot) && InHallProper(kTankSpot));
        CHECK(Near(Distance(kSpawn, kTankSpot), 19.2f, 0.1f));
        CHECK(Near(kTankSpot.x, kAlcoveMouthX - 14.5f, 0.01f));
        CHECK(InFloorBand(-2.5f) && !InFloorBand(-8.f) && !InFloorBand(2.f));
        // The side branch's open drops (x 384..440 at y 93..149) and the next alcove south are off the fight's floor.
        CHECK(!InFloor({ 420.f, 120.f }) && !InFloor({ 492.f, 40.f }) && !InFloor({ 470.f, 20.f }));
        CHECK(KreegFloorArena().Contains(kTankSpot, -2.5f) && !KreegFloorArena().Contains(kTankSpot, 5.f));
        // The ring's anchor: him in the hall, the tank spot when he is in his alcove.
        CHECK(Near(MugAnchor(kSpawn).x, kTankSpot.x) && Near(MugAnchor(kSpawn).y, kTankSpot.y));
        Vec2 const tanked{ 468.f, 110.f };
        CHECK(Near(MugAnchor(tanked).x, tanked.x) && Near(MugAnchor(tanked).y, tanked.y));
    }

    void TestMugRing()
    {
        // The ring at the tank spot: 12 to 18 yd, hall floor only, never in the alcove, 5 yd apart.
        Walk walk;
        for (std::uint32_t count : { 1u, 2u, 5u, 8u })
        {
            MugPlan const plan = PlaceMugs(kTankSpot, count, std::ref(walk));
            CHECK(plan.spots.size() == count && plan.shortBy == 0 && !plan.widened);
            for (std::size_t i = 0; i < plan.spots.size(); ++i)
            {
                Vec2 const p = plan.spots[i];
                float const d = Distance(kTankSpot, p);
                CHECK(d >= Tune::kMugRingMinYd - 0.01f && d <= Tune::kMugRingMaxYd + 0.01f);
                CHECK(InHallInset(p, Tune::kMugEdgeInsetYd) && p.x <= kAlcoveMouthX - Tune::kMugEdgeInsetYd);
                for (std::size_t j = i + 1; j < plan.spots.size(); ++j)
                    CHECK(Distance(p, plan.spots[j]) >= Tune::kMugSpacingYd - 0.01f);
            }
        }
        // The technical ceiling's twelve fit at the tank spot (widened if needed, never short).
        MugPlan const many = PlaceMugs(kTankSpot, Tune::kMugCeiling, std::ref(walk));
        CHECK(many.spots.size() == Tune::kMugCeiling && many.shortBy == 0);
        for (Vec2 const& p : many.spots)
        {
            float const d = Distance(kTankSpot, p);
            CHECK(d >= Tune::kMugRingWideMinYd - 0.01f && d <= Tune::kMugRingWideMaxYd + 0.01f);
        }
        // Tanked into a corner of the hall: fewer ring spots; the wide ring takes the rest (s7 #33 (b)).
        Vec2 const corner{ 452.f, 130.f };
        MugPlan const tight = PlaceMugs(MugAnchor(corner), 5, First);
        CHECK(tight.spots.size() + tight.shortBy == 5);
        for (Vec2 const& p : tight.spots)
            CHECK(InHallInset(p, Tune::kMugEdgeInsetYd));
        // The pick is deterministic for a fixed walk.
        MugPlan const a = PlaceMugs(kTankSpot, 3, First);
        MugPlan const b = PlaceMugs(kTankSpot, 3, First);
        CHECK(a.spots.size() == b.spots.size() && Near(a.spots[0].x, b.spots[0].x) && Near(a.spots[0].y,
            b.spots[0].y));
    }

    void TestThrows()
    {
        // Into the alcove from the hall: room for the whole 10 yd (the alcove is 11 deep).
        CHECK(Near(ThrowOnFloor({ 480.f, 97.4f }, 0.f, 10.f), 10.f));
        // At the hall's east wall south of the alcove: shortened to the edge less 1 yd.
        CHECK(Near(ThrowOnFloor({ 484.f, 60.f }, 0.f, 10.f), 1.5f, 0.05f));
        // At the alcove's back wall (his spawn, thrown north): 6.3 - 1 yd.
        CHECK(Near(ThrowOnFloor(kSpawn, 0.f, 10.f), 5.3f, 0.05f));
        // Off the floor: no throw.
        CHECK(ThrowOnFloor({ 420.f, 120.f }, 0.f, 10.f) == 0.f);
        // The Stagger: full 5 yd in the open hall; shortened or another bearing near a wall; none off the floor.
        std::optional<Lurch> const open = StaggerLurch(kTankSpot, First);
        CHECK(open && Near(open->distance, Tune::kStaggerYd));
        Walk walk;
        for (int i = 0; i < 50; ++i)
        {
            std::optional<Lurch> const l = StaggerLurch({ 451.f, 49.f }, std::ref(walk));
            CHECK(l.has_value());
            if (l)
            {
                Vec2 const land = DungeonKit::Advance({ 451.f, 49.f }, l->bearing, l->distance);
                CHECK(InFloor(land));
            }
        }
        CHECK(!StaggerLurch({ 420.f, 120.f }, First));
    }

    void TestCourt()
    {
        Vec2 const center{ 836.f, 483.f };
        // The throw: 10 yd out, shortened inside the 34 yd bound (less 1 yd).
        CHECK(Near(CourtThrowYd(center, { 846.f, 483.f }), 10.f));
        CHECK(Near(CourtThrowYd(center, { 866.f, 483.f }), 3.f));
        CHECK(CourtThrowYd(center, { 870.f, 483.f }) == 0.f);
        // Five mugs, 4 to 28 yd out, 6 yd apart.
        Walk walk;
        for (int run = 0; run < 20; ++run)
        {
            std::vector<Vec2> const mugs = CourtMugSpots(center, Tune::kCourtMugs, std::ref(walk));
            CHECK(mugs.size() == Tune::kCourtMugs);
            for (std::size_t i = 0; i < mugs.size(); ++i)
            {
                float const d = Distance(center, mugs[i]);
                CHECK(d >= Tune::kCourtMugMinYd - 0.01f && d <= Tune::kCourtMugMaxYd + 0.01f);
                for (std::size_t j = i + 1; j < mugs.size(); ++j)
                    CHECK(Distance(mugs[i], mugs[j]) >= Tune::kCourtMugSpacingYd - 0.01f);
            }
        }
        // The path from his post on the edge: pulled to 26 yd, then four 14 yd legs inside 26 yd.
        for (int run = 0; run < 50; ++run)
        {
            Vec2 const post = DungeonKit::Advance(center, float(run) * 0.37f, Tune::kCourtRadiusYd);
            std::vector<Vec2> const path = CourtPath(center, post, std::ref(walk));
            CHECK(path.size() == Tune::kCourtPathLegs + 1);
            CHECK(Near(Distance(center, path[0]), Tune::kCourtPathMaxYd, 0.05f));
            for (std::size_t k = 1; k < path.size(); ++k)
            {
                CHECK(Near(Distance(path[k - 1], path[k]), Tune::kCourtLegYd, 0.05f));
                CHECK(Distance(center, path[k]) <= Tune::kCourtPathMaxYd + 0.05f);
                // The 8 yd spin stays inside the circle.
                CHECK(Distance(center, path[k]) + Tune::kCourtWhirlYd <= Tune::kCourtRadiusYd);
            }
        }
        // The beats: the path shown at the throw (beat 4), walked beats 5 to 8, the mugs judged at beat 9.
        CHECK(CourtLegStartMs(0) == 2500 && CourtLegStartMs(3) == 10000);
        CHECK(CourtLegStartMs(3) + Tune::kCourtBeatMs == Tune::kCourtRoundMs);
        CHECK(Near(Tune::CourtLegSpeed(), 5.6f));
        CHECK(Tune::kCourtBeatThrowOnly == 5);
    }

    void TestFilePins()
    {
        std::string const boss = ReadSource("boss_stomper_kreeg_rework.cpp");
        std::string const court = ReadSource("kreeg_court_move.cpp");
        CHECK(!boss.empty() && !court.empty());
        CHECK(Contains(boss, "DireMaulRework::NoAssist(me);"));
        CHECK(Contains(boss, "BossAI(creature, BOSS_KREEG)"));
        CHECK(Contains(boss, "ArenaFor(BOSS_KREEG), LeashOptions(kKey)"));
        CHECK(Contains(boss, "SetFullHealth()"));                       // rule 47
        CHECK(Contains(boss, "OnBossPull(me, kKey"));
        CHECK(Contains(boss, "Yield(me, BOSS_KREEG, spec)"));           // rule 58: the KT-DM helper only
        CHECK(Contains(boss, "YieldedTick(me)"));
        CHECK(!Contains(boss, "UpdateEncounterState"));                 // the instance credits a yield
        CHECK(!Contains(boss, "SetHardModeLoot"));                      // rule 1: never his
        CHECK(!Contains(boss, "SummonGameObject(DireMaulRework::GO_YIELD_CHEST"));
        CHECK(Contains(boss, "void AddSC_boss_stomper_kreeg_rework()"));
        CHECK(Contains(boss, "DireMaulTest::RegisterBoss(\"kreeg\""));
        CHECK(Contains(boss, "RegisterKreegCourtMove();"));
        CHECK(Contains(court, "RegisterHenchmanMove(DireMaulHenchmen::MOVE_KREEG_ROUND, KreegRound)"));
        // Wings apart (ruling 12): neither file reads instance data (the King's guid is the North's own).
        CHECK(!Contains(boss, "instance->GetData(") && !Contains(court, "GetData("));
        CHECK(!Contains(court, "BOSS_ALZZIN") && !Contains(court, "BOSS_IMMOLTHAR"));
        // The upstream SpellHistory port: no removed cooldown API in either file.
        for (char const* api : { "HasSpellCooldown", "AddSpellCooldown", "RemoveSpellCooldown", "ModifySpellCooldown",
                 "GetSpellCooldownDelay", "_AddCreatureSpellCooldown", "RemoveAllSpellCooldown",
                 "ProhibitSpellSchool", "GetSpellCooldownMap" })
        {
            CHECK(!Contains(boss, api));
            CHECK(!Contains(court, api));
        }
        // The S0 list names this file.
        bool listed = false;
        for (char const* f : DireMaulRework::kBossFiles)
            listed = listed || std::string(f) == "boss_stomper_kreeg_rework.cpp";
        CHECK(listed);
    }
}

int main()
{
    TestIds();
    TestTuning();
    TestRounds();
    TestStacks();
    TestContest();
    TestFloor();
    TestMugRing();
    TestThrows();
    TestCourt();
    TestFilePins();
    return Report("dire_maul_kreeg_test");
}
