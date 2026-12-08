// Host tests for PrinceLogic.h (Dire Maul D8, Prince Tortheldrin): the spell ids in his slice, the tags, the timers and
// the 1.5 s floor, the finisher sets and their ceiling, the enchant clock (pauses, stacks, the change), the beat rules
// (a whole fight simulated: no finisher in a draught, Counterspell never on a finisher or a draught), the numbers, the
// stream's sources against NAVMESH's bearings, the beam, the stream ledger, the Athenaeum and the rule 18 numbers.
#include "../src/DireMaul/PrinceLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using namespace DireMaulPrince;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    bool Has(std::vector<float> const& v, float b)
    {
        for (float x : v)
            if (Near(x, b))
                return true;
        return false;
    }

    void TestIds()
    {
        CHECK(kSpellsPrince.first == 217780 && kSpellsPrince.last == 217839);
        CHECK(SPELL_ENCHANT_FIRE == 217780 && SPELL_DRAUGHT == 217793 && SPELL_OVERCHARGED == 217798);
        CHECK(SPELL_STREAM_SPOT == kSpellsPrince.first + kSpellsUsed - 1);
        for (std::uint32_t i = 0; i < kSpellsUsed; ++i)
            CHECK(kSpellsPrince.Contains(kSpellsPrince.first + i));
        CHECK(NPC_STREAM_SOURCE == 301675 && NPC_PRINCE == 11486 && kSpawnPrince == 248022);
        CHECK(DireMaulRework::BOSS_PRINCE == 7);
        CHECK(kTextGroups == 9 && YELL_AGGRO == 0 && YELL_DEATH == 8 && EMOTE_ARCANE == 3);
        CHECK(kTagStream == 536 && kTagCounterspell == 537 && kTagFlameSweep == 538 && kTagFrostLance == 539);
        CHECK(kTagArcaneStep == 540 && kTagStreamHit == 541 && kTagCounterHit == 542);
        CHECK(SPELL_DUAL_WIELD == 674 && SPELL_THRASH == 3417);
        CHECK(EnchantAura(Enchant::Fire) == SPELL_ENCHANT_FIRE && EnchantAura(Enchant::Arcane) == SPELL_ENCHANT_ARCANE);
        CHECK(EnchantEmote(Enchant::Frost) == EMOTE_FROST);
        CHECK(NextEnchant(Enchant::Fire) == Enchant::Frost && NextEnchant(Enchant::Frost) == Enchant::Arcane
            && NextEnchant(Enchant::Arcane) == Enchant::Fire);
    }

    void TestTimers()
    {
        CHECK(Tune::kHealth.normal == 230000 && Tune::kHealth.heroic == 460000);
        CHECK(Tune::kEnchantMs == 12000 && Tune::kFinisherGapMs == 1500 && Tune::kFinisherWarnMs == 2000);
        CHECK(Tune::kFinisherWarnMs >= DireMaulRework::kWarningFloorMs);
        CHECK(Tune::kDraughtWarnMs >= DireMaulRework::kWarningFloorMs);
        CHECK(Tune::kCounterCastMs >= DireMaulRework::kWarningFloorMs);
        CHECK(Tune::kDraughtFirstMs == 20000 && Tune::kDraughtEveryMs.normal == 30000
            && Tune::kDraughtEveryMs.heroic == 25000);
        CHECK(Tune::kStreams.normal == 1 && Tune::kStreams.heroic == 2 && Tune::kStreamMs == 8000);
        CHECK(Tune::kStreamHoldMs == 5000 && Near(Tune::kSourceYd, 20.f));
        CHECK(Tune::kOverchargedMs.normal == 45000 && Tune::kOverchargedMs.heroic == 60000);
        CHECK(Tune::kCounterFirstMs == 14000 && Tune::kCounterEveryMs == 20000);
        CHECK(Tune::kCounterLockMs.normal == 4000 && Tune::kCounterLockMs.heroic == 6000);
        // Heroic Overcharged math (SP: 4.8 players): two blockers every 25 s, 60 s each.
        CHECK(Near(2.f * float(Tune::kOverchargedMs.heroic) / float(Tune::kDraughtEveryMs.heroic), 4.8f));
        CHECK(NextDue(20000, 30000, 20000) == 50000);
        CHECK(NextDue(20000, 30000, 46000) == 61000);
    }

    void TestFinisherSets()
    {
        CHECK(FinishersFor(0).n == 1 && !FinishersFor(0).ceilingHit);
        CHECK(FinishersFor(2).n == 3);
        CHECK(FinishersFor(6).n == 7 && !FinishersFor(6).ceilingHit);
        CHECK(FinishersFor(7).n == 7 && FinishersFor(7).ceilingHit);
        CHECK(FinishersFor(500).n == Tune::kFinisherCeiling && FinishersFor(500).ceilingHit);
        CHECK(SetStartMs(1) == 10000 && SetStartMs(3) == 7000 && SetStartMs(7) == 1000);
        // The last finisher of a set lands as the enchant ends.
        for (std::uint32_t n = 1; n <= Tune::kFinisherCeiling; ++n)
            CHECK(SetStartMs(n) + Tune::kFinisherGapMs * (n - 1) + Tune::kFinisherWarnMs == Tune::kEnchantMs);
    }

    void TestEnchantClock()
    {
        EnchantClock c;
        CHECK(c.Tick(20000, false, 0).finishers.empty());     // not started
        c.Start();
        CHECK(c.Current() == Enchant::Fire);
        EnchantClock::Step s = c.Tick(9999, false, 0);
        CHECK(s.finishers.empty() && !s.setStarted && c.MsToSet(0) == 1);
        s = c.Tick(1, false, 0);
        CHECK(s.setStarted && s.finishers.size() == 1 && s.finishers[0] == 0 && c.SetInFlight());
        CHECK(c.MsToSet(0) == 0);
        s = c.Tick(1999, false, 0);
        CHECK(!s.changedTo && c.Current() == Enchant::Fire);
        s = c.Tick(1, false, 0);
        CHECK(s.changedTo && *s.changedTo == Enchant::Frost && c.ElapsedMs() == 0 && !c.SetInFlight());
        CHECK(c.Changes() == 1);
        // A pause stops the enchant time (a draught).
        c.Tick(5000, false, 0);
        c.Tick(10000, true, 0);
        CHECK(c.ElapsedMs() == 5000 && !c.SetInFlight());
        // Two stacks: three finishers 1.5 s apart, the last landing at 12 s.
        s = c.Tick(2000, false, 2);
        CHECK(s.setStarted && s.finishers.size() == 1 && c.SetSize() == 3);
        s = c.Tick(1500, false, 2);
        CHECK(s.finishers.size() == 1 && s.finishers[0] == 1);
        s = c.Tick(1500, false, 5);     // a stack gained mid-set does not grow it
        CHECK(s.finishers.size() == 1 && s.finishers[0] == 2 && c.SetSize() == 3);
        s = c.Tick(1999, false, 5);
        CHECK(!s.changedTo);
        s = c.Tick(1, false, 5);
        CHECK(s.changedTo && *s.changedTo == Enchant::Arcane);
        // Stacks gained while paused past the set start: the set begins at once on resume, the change waits for it.
        c.Tick(9000, false, 0);
        c.Tick(10000, true, 0);
        s = c.Tick(100, false, 4);      // five finishers: start 4,000 < 9,100
        CHECK(s.setStarted && c.SetSize() == 5 && s.finishers.size() == 1);
        for (int i = 0; i < 4; ++i)
            s = c.Tick(1500, false, 4);
        CHECK(c.SetFired() == 5 || !c.SetInFlight());
        s = c.Tick(1999, false, 4);
        CHECK(!s.changedTo);
        s = c.Tick(1, false, 4);
        CHECK(s.changedTo && *s.changedTo == Enchant::Fire);
        // A big tick fires every finisher due in it, in order.
        EnchantClock d;
        d.Start();
        s = d.Tick(20000, false, 2);
        CHECK(s.setStarted && s.finishers.size() == 1);
        s = d.Tick(3000, false, 2);     // a set that began late keeps its 1.5 s spacing from its own start
        CHECK(s.finishers.size() == 2 && s.finishers[1] == 2);
        CHECK(d.ForceChange() == Enchant::Frost && d.ElapsedMs() == 0 && !d.SetInFlight());
    }

    void TestBeatRules()
    {
        CHECK(DraughtMayStart(false, false) && !DraughtMayStart(true, false) && !DraughtMayStart(false, true));
        CHECK(CounterMayStart(false, false, false, 2500, 2500));
        CHECK(!CounterMayStart(false, false, false, 2499, 10000));
        CHECK(!CounterMayStart(false, false, false, 10000, 2499));
        CHECK(!CounterMayStart(true, false, false, 10000, 10000));
        CHECK(!CounterMayStart(false, true, false, 10000, 10000));
        CHECK(!CounterMayStart(false, false, true, 10000, 10000));
    }

    // A whole fight on the beat rules, as the engine runs them (draught, then the enchant clock, then Counterspell,
    // every 100 ms). Every draught lands when `land`; the checks: no finisher starts or lands inside a draught (mark
    // to end), no Counterspell bar overlaps a finisher's warning or a draught, every beat keeps coming.
    struct Window
    {
        std::uint64_t from;
        std::uint64_t to;
    };

    bool Overlaps(Window a, Window b)
    {
        return a.from < b.to && b.from < a.to;
    }

    void SimFight(bool heroic, bool land, std::uint64_t lengthMs)
    {
        std::uint32_t constexpr step = 100;
        EnchantClock clock;
        clock.Start();
        std::uint64_t draughtDue = Tune::kDraughtFirstMs;
        std::uint64_t counterDue = Tune::kCounterFirstMs;
        std::uint64_t draughtEnd = 0;
        std::uint64_t counterEnd = 0;
        bool drinking = false;
        std::uint32_t stacks = 0;
        std::vector<Window> draughts;
        std::vector<Window> finishers;
        std::vector<Window> counters;
        for (std::uint64_t now = step; now <= lengthMs; now += step)
        {
            bool const barBusy = now < counterEnd;
            if (drinking && now >= draughtEnd)
            {
                drinking = false;
                if (land)
                    stacks += Tune::kStreams(heroic);
            }
            if (!drinking && now >= draughtDue && DraughtMayStart(clock.SetInFlight(), barBusy))
            {
                draughtDue = NextDue(draughtDue, Tune::kDraughtEveryMs(heroic), now);
                drinking = true;
                draughtEnd = now + Tune::kDraughtWarnMs + Tune::kStreamMs;
                draughts.push_back({ now, draughtEnd });
            }
            EnchantClock::Step const s = clock.Tick(step, drinking, stacks);
            for (std::uint32_t i = 0; i < s.finishers.size(); ++i)
                finishers.push_back({ now, now + Tune::kFinisherWarnMs });
            std::uint32_t const toDraught = draughtDue > now ? std::uint32_t(draughtDue - now) : 0;
            if (now >= counterDue && CounterMayStart(clock.SetInFlight(), drinking, now < counterEnd,
                clock.MsToSet(stacks), toDraught))
            {
                counterDue = NextDue(counterDue, Tune::kCounterEveryMs, now);
                counterEnd = now + Tune::kCounterCastMs;
                counters.push_back({ now, counterEnd });
            }
        }
        bool noFinisherInDraught = true;
        for (Window f : finishers)
            for (Window d : draughts)
                if (Overlaps(f, d))
                    noFinisherInDraught = false;
        CHECK(noFinisherInDraught);
        bool counterClear = true;
        for (Window c : counters)
        {
            for (Window f : finishers)
                if (Overlaps(c, f))
                    counterClear = false;
            for (Window d : draughts)
                if (Overlaps(c, d))
                    counterClear = false;
        }
        CHECK(counterClear);
        // Every beat keeps coming: a draught about every period, finishers every enchant.
        std::uint64_t const period = Tune::kDraughtEveryMs(heroic);
        CHECK(draughts.size() + 1 >= (lengthMs - Tune::kDraughtFirstMs) / period);
        CHECK(finishers.size() >= 6);
        if (!land)
            CHECK(counters.size() + 4 >= (lengthMs - Tune::kCounterFirstMs) / Tune::kCounterEveryMs);
        else
            CHECK(!counters.empty());
    }

    void TestFightTimeline()
    {
        // The normal opening the report walks: fire's sweep lands at 12 s, Counterspell at 14 s, the draught's mark
        // at 20 s (frost paused at 8 s), the lance at 34 s, the arcane set at 44 s.
        EnchantClock clock;
        clock.Start();
        std::vector<std::uint64_t> fires;
        for (std::uint64_t now = 100; now <= 50000; now += 100)
        {
            bool const drinking = now > 20000 && now <= 30000;
            EnchantClock::Step const s = clock.Tick(100, drinking, 0);
            if (!s.finishers.empty())
                fires.push_back(now);
        }
        CHECK(fires.size() == 3);
        CHECK(fires.size() == 3 && fires[0] == 10000 && fires[1] == 32000 && fires[2] == 44000);
        SimFight(false, false, 300000);
        SimFight(false, true, 300000);
        SimFight(true, false, 300000);
        SimFight(true, true, 300000);
    }

    void TestNumbers()
    {
        CHECK(Near(BorrowedFactor(0), 1.f) && Near(BorrowedFactor(3), 1.45f));
        CHECK(Near(FinisherPct(Enchant::Fire, false, 0), 60.f) && Near(FinisherPct(Enchant::Fire, true, 0), 90.f));
        CHECK(Near(FinisherPct(Enchant::Frost, false, 0), 50.f) && Near(FinisherPct(Enchant::Frost, true, 0), 80.f));
        CHECK(Near(FinisherPct(Enchant::Arcane, false, 0), 60.f) && Near(FinisherPct(Enchant::Arcane, true, 0), 90.f));
        CHECK(Near(FinisherPct(Enchant::Fire, false, 2), 78.f));
        CHECK(Near(CounterPct(false, 0), 30.f) && Near(CounterPct(true, 0), 50.f) && Near(CounterPct(true, 1), 57.5f));
        CHECK(Near(Tune::kStreamPctPerSec(false), 10.f) && Near(Tune::kStreamPctPerSec(true), 15.f));
        CHECK(ShownStacks(3) == 3 && ShownStacks(300) == 255);
        // Lazy play (SP "Checks"): three missed streams (90 s) on normal is 45% more and four finishers a set.
        CHECK(Near(BorrowedFactor(3) - 1.f, 0.45f) && FinishersFor(3).n == 4);
    }

    void TestSources()
    {
        Vec2 const spawn = kSpawn.XY();
        std::vector<float> const valid = SourceBearings(spawn, Tune::kSourceYd);
        // NAVMESH: 46 of 72 from his spawn (this model is a little stricter at the wall's bulge: 45).
        CHECK(valid.size() >= 42 && valid.size() <= 46);
        for (float b : { 0.f, 15.f, 20.f, 165.f, 180.f, 270.f, 345.f })
            CHECK(Has(valid, b));
        for (float b : { 30.f, 45.f, 90.f, 120.f, 150.f })     // the y = 641 wall (NAVMESH: 30 to 120 and 150 fail)
            CHECK(!Has(valid, b));
        std::vector<float> const pairs = OppositePairs(valid);
        // NAVMESH: the pairs hold at 0 to 20 and 160 to 200 (as b and b + 180).
        CHECK(pairs.size() >= 8 && pairs.size() <= 10);
        CHECK(Has(pairs, 0.f) && Has(pairs, 20.f) && Has(pairs, 165.f) && !Has(pairs, 90.f) && !Has(pairs, 25.f));
        for (float b : valid)
        {
            Vec2 const s = AtBearing(spawn, b, Tune::kSourceYd);
            CHECK(SourceSpotClear(s));
            CHECK(PrinceBotArena().Contains(s, kFloorZ));
        }
        // The block and the small holes are never a source.
        CHECK(!SourceSpotClear({ 150.f, 540.f }) && !SourceSpotClear({ 134.6f, 528.7f }));
        CHECK(!SourceSpotClear({ 143.f, 540.f }) && SourceSpotClear({ 140.f, 540.f }));

        // R-1-W m8, PT4 Arcane Step: 1.5 yd short of the player on open floor; the player's own spot when the short
        // point would sit on or against the bookshelf block or in a hole margin.
        Vec2 const open = StepLanding({ 120.f, 600.f }, { 140.f, 600.f });
        CHECK(Near(open.x, 138.5f) && Near(open.y, 600.f));
        Vec2 const blocked = StepLanding({ 130.f, 540.f }, { 164.5f, 540.f });
        CHECK(Near(blocked.x, 164.5f) && Near(blocked.y, 540.f));
        Vec2 const close = StepLanding({ 120.f, 600.f }, { 121.f, 600.f });
        CHECK(Near(close.x, 121.f));

        // Normal: one spot 20 yd out; heroic: two, opposite.
        SourcePick one = PickSources(spawn, 1, [](std::uint32_t) { return 0u; });
        CHECK(one.spots.size() == 1 && Near(one.yd, 20.f) && Near(one.bearing, 0.f));
        CHECK(one.spots.size() == 1 && Near(DungeonKit::Distance(one.spots[0], spawn), 20.f));
        SourcePick two = PickSources(spawn, 2, [](std::uint32_t n) { return n - 1; });
        CHECK(two.spots.size() == 2 && Near(two.bearing, 175.f));
        if (two.spots.size() == 2)
        {
            CHECK(Near(DungeonKit::Distance(two.spots[0], two.spots[1]), 40.f));
            CHECK(SourceSpotClear(two.spots[0]) && SourceSpotClear(two.spots[1]));
        }
        // The engine refusing 20 yd everywhere: the fallback radius.
        SourcePick fb = PickSources(spawn, 1, [](std::uint32_t) { return 0u; },
            [spawn](Vec2 s) { return DungeonKit::Distance(s, spawn) < 18.f; });
        CHECK(fb.spots.size() == 1 && Near(fb.yd, 17.f));
        // Refusing everything: nothing (the engine logs and uses its own fallback).
        CHECK(PickSources(spawn, 2, [](std::uint32_t) { return 0u; }, [](Vec2) { return false; }).spots.empty());
        // Dragged east of the block the heroic pair still exists.
        CHECK(!PickSources({ 175.f, 470.f }, 2, [](std::uint32_t) { return 0u; }).spots.empty());
    }

    void TestBeam()
    {
        Vec2 const boss{ 132.f, 600.f };
        Vec2 const source{ 152.f, 600.f };
        Beam const b = StreamBeam(source, boss);
        CHECK(Near(b.to.x, 135.f) && Near(b.to.y, 600.f));     // 3 yd short of him
        CHECK(InBeam(b, { 145.f, 600.f }, kFloorZ, kFloorZ));
        CHECK(InBeam(b, { 145.f, 601.4f }, kFloorZ, kFloorZ));
        CHECK(!InBeam(b, { 145.f, 601.6f }, kFloorZ, kFloorZ));   // 1.5 yd each side of the line
        CHECK(!InBeam(b, { 133.f, 600.f }, kFloorZ, kFloorZ));    // at his body: not the stream
        CHECK(!InBeam(b, { 145.f, 600.f }, kFloorZ + 6.f, kFloorZ));
        CHECK(InBeam(b, { 152.f, 600.f }, kFloorZ, kFloorZ));     // on the source
        Beam const tiny = StreamBeam(boss, { 133.f, 600.f });
        CHECK(Near(tiny.from.x, tiny.to.x));
    }

    void TestLedger()
    {
        // Nobody: it lands at 8 s.
        StreamLedger none;
        StreamVerdict v = StreamVerdict::Running;
        std::uint32_t polls = 0;
        while (v == StreamVerdict::Running)
        {
            v = none.Poll(Tune::kStreamPollMs, {});
            ++polls;
        }
        CHECK(v == StreamVerdict::Landed && polls == 32 && none.HeldMs() == 0 && none.Thief() == 0);
        // Held from the start: stolen at 5 s.
        StreamLedger held;
        polls = 0;
        v = StreamVerdict::Running;
        while (v == StreamVerdict::Running)
        {
            v = held.Poll(Tune::kStreamPollMs, { 7 });
            ++polls;
        }
        CHECK(v == StreamVerdict::Stolen && polls == 20 && held.Thief() == 7 && held.HeldBy(7) == 5000);
        CHECK(held.Poll(Tune::kStreamPollMs, {}) == StreamVerdict::Stolen);   // a verdict is final
        // Held 5 s in all, not in a row, by two players: stolen; the longer holder is the thief.
        StreamLedger shared;
        for (int i = 0; i < 4; ++i)
            shared.Poll(Tune::kStreamPollMs, {});                              // 1 s empty
        for (int i = 0; i < 8; ++i)
            shared.Poll(Tune::kStreamPollMs, { 3 });                           // 2 s player 3
        for (int i = 0; i < 4; ++i)
            shared.Poll(Tune::kStreamPollMs, {});                              // 1 s empty
        v = StreamVerdict::Running;
        polls = 0;
        while (v == StreamVerdict::Running)
        {
            v = shared.Poll(Tune::kStreamPollMs, { 9 });
            ++polls;
        }
        CHECK(v == StreamVerdict::Stolen && polls == 12 && shared.Thief() == 9 && shared.AgeMs() == 7000);
        // 4.75 s held by 8 s: it lands.
        StreamLedger late;
        for (int i = 0; i < 13; ++i)
            late.Poll(Tune::kStreamPollMs, {});
        v = StreamVerdict::Running;
        while (v == StreamVerdict::Running)
            v = late.Poll(Tune::kStreamPollMs, { 4 });
        CHECK(v == StreamVerdict::Landed && late.HeldMs() == 4750);
        // A tie goes to the one in it last.
        StreamLedger tie;
        for (int i = 0; i < 8; ++i)
            tie.Poll(Tune::kStreamPollMs, { 2 });
        for (int i = 0; i < 8; ++i)
            tie.Poll(Tune::kStreamPollMs, { 5 });
        CHECK(tie.Thief() == 5 && tie.Verdict() == StreamVerdict::Running);
        CHECK(std::string_view(StreamVerdictName(StreamVerdict::Stolen)) == "stolen");
    }

    void TestRoom()
    {
        Arena const leash = PrinceArena();
        Arena const bots = PrinceBotArena();
        Vec2 const spawn = kSpawn.XY();
        CHECK(leash.Contains(spawn, kSpawn.z) && bots.Contains(spawn, kSpawn.z));
        CHECK(!leash.Contains(spawn, -24.6f));                  // the stair up to door 179550
        CHECK(!bots.Contains({ 132.f, 637.f }, kFloorZ));       // within 4 yd of the y = 641 wall
        CHECK(leash.Contains({ 212.f, 415.f }, kFloorZ) && !bots.Contains({ 212.f, 415.f }, kFloorZ));
        // S0's first cut holds it (FloorBounds(slot 7)).
        Arena const s0 = DireMaulRework::ArenaFor(DireMaulRework::BOSS_PRINCE);
        for (Vec2 const p : { Vec2{ 106.2f, 413.2f }, Vec2{ 214.2f, 641.8f } })
            CHECK(s0.Contains(p, kFloorZ));
        // NAVMESH: the sweep (10 yd) and the whirlwind (8 yd) are wholly on floor at his spot; the lance's 30 yd fits
        // north and east.
        CHECK(bots.Contains({ spawn.x + 10.f, spawn.y }, kFloorZ) && bots.Contains({ spawn.x, spawn.y - 30.f },
            kFloorZ));
    }

    // Rule 18 (SP "Tuning starting points"): 2,900 / 4,625 group DPS; the bots bring about half.
    void TestRule18()
    {
        float const normal = NormalSeconds(2900.f);
        float const heroic = HeroicSeconds(4625.f);
        CHECK(normal > 85.f && normal < 88.f);                  // ~86 s
        CHECK(heroic > 96.f && heroic < 99.f);                  // ~98 s
        CHECK(NormalSeconds(1450.f) > 170.f && NormalSeconds(1450.f) < 176.f);         // bots: ~173 s
        CHECK(HeroicSeconds(2312.5f) > 192.f && HeroicSeconds(2312.5f) < 198.f);       // bots: ~195 s
        // Draughts begun by then (each one landed is a stack for good).
        CHECK(DraughtsBy(86.f, false) == 3 && DraughtsBy(173.f, false) == 6);
        CHECK(DraughtsBy(98.f, true) == 4 && DraughtsBy(195.f, true) == 8);
        CHECK(DraughtsBy(19.f, false) == 0);
        // Heroic with every stream missed: two stacks a draught.
        CHECK(NormalSeconds(2900.f, false) > normal);
    }

    // R2 B (user 2026-12-07): Flame Sweep hits the tank too (a plain Cone with the tank row, no Frontal exemption).
    void TestFlameSweepSource()
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "DireMaul"
            / "boss_prince_tortheldrin_rework.cpp");
        std::stringstream text;
        text << in.rdbuf();
        std::string const boss = text.str();
        CHECK(!boss.empty());
        std::size_t const at = boss.find("bool FlameSweep(float pct)");
        CHECK(at != std::string::npos);
        if (at == std::string::npos)
            return;
        std::string const body = boss.substr(at, boss.find("bool FrostLance(", at) - at);
        CHECK(body.find("TankExempt::Yes") == std::string::npos);
        CHECK(body.find(".TankDamage(pct)") != std::string::npos);
    }
}

int main()
{
    TestIds();
    TestTimers();
    TestFinisherSets();
    TestEnchantClock();
    TestBeatRules();
    TestFightTimeline();
    TestNumbers();
    TestSources();
    TestBeam();
    TestLedger();
    TestRoom();
    TestRule18();
    TestFlameSweepSource();
    return Report("dire_maul_prince_test");
}
