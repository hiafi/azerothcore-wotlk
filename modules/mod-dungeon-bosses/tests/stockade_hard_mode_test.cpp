// Host tests for BazilHardModeLogic.h (Stormwind Stockade D6H, Storm the Room): the stream, the duel book and the
// oldest duel, the slack, the perks per living guard, the lieutenants' order and picks, the Stalk's ledger and the Pin,
// the lantern radii and assignment, Lights Out's thresholds, the Flurry's darkening, the dash out of the light and the
// marks on guards (handoff section 5 "stockade_hard_mode_test").
#include "../src/Stockade/BazilHardModeLogic.h"
#include "check.h"
#include <cmath>
#include <vector>

using namespace StockadeStormRoom;
using DungeonKit::Vec2;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIdsAndTexts()
    {
        CHECK(kSpellsStormTheRoom.first == 216930);
        CHECK(kSpellsStormTheRoom.last == 217009);
        CHECK(SPELL_SHIELD_BASH == 216930);
        CHECK(SPELL_SMASH_LAMPS == 216930 + kSpellsUsed - 1);
        CHECK(kSpellsStormTheRoom.Contains(SPELL_SMASH_LAMPS));
        CHECK(!StockadeRework::kSpellsBazil.Contains(SPELL_SHIELD_BASH));
        // Bazil's hard mode lines 14-17 (D6 kept 9-13), the guard band 60-69 (orchestrator)
        CHECK(YELL_STORM_START == 14 && YELL_LIGHTS_OUT == 17);
        CHECK(int(StockadeBazil::YELL_LAST_RALLY) < int(YELL_STORM_START));
        CHECK(GUARD_YELL_HOLD_DOOR == 60 && GUARD_YELL_PINNED == 63);
        // tags: 474 G1's lantern tag, 478 inside the Stockade block and clear of D6's 476 / 477
        CHECK(kTagLantern == 474);
        CHECK(kTagRoomChoke >= 450 && kTagRoomChoke <= 479);
        CHECK(kTagRoomChoke != StockadeBazil::kTagAmbush && kTagRoomChoke != StockadeBazil::kTagGuardMark);
        // the kill order (SP Bots)
        CHECK(kKillRaised > kKillLieutenant);
        CHECK(kKillOldestDuel > kKillMarzon);
        CHECK(kKillMarzon > StockadeBazil::kKillRioter);
        CHECK(kKickExecution > kKickGnaw);
    }

    void TestThresholdsAndNumbers()
    {
        std::vector<float> const t = HealthThresholds();
        CHECK(t.size() == 3);
        CHECK(t[0] == 70.f && t[1] == 40.f && t[2] == 20.f);
        // D6's latch reads them highest first, one each, after the Last Rally's 50%
        StockadeBazil::ThresholdLatch latch;
        latch.Arm(HealthThresholds());
        CHECK(latch.Crossed(71.f).empty());
        CHECK(latch.Crossed(69.f).size() == 1);
        std::vector<float> const both = latch.Crossed(15.f);     // a burst past two thresholds: both, in order
        CHECK(both.size() == 2 && both[0] == 40.f && both[1] == 20.f);
        CHECK(latch.Left() == 0);
        // the spec's numbers (ruling 42, s3.6)
        CHECK(StockadeRework::Health::kStormTheRoom == 375000);
        CHECK(Tune::kLieutenantHealth == 15000);
        CHECK(Tune::kRaisedHealth == 3750);
        CHECK(Tune::kMarzonHealth == 112500);
        CHECK(Tune::kStalkWindow == 11250);
        CHECK(Tune::kHeadsmanShield == 5000);
        CHECK(Tune::kRioterHealth == 7500);
        CHECK(Tune::kGuardDps == 190);
        CHECK(Tune::kBombDamage == 2500);
        CHECK(Tune::kPinnedTakenPct == 50.f);
        CHECK(Tune::kRoomChokePct == 20.f);
        // at least heroic on every value (the mode is HardMode: heroic numbers)
        CHECK(StockadeBazil::HeroicValues(StockadeBazil::Mode::HardMode));
        CHECK(StockadeBazil::Tune::kCloudLifeMs.Get(StockadeBazil::HeroicValues(StockadeBazil::Mode::HardMode)) == 0);
        CHECK(StockadeBazil::Tune::kMarkPct.heroic == 60.f);
    }

    void TestStream()
    {
        CHECK(StreamDueMs(0) == 5000);
        CHECK(StreamDueMs(1) == 10000);
        CHECK(StreamDueMs(11) == 60000);
        CHECK(StreamPerMinute() == 12);
        CHECK(Tune::kStreamDps == 1500);
        // RB-17: a late beat never starves the next (D6's NextDue)
        CHECK(StockadeBazil::NextDue(5000, Tune::kStreamEveryMs, 5200) == 10000);
        CHECK(StockadeBazil::NextDue(5000, Tune::kStreamEveryMs, 20000) == 22500);
        CHECK(Tune::kStreamLiveCeiling >= 30);     // a technical ceiling, far past the 15 places
    }

    void TestDuelsAndSlack()
    {
        using StockadeRework::kMaskAll;
        using StockadeRework::TRIO_HAMHOCK;
        using StockadeRework::TRIO_TARGORR;
        CHECK(DuelCapacityOf(TRIO_HAMHOCK) == 2);
        CHECK(DuelCapacityOf(TRIO_TARGORR) == 1);
        CHECK(DuelPlaces(kMaskAll) == 15);                              // SP: 12 guards, Hamhock's whole, 15 places
        CHECK(DuelPlaces(StockadeRework::TrioMask(TRIO_HAMHOCK)) == 6);
        // 9 guards with Hamhock's trio lost: 9 places (SP "Slack": 9 guards, about 45 s before the first is in danger)
        uint32_t const nine = kMaskAll & ~StockadeRework::TrioMask(TRIO_HAMHOCK);
        CHECK(StockadeRework::RescuedCount(nine) == 9);
        CHECK(DuelPlaces(nine) == 9);
        // 10 with one Hamhock guard: 11 places
        uint32_t const ten = nine | (1u << StockadeRework::HostageBit(TRIO_HAMHOCK, 0));
        CHECK(DuelPlaces(ten) == 11);
        // the places fill one rioter every 5 s: 9 places are full at 45 s, 15 at 75 s (SP "Slack")
        CHECK(StreamDueMs(DuelPlaces(nine) - 1) == 45000);
        CHECK(StreamDueMs(DuelPlaces(kMaskAll) - 1) == 75000);
        CHECK(FirstDuelTimesOutMs() == 35000);

        // The kit's duel book with this mode's numbers: the oldest duel is the bots' target (F46), a Hamhock guard
        // holds two on their own timers, the 30 s kill.
        DungeonKit::DuelBook book(Tune::kDuelMs);
        uint32_t const a = book.Start(1, 101, 5000, DuelCapacityOf(TRIO_TARGORR));
        uint32_t const b = book.Start(2, 102, 10000, DuelCapacityOf(TRIO_HAMHOCK));
        uint32_t const c = book.Start(2, 103, 15000, DuelCapacityOf(TRIO_HAMHOCK));
        CHECK(a && b && c);
        CHECK(!book.Start(1, 104, 16000, DuelCapacityOf(TRIO_TARGORR)));     // a Targorr guard holds one
        CHECK(!book.Start(2, 105, 16000, DuelCapacityOf(TRIO_HAMHOCK)));     // a Hamhock guard two
        CHECK(book.OldestRioter() == 101);
        CHECK(book.LeftMs(a, 25000) == 10000);      // line 61 fires here
        CHECK(book.Expired(34999).empty());
        std::vector<DungeonKit::Duel> const out = book.Expired(35000);
        CHECK(out.size() == 1 && out[0].guard == 1);
        CHECK(book.OldestRioter() == 102);
        CHECK(book.EndByRioter(102).has_value());   // a player kills his rioter: the guard has room again
        CHECK(book.Start(2, 106, 20000, DuelCapacityOf(TRIO_HAMHOCK)) != 0);
        CHECK(book.OldestRioter() == 103);
    }

    void TestPerks()
    {
        PerkClock bash(Tune::kBashPeriodMs);
        CHECK(bash.GapMs(3) == 20000);              // SP: "one trick stopped every 20 sec" with all three
        CHECK(bash.GapMs(2) == 30000);
        CHECK(bash.GapMs(1) == 60000);
        CHECK(!bash.Ready(0, 0));                   // the trio is gone: never
        CHECK(bash.Ready(1000, 3));
        bash.Use(1000);
        CHECK(!bash.Ready(20999, 3));
        CHECK(bash.Ready(21000, 3));
        CHECK(!bash.Ready(21000, 2));               // a guard dies: the perk weakens at once
        CHECK(bash.Ready(31000, 2));
        PerkClock bombs(Tune::kBombPeriodMs);
        CHECK(bombs.GapMs(3) == Tune::kStreamEveryMs);    // Kam's three: a bomb per stream rioter (about 500 a second)
        CHECK(bombs.GapMs(3) * 3 == Tune::kBombPeriodMs);
        PerkClock torch(Tune::kTorchPeriodMs);
        torch.Use(0);
        CHECK(torch.Uses() == 1);
        torch.Reset();
        CHECK(torch.Uses() == 0 && torch.Ready(0, 1));

        // the torch: the (guard, cloud) pair nearest each other
        std::vector<Vec2> const guards{ { 100.f, -110.f }, { 110.f, -100.f } };
        std::vector<StockadeBazil::CloudSpot> const clouds{ { 1, { 104.f, -110.f }, 5.f }, { 2, { 111.f, -101.f },
            5.f } };
        std::optional<TorchPick> const pick = PickTorch(guards, clouds);
        CHECK(pick && pick->guard == 1 && pick->cloudId == 2);
        CHECK(!PickTorch(guards, {}).has_value());

        // the bombs: within 5 yd of the door's entry
        Vec2 const entry = StockadeRework::kRioterEntry.XY();
        CHECK(InBombReach(entry));
        CHECK(InBombReach(DungeonKit::Advance(entry, 1.f, 4.9f)));
        CHECK(!InBombReach(DungeonKit::Advance(entry, 1.f, 5.1f)));
        CHECK(InBombReach(StockadeBazil::RioterSpot(3)));     // a stream rioter as it comes in

        // a guard in a cloud: the look at 7 s, dead at 10 s, the clock restarts out of it
        GuardCloudClock clock;
        CHECK(clock.Update(true, 6999) == CloudStep::Clear);
        CHECK(clock.Update(true, 1) == CloudStep::Choking);
        CHECK(clock.Update(false, 250) == CloudStep::Clear);
        CHECK(clock.InCloudMs() == 0);
        uint32_t steps = 0;
        CloudStep last = CloudStep::Clear;
        while (last != CloudStep::Dead && steps < 100)
        {
            last = clock.Update(true, 250);
            ++steps;
        }
        CHECK(last == CloudStep::Dead && steps == 40);
    }

    void TestLieutenants()
    {
        CHECK(kLieutenants.size() == 4);
        CHECK(kLieutenants[0].entry == StockadeRework::NPC_HEADSMAN && kLieutenants[0].trick == Trick::Execution);
        CHECK(kLieutenants[1].entry == StockadeRework::NPC_BOTTLE_MAN && kLieutenants[1].trick == Trick::Gnaw);
        CHECK(kLieutenants[2].entry == StockadeRework::NPC_SAPPER && kLieutenants[2].trick == Trick::KegSpark);
        CHECK(kLieutenants[3].entry == StockadeRework::NPC_BRUTE && kLieutenants[3].trick == Trick::Toss);
        CHECK(LieutenantIndex(StockadeRework::NPC_SAPPER) == 2u);
        CHECK(!LieutenantIndex(StockadeRework::NPC_MARZON_COPY).has_value());
        CHECK(LieutenantArrivalMs(42000, 0) == 42000);
        CHECK(LieutenantArrivalMs(42000, 3) == 78000);      // the fourth 36 s after 70%
        CHECK(Tune::kTrickEveryMs == 10000);
        // the numbers each trick gets (SP HM5)
        CHECK(Tune::kSingedStampPct > Tune::kStampPct);     // D4: Singed is on
        CHECK(Tune::kKegBlastPct == 60.f && Tune::kKegBlastRadiusYd == 8.f);
        CHECK(Tune::kCatchPct == 25.f && Tune::kDropAllPct == 30.f && Tune::kCatchRadiusYd == 3.f);
        CHECK(Tune::kFlightMs == 3500);
        CHECK(Tune::kBashDelayMs < Tune::kScoopMs);         // a bash still stops a scoop

        // rule 43: an unheld guard first, then the nearest, then the lowest key
        std::vector<VictimCandidate> v{ { 7, 3.f, true }, { 9, 8.f, false }, { 8, 8.f, false }, { 5, 12.f, false } };
        CHECK(PickTrickVictim(v) == 2u);
        v[2].held = true;
        CHECK(PickTrickVictim(v) == 1u);
        for (VictimCandidate& c : v)
            c.held = true;
        CHECK(PickTrickVictim(v) == 0u);                    // all held: the nearest anyway
        CHECK(!PickTrickVictim(std::vector<VictimCandidate>{}).has_value());

        // the Sapper's keg beside the guard, the spark 14 yd off on the floor, never in a prop
        Vec2 const guard{ 98.6f, -116.8f };                 // a door roster spot
        Vec2 const keg = KegSpot(guard);
        CHECK(Near(DungeonKit::Distance(keg, guard), Tune::kKegOffsetYd));
        CHECK(DungeonKit::Distance(keg, StockadeRework::kHamhockHallCenter)
            < DungeonKit::Distance(guard, StockadeRework::kHamhockHallCenter));
        Vec2 const spark = SparkStart(keg);
        CHECK(StockadeBazil::OnHallFloor(spark));
        CHECK(!StockadeRework::InsideProp(spark));
        CHECK(Near(DungeonKit::Distance(spark, keg), Tune::kSparkRunYd));
        // a keg at the far edge still finds a run on the floor
        for (int i = 0; i < 16; ++i)
        {
            Vec2 const edge = DungeonKit::Advance(StockadeRework::kHamhockHallCenter, float(i) * DungeonKit::kTwoPi
                / 16.f, 14.f);
            Vec2 const s = SparkStart(KegSpot(edge));
            CHECK(StockadeBazil::OnHallFloor(s));
            CHECK(DungeonKit::Distance(s, KegSpot(edge)) >= Tune::kSparkRunShortYd - 0.01f);
        }
    }

    void TestStalkAndPin()
    {
        CHECK(!PinnedAtStart(3));
        CHECK(PinnedAtStart(4));
        CHECK(PinnedAtStart(12));

        // broken in time: the guard lives; unpinned, he may leave at once
        StalkWindow w;
        w.Start(100000, false);
        CHECK(w.Running() && !w.Decided(100000));
        w.Add(101000, 6000);
        CHECK(!w.Broken());
        w.Add(105000, 5250);
        CHECK(w.Broken() && w.Dealt() == 11250);
        CHECK(w.Decided(105000) && !w.GuardDies(108000));
        CHECK(w.MayLeave(105000));

        // short: the guard dies at 8 s; hits after the 8 s do not count
        StalkWindow s;
        s.Start(0, false);
        s.Add(7999, 11249);
        CHECK(!s.Broken() && !s.GuardDies(7999));
        CHECK(s.GuardDies(8000));
        s.Add(8000, 10000);
        CHECK(!s.Broken() && s.Dealt() == 11249);
        CHECK(s.MayLeave(8000));

        // pinned: he stays 5 s past the 8 s, broken or not
        StalkWindow p;
        p.Start(0, true);
        p.Add(1000, 20000);
        CHECK(p.Broken() && p.Pinned());
        CHECK(!p.MayLeave(12999));
        CHECK(p.MayLeave(13000));
        p.End();
        CHECK(!p.Running() && !p.Pinned());

        // the guard: clear air required; unheld first; the least recently stalked; the lowest key
        std::vector<StalkCandidate> c{ { 3, false, false, 0 }, { 5, true, true, 0 }, { 6, true, false, 40000 },
            { 4, true, false, 20000 } };
        CHECK(PickStalkGuard(c) == 3u);
        c[3].lastStalkedMs = 0;
        c[2].lastStalkedMs = 0;
        CHECK(PickStalkGuard(c) == 3u);                     // key 4 before key 6
        for (StalkCandidate& x : c)
            x.clearAir = false;
        CHECK(!PickStalkGuard(c).has_value());

        // he stands over the guard toward the center, on the floor
        Vec2 const g{ 100.2f, -113.7f };
        Vec2 const m = MarzonSpot(g);
        CHECK(Near(DungeonKit::Distance(m, g), Tune::kMarzonStandYd));
        CHECK(StockadeBazil::OnHallFloor(m));

        // ruling 42's timeline: a 11,250 window in 8 s is 1,406 a second from the group
        CHECK(Tune::kStalkWindow * 1000 / Tune::kStalkMs == 1406);
    }

    void TestLightsOut()
    {
        using StockadeRework::TRIO_DEXTREN;
        using StockadeRework::TRIO_KAM;
        CHECK(LanternRadiusOf(TRIO_DEXTREN) == 8.f);
        CHECK(LanternRadiusOf(TRIO_KAM) == 5.f);
        CHECK(Tune::kLanternDarkMs == 6000);

        Vec2 const center = StockadeRework::kHamhockHallCenter;
        std::vector<LightCircle> lights{ { { center.x + 6.f, center.y }, 5.f }, { { center.x - 6.f, center.y }, 8.f } };
        CHECK(InAnyLight(lights, { center.x + 6.f, center.y + 4.9f }));
        CHECK(!InAnyLight(lights, { center.x + 6.f, center.y + 5.1f }));
        CHECK(InAnyLight(lights, { center.x - 6.f, center.y + 7.9f }));    // Dextren's 8 yd

        // the Flurry (90 degrees, 8 yd) darkens a lantern it touches: the guard in front, not behind, not past 9 yd
        float const facing = 0.f;   // +x
        Vec2 const apex = center;
        CHECK(FlurryDarkens(apex, facing, 90.f, 8.f, { center.x + 5.f, center.y }));
        CHECK(FlurryDarkens(apex, facing, 90.f, 8.f, { center.x + 8.5f, center.y }));    // the guard's 1 yd reaches it
        CHECK(!FlurryDarkens(apex, facing, 90.f, 8.f, { center.x + 9.5f, center.y }));
        CHECK(!FlurryDarkens(apex, facing, 90.f, 8.f, { center.x - 5.f, center.y }));
        CHECK(!FlurryDarkens(apex, facing, 90.f, 8.f, { center.x, center.y + 6.f }));    // 90 degrees off: outside
        CHECK(FlurryDarkens(apex, facing, 90.f, 8.f, { center.x + 4.f, center.y + 3.5f }));

        // the dash out of the light: the dark spot nearest him on the floor, in front first
        std::optional<Vec2> const open = DarkSpot(center, facing, {});
        CHECK(open && Near(open->x, center.x + 6.f) && Near(open->y, center.y));
        std::vector<LightCircle> const front{ { { center.x + 6.f, center.y }, 5.f } };
        std::optional<Vec2> const side = DarkSpot(center, facing, front);
        CHECK(side.has_value());
        CHECK(!InAnyLight(front, *side) && StockadeBazil::OnHallFloor(*side));
        std::vector<LightCircle> const all{ { center, 20.f } };
        CHECK(!DarkSpot(center, facing, all).has_value());
        // near the wall, never off the floor
        Vec2 const wall = DungeonKit::Advance(center, 0.f, 13.f);
        std::optional<Vec2> const w = DarkSpot(wall, 0.f, {});
        CHECK(w && StockadeBazil::OnHallFloor(*w));

        // the bots' lanterns (KT-S's assigner, s7 #23 A): the tank to the lantern nearest Bazil, melee with him,
        // the rest to their nearest with room (2 per lantern)
        using namespace DungeonKit;
        std::vector<Lantern> const lanterns{
            { 201, { center.x + 6.f, center.y }, LanternRadiusOf(TRIO_KAM), true, 0 },
            { 202, { center.x - 6.f, center.y }, LanternRadiusOf(TRIO_DEXTREN), true, 0 },
            { 203, { center.x, center.y + 9.f }, LanternRadiusOf(TRIO_KAM), true, 0 } };
        std::vector<LanternSeeker> const players{
            { 1, { center.x + 1.f, center.y }, LanternRole::Tank },
            { 2, { center.x + 2.f, center.y }, LanternRole::Melee },
            { 3, { center.x - 5.f, center.y }, LanternRole::Other },
            { 4, { center.x - 5.f, center.y + 1.f }, LanternRole::Other },
            { 5, { center.x - 5.f, center.y + 2.f }, LanternRole::Other } };
        Vec2 const boss{ center.x + 4.f, center.y };
        LanternMap const a = AssignLanterns(players, lanterns, boss, {});
        CHECK(a.at(1) == 201 && a.at(2) == 201);
        CHECK(a.at(3) == 202 && a.at(4) == 202);
        CHECK(a.at(5) != 202);                              // the third goes elsewhere (2 per lantern)
        // a lantern darkened by the Flurry: its players are sent to another
        LanternBook book;
        for (Lantern const& l : lanterns)
            book.Upsert(l.key, l.at, l.radius);
        CHECK(book.Darken(202, 0, Tune::kLanternDarkMs));
        std::vector<Lantern> const usable = book.UsableNow(1000);
        CHECK(usable.size() == 2);
        LanternMap const b = AssignLanterns(players, usable, boss, a);
        CHECK(b.at(3) != 202 && b.at(4) != 202);
        CHECK(book.UsableNow(6000).size() == 3);            // lit again 6 s later
    }

    void TestGuardMarks()
    {
        // SP: the marks reach all five at 100 s (the fifth cast) and spill onto guards from the sixth (120 s)
        CHECK(GuardMarks(4, 5) == 0);
        CHECK(GuardMarks(5, 5) == 1);
        CHECK(GuardMarks(6, 5) == 2);
        CHECK(GuardMarks(8, 5) == 4);                       // four at 180 s
        CHECK(GuardMarks(5, 4) == 2);                       // a dead player: one more on guards
        std::vector<MarkCandidate> const c{ { 9, true, 0 }, { 7, false, 50000 }, { 8, false, 0 }, { 6, false, 0 } };
        std::vector<std::size_t> const two = PickMarkGuards(c, 2);
        CHECK(two.size() == 2 && two[0] == 3 && two[1] == 2);
        std::vector<std::size_t> const all = PickMarkGuards(c, 10);
        CHECK(all.size() == 4 && all.back() == 0);          // the held guard last
    }
}

int main()
{
    TestIdsAndTexts();
    TestThresholdsAndNumbers();
    TestStream();
    TestDuelsAndSlack();
    TestPerks();
    TestLieutenants();
    TestStalkAndPin();
    TestLightsOut();
    TestGuardMarks();
    return Report("stockade_hard_mode_test");
}
