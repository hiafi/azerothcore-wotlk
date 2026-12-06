// Host tests for JeklikHardModeLogic.h (Zul'Gurub D1H, The low flight): the slots, key and slice against
// ZulGurubRework.h, the spell ids, "hard mode at least heroic" on every value the hard mode sets, the low flight's
// clock (one mechanic at a time, the 8 s Dives, the 30 s Shrieks, a Snatch after every third Dive: rule 30's beats),
// the rider cap (rule 26), the lanes (rule 19) and the lasting fire counts (rule 15).
#include "../src/ZulGurub/JeklikHardModeLogic.h"
#include "check.h"
#include <cmath>
#include <cstring>
#include <set>
#include <vector>

using namespace ZulGurubRework;
using namespace ZgJeklikHardMode;

namespace
{
    namespace D1 = ZgJeklik::Tune;

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIds()
    {
        CHECK(kBossSlot == DATA_JEKLIK);
        CHECK(kKillSlot == HardModeKillSlot(DATA_JEKLIK));
        CHECK(IsHardModeKillSlot(kKillSlot));
        CHECK(HardModeBoss(kKillSlot) == DATA_JEKLIK);
        CHECK(std::strcmp(kKey, kHardModeKeys[kKillSlot - kHardModeSlotBase]) == 0);
        CHECK(kSpellSlice.first == 215470u && kSpellSlice.last == 215499u);
        std::set<std::uint32_t> seen;
        for (std::uint32_t id : kSpells)
        {
            CHECK(kSpellSlice.Contains(id));
            CHECK(!ZgJeklik::kSpellSlice.Contains(id));
            CHECK(seen.insert(id).second);
        }
        // Contiguous from the slice's start: the DT file declares exactly these.
        CHECK(*seen.begin() == kSpellSlice.first && *seen.rbegin() == kSpellSlice.first + kSpells.size() - 1);
        // D1H mints no creature: D1's range keeps its top free.
        CHECK(ZgJeklik::kFirstHardModeCreature == 301404u);
        CHECK(ZgJeklik::SAY_LOW_FLIGHT == 10);
    }

    // Hard mode at least heroic on every value (mem: hard mode >= heroic; HANDOFF section 3.6). Rulings 31 and 36 set
    // the low flight's own shapes (a 20 yd lane every 8 s replaces the 60 yd runs): checked as rulings, not as >=.
    void TestAtLeastHeroic()
    {
        CHECK(ZgJeklik::kHardModeHealthPerPlayer > ZgJeklik::kHeroicHealthPerPlayer);
        CHECK(ZgJeklik::kHardModeHealthPerPlayer == 320000u);
        CHECK(Tune::kFireLifeMs == 300000u);
        CHECK(Tune::kFireLifeMs > D1::kFireLifeMs);
        CHECK(Tune::kWakeLifeMs >= D1::kWakeMs);
        // GAP-1 (ruling 2 A): the low flight's fire 60 s (was forever), the heroic's 45 s and more; at most 225 burn.
        CHECK(Tune::kLowFlightFireLifeMs == 60000u);
        CHECK(Tune::kLowFlightFireLifeMs > D1::kFireLifeMs);
        CHECK(Tune::kLowFlightMaxFirePatches == 225u);
        CHECK(Tune::kLowFlightMaxFirePatches > D1::kMaxFirePatches);
        // The caps never put out a patch younger than the heroic's 45 s: before the threshold the heroic's most riders
        // at 40 (8 + 6) drop at most 140 in any 45 s (D1's test), under 150; in the low flight the most (8 + 6 + 6
        // joins, all at 4 s) drop 20 x 11 = 220 in 45 s, under 225.
        std::uint32_t const maxRiders = ZgJeklik::AirRiders(ZgJeklik::PerK(40, D1::kRidersPerK), 100)
            + Tune::kMaxRiderJoins;
        CHECK(maxRiders == 20u);
        CHECK(maxRiders * (D1::kFireLifeMs / Tune::kRiderPaceMs) <= Tune::kLowFlightMaxFirePatches);
        // Every low flight patch keeps its look and its ring (D1's look cap and the map's 300 rings, with the low
        // flight's wake: two 20 yd lanes of 5 circles and 3 looks each, at most two Dives live in 15 s).
        CHECK(Tune::kLowFlightMaxFirePatches + 2u * 2u * 5u <= D1::kMapRingBudget);
        CHECK(Tune::kLowFlightMaxFirePatches + 2u * 2u * 3u <= D1::kMaxFireLooks);
        CHECK(Near(Tune::kThresholdPct, 30.f));
        // The Snatch: the full time, never dropped, double damage, and no rule shorter than the heroic's.
        CHECK(Tune::kSnatchMs >= D1::kSnatchMaxMs);
        CHECK(Tune::kSnatchDropPct == 0.f);
        CHECK(ZgJeklik::SnatchDrops(1000000, 1000, Tune::kSnatchDropPct) == false);
        CHECK(Near(Tune::kSnatchDamageTakenPct, 200.f));
        // Every rider at the air pace (the heroic's ground pace is half).
        CHECK(Tune::kRiderPaceMs == D1::kBombEveryAirMs);
        CHECK(Tune::kRiderPaceMs <= D1::kBombEveryGroundMs);
        // A Shriek and pack every 30 s against the heroic's one per 80 s cycle.
        CHECK(Tune::kShriekEveryMs < D1::kGroundMs + D1::kHeroicAirMs);
        // Snatches come every third Dive against the heroic's one per run of 3 or more.
        CHECK(Tune::kDivesPerSnatch <= D1::kFirstDives);
        // Rulings 36: the lane and the period.
        CHECK(Near(Tune::kLaneLengthYd, 20.f));
        CHECK(Tune::kDiveEveryMs == 8000u);
        // Head height: melee reach her; the wheel-up reaches D1's hover height.
        CHECK(Tune::kHeadHeightYd <= 3.f);
        CHECK(Near(Tune::kRiseYd, D1::kHoverHeightYd));
        CHECK(Tune::kRiseMinYd > 10.f && Tune::kRiseMinYd <= Tune::kRiseYd);
        // The wheel-up, the warning and the strike fit inside the period.
        float const riseMs = 1000.f * (Tune::kRiseYd - Tune::kHeadHeightYd) / Tune::kRiseSpeed;
        float const strikeMs = 1000.f * Tune::kLaneLengthYd / D1::kDiveSpeed;
        CHECK(riseMs <= float(Tune::kRiseTimeoutMs));
        CHECK(float(Tune::kRiseTimeoutMs) + float(D1::kDiveWarnMs + D1::kSonicBoomDelayMs) + strikeMs
            < float(Tune::kDiveEveryMs));
    }

    void TestRiders()
    {
        CHECK(RidersAfterShriek(6, 0) == 7);
        CHECK(RidersAfterShriek(6, Tune::kMaxRiderJoins - 1) == 7);
        CHECK(RidersAfterShriek(6, Tune::kMaxRiderJoins) == 6);
        std::uint32_t riders = 4;
        std::uint32_t joined = 0;
        for (int i = 0; i < 20; ++i)
        {
            std::uint32_t const next = RidersAfterShriek(riders, joined);
            if (next > riders)
                ++joined;
            riders = next;
        }
        CHECK(riders == 4 + Tune::kMaxRiderJoins);
        CHECK(joined == Tune::kMaxRiderJoins);
        // The pack cap (rule 26): three packs' worth alive stops the next pack (10 a pack at 20 players).
        std::uint32_t const pack20 = ZgJeklik::PerK(20, D1::kBatsPerK);
        CHECK(pack20 == 10);
        CHECK(PackAllowed(0, pack20));
        CHECK(PackAllowed(29, pack20));
        CHECK(!PackAllowed(30, pack20));
        CHECK(PackAllowed(Tune::kMaxLivePacks - 1, 0));     // a zero pack size counts as one bat
        CHECK(!PackAllowed(Tune::kMaxLivePacks, 0));
    }

    void TestLanes()
    {
        Point2 const center{ 0.f, 0.f };
        float const radius = ZgJeklik::Tune::kArenaRadiusYd;
        // Toward a player: 20 yd whatever the player's distance (past a close one).
        ZgJeklik::Lane const a = ZgJeklik::LaneToward({ 0.f, 0.f }, { 5.f, 0.f }, Tune::kLaneLengthYd);
        CHECK(Near(a.to.x, 20.f) && Near(a.to.y, 0.f));
        CHECK(LaneFits(a, center, radius));
        // A far end past the margin is refused.
        ZgJeklik::Lane const b = ZgJeklik::LaneToward({ 110.f, 0.f }, { 130.f, 0.f }, Tune::kLaneLengthYd);
        CHECK(!LaneFits(b, center, radius));
        ZgJeklik::Lane const c = ZgJeklik::LaneToward({ 95.f, 0.f }, { 130.f, 0.f }, Tune::kLaneLengthYd);
        CHECK(LaneFits(c, center, radius));     // 115 <= 120
        // A player right under her gives no bearing.
        CHECK(!AimOk({ 0.f, 0.f }, { 1.f, 1.f }));
        CHECK(AimOk({ 0.f, 0.f }, { 3.f, 0.f }));
        // The fallback: toward the spot, or along the bearing on top of it.
        ZgJeklik::Lane const f = FallbackLane({ 100.f, 0.f }, center, 1.f);
        CHECK(Near(f.to.x, 80.f) && Near(f.to.y, 0.f));
        ZgJeklik::Lane const g = FallbackLane({ 0.f, 0.f }, center, 0.f);
        CHECK(Near(g.to.x, 20.f) && Near(g.to.y, 0.f));
        CHECK(Near(ZgJeklik::LaneLength(g), Tune::kLaneLengthYd));
    }

    // A clock run with D1's mechanic lengths: the wheel-up `riseMs`, the Dive busy from the mark to the boom, the
    // Snatch its full 10 s, the Shriek its bar. Returns the starts per action.
    struct Run
    {
        std::vector<std::uint32_t> dives;   // wheel-up starts
        std::vector<std::uint32_t> strikes;
        std::vector<std::uint32_t> shrieks;
        std::vector<std::uint32_t> snatches;
    };

    Run Simulate(std::uint32_t startMs, std::uint32_t lastShriekAt, std::uint32_t lengthMs)
    {
        std::uint32_t constexpr riseMs = 600;
        std::uint32_t constexpr step = 100;
        LowFlightClock clock;
        clock.Start(startMs, lastShriekAt);
        Run run;
        std::uint32_t busyUntil = startMs;
        std::uint32_t strikeAt = kNever;
        std::uint32_t snatchEndAt = kNever;
        for (std::uint32_t now = startMs; now < startMs + lengthMs; now += step)
        {
            if (strikeAt != kNever && now >= strikeAt)
            {
                run.strikes.push_back(now);
                clock.Struck(now);
                strikeAt = kNever;
            }
            if (snatchEndAt != kNever && now >= snatchEndAt)
            {
                clock.SnatchEnded(now);
                snatchEndAt = kNever;
            }
            if (now < busyUntil)
                continue;
            switch (clock.Next(now))
            {
                case Action::Dive:
                    clock.Dove(now);
                    run.dives.push_back(now);
                    strikeAt = now + riseMs + D1::kDiveWarnMs;
                    busyUntil = strikeAt + D1::kSonicBoomDelayMs + step;
                    break;
                case Action::Shriek:
                    clock.Shrieked(now);
                    run.shrieks.push_back(now);
                    busyUntil = now + D1::kShriekCastMs;
                    break;
                case Action::Snatch:
                    clock.Snatched();
                    run.snatches.push_back(now);
                    snatchEndAt = now + Tune::kSnatchMs;
                    busyUntil = snatchEndAt + step;
                    break;
                default:
                    break;
            }
        }
        return run;
    }

    void TestClock()
    {
        // A takeover long after her last Shriek: the Shriek opens the phase, the first Dive after its bar.
        Run const r = Simulate(200000, 100000, 120000);
        CHECK(!r.shrieks.empty() && r.shrieks.front() == 200000u);
        CHECK(!r.dives.empty() && r.dives.front() >= 200000u + D1::kShriekCastMs + Tune::kAfterMechanicGapMs);
        // Dives at least 8 s apart; Shrieks at least 30 s apart and never more than a Snatch plus a Dive late.
        for (std::size_t i = 1; i < r.dives.size(); ++i)
            CHECK(r.dives[i] - r.dives[i - 1] >= Tune::kDiveEveryMs);
        for (std::size_t i = 1; i < r.shrieks.size(); ++i)
        {
            CHECK(r.shrieks[i] - r.shrieks[i - 1] >= Tune::kShriekEveryMs);
            CHECK(r.shrieks[i] - r.shrieks[i - 1] <= Tune::kShriekEveryMs + Tune::kSnatchMs + 6000);
        }
        // A Snatch after every third strike, a second after its boom.
        CHECK(r.snatches.size() == r.strikes.size() / Tune::kDivesPerSnatch
            || r.snatches.size() + 1 == r.strikes.size() / Tune::kDivesPerSnatch);
        for (std::size_t i = 0; i < r.snatches.size(); ++i)
        {
            std::uint32_t const third = r.strikes[(i + 1) * Tune::kDivesPerSnatch - 1];
            CHECK(r.snatches[i] >= third + Tune::kSnatchAfterStrikeMs);
        }
        // Two minutes: 3 Snatches, 4 Shrieks, 11 Dives (the report's beat table; the spec's ~90 s phase sees 2
        // Snatches, 3 Shrieks and 9 Dives).
        CHECK(r.snatches.size() == 3);
        CHECK(r.shrieks.size() == 4);
        CHECK(r.dives.size() >= 10 && r.dives.size() <= 12);

        // A takeover 10 s after her takeoff Shriek: the next Shriek 20 s in, the first Dive 2 s in.
        Run const s = Simulate(200000, 190000, 40000);
        CHECK(!s.shrieks.empty() && s.shrieks.front() >= 220000u);
        CHECK(!s.dives.empty() && s.dives.front() == 200000u + Tune::kFirstDiveMs);

        // Never armed: nothing is due.
        LowFlightClock idle;
        CHECK(idle.Next(1000000) == Action::None);

        // A refused Snatch drops and restarts the count; a refused Dive waits a second.
        LowFlightClock c;
        c.Start(0, kNever);
        c.Shrieked(0);
        c.Struck(10000);
        c.Struck(18000);
        c.Struck(26000);
        CHECK(c.Next(26000 + Tune::kSnatchAfterStrikeMs) == Action::Snatch);
        c.Refused(Action::Snatch, 28000);
        CHECK(c.snatchDueAt == kNever && c.divesSinceSnatch == 0);
        c.Refused(Action::Dive, 28000);
        CHECK(c.diveDueAt == 28000 + Tune::kRetryMs);
        CHECK(std::strcmp(ActionName(Action::Snatch), "snatch") == 0);
    }

    // Rule 15: the lasting patches. 100% to 30% (5 min fire, the spec's three cycles: 8 bombs a rider in the air, 5 on
    // the ground, 4, 5 and 6 riders at 20 players) and the low flight's forever fire on top.
    void TestPatches()
    {
        CHECK(Bombs(4, 32000, 4000) == 32);
        CHECK(Bombs(4, 0, 4000) == 0);
        CHECK(Bombs(4, 4000, 0) == 0);
        std::uint32_t const before20 = 13 * (4 + 5 + 6);
        CHECK(before20 == 195);
        // 90 s (the spec's) from 6 riders at 20: 7, 8 and 9 riders over three 30 s blocks at 4 s.
        CHECK(LowFlightPatches(6, 90000) == 7 * 7 + 8 * 7 + 9 * 7);
        // The cap holds: no more than 6 joins however long it runs.
        std::uint32_t const long1 = LowFlightPatches(6, 300000);
        std::uint32_t const long2 = LowFlightPatches(6, 330000);
        CHECK(long2 - long1 == 12 * 7);
        // GAP-1: the live count at 20 with the 60 s life: the most riders there (4 + 6 + 6) bomb 16 x 15 = 240 in
        // 60 s, so late in a long low flight the 225 cap puts the oldest out at about 56 s.
        std::uint32_t const riders20 = ZgJeklik::AirRiders(ZgJeklik::PerK(20, D1::kRidersPerK), 100)
            + Tune::kMaxRiderJoins;
        CHECK(riders20 == 16u);
        CHECK(riders20 * (Tune::kLowFlightFireLifeMs / Tune::kRiderPaceMs) == 240u);
    }
}

int main()
{
    TestIds();
    TestAtLeastHeroic();
    TestRiders();
    TestLanes();
    TestClock();
    TestPatches();
    return Report("zg_jeklik_hard_mode_test");
}
