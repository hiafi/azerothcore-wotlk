// Host tests for JeklikLogic.h (Zul'Gurub D1, High Priestess Jeklik): the ids against ZulGurubRework.h, the counts at
// 10 / 20 / 30 / 40, the Dive plans of every run (rule 26's cap), the lanes, the ground phase's cast plan (rule 30's
// beat table), the heals and the Snatch's drop.
#include "../src/ZulGurub/JeklikLogic.h"
#include "check.h"
#include <cmath>
#include <cstring>
#include <set>

using namespace ZulGurubRework;
using namespace ZgJeklik;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIds()
    {
        CHECK(kSlot == DATA_JEKLIK);
        CHECK(kEntry == 14517u);
        CHECK(std::strcmp(kKey, kBossKeys[kSlot]) == 0);
        CHECK(kWave == kSlotWave[kSlot]);
        CHECK(kSpellSlice.first == 215400u && kSpellSlice.last == 215469u);
        CHECK(kCreatureRange.first == 301400u && kCreatureRange.last == 301409u);
        CHECK(!kCreaturesFramework.Contains(kCreatureRange.first));
        std::set<std::uint32_t> seen;
        for (std::uint32_t id : kSpells)
        {
            CHECK(kSpellSlice.Contains(id));
            CHECK(!kSpellsJeklikHardMode.Contains(id));
            CHECK(seen.insert(id).second);
        }
        // Contiguous from the slice's start: the DT file declares exactly these.
        CHECK(*seen.begin() == 215400u && *seen.rbegin() == 215400u + kSpells.size() - 1);
        for (std::uint32_t id : { std::uint32_t(NPC_JEKLIK_RIDER), std::uint32_t(NPC_JEKLIK_BAT),
                 std::uint32_t(NPC_HIREEK_SHADE), std::uint32_t(NPC_LIQUID_FIRE) })
        {
            CHECK(kCreatureRange.Contains(id));
            CHECK(id < kFirstHardModeCreature);
        }
        CHECK(kCreatureRange.Contains(kFirstHardModeCreature));
        // Text groups: the stock 0-4 untouched, new after the stock max (rule 35).
        CHECK(EMOTE_SHRIEK > 4 && EMOTE_GREAT_HEAL > 4 && EMOTE_DIVE > 4 && EMOTE_SNATCH > 4 && EMOTE_FRENZY > 4);
        CHECK(SAY_LOW_FLIGHT > EMOTE_FRENZY);
        // The JK tags: 209 + n, inside the Jeklik block 210-229.
        CHECK(kTagShriek == 209u + 2u && kTagDive == 209u + 3u && kTagLiquidFire == 209u + 5u);
        CHECK(kTagScream == 209u + 10u && kTagBurningWake == 209u + 12u);
        // Health per player (HANDOFF section 3.6).
        CHECK(kHealthPerPlayer == 223000u && kHeroicHealthPerPlayer == 245000u && kHardModeHealthPerPlayer == 320000u);
        CHECK(std::uint64_t(kHealthPerPlayer) * 20 == 4460000u);
        CHECK(std::uint64_t(kHardModeHealthPerPlayer) * 40 < 0xFFFFFFFFull);
    }

    void TestCounts()
    {
        // HANDOFF section 3.6: round half up, minimum 1.
        CHECK(PerK(10, 2) == 5 && PerK(20, 2) == 10 && PerK(30, 2) == 15 && PerK(40, 2) == 20);
        CHECK(PerK(10, 5) == 2 && PerK(20, 5) == 4 && PerK(30, 5) == 6 && PerK(40, 5) == 8);
        CHECK(PerK(10, 10) == 1 && PerK(20, 10) == 2 && PerK(30, 10) == 3 && PerK(40, 10) == 4);
        // The spec's rider ladder at 20: 4, 5, 6 in runs 1 to 3.
        CHECK(AirRiders(PerK(20, Tune::kRidersPerK), 1) == 4);
        CHECK(AirRiders(PerK(20, Tune::kRidersPerK), 2) == 5);
        CHECK(AirRiders(PerK(20, Tune::kRidersPerK), 3) == 6);
        // Rule 26: the flat extra is capped.
        CHECK(ExtraRiders(100) == Tune::kMaxExtraRiders);
        CHECK(AirRiders(PerK(40, 5), 100) == 8 + Tune::kMaxExtraRiders);
        // Ground riders: 1 per 10 on normal, all of them on heroic.
        CHECK(GroundRiders(PerK(20, 10), 4, false) == 2);
        CHECK(GroundRiders(PerK(20, 10), 5, true) == 5);
        CHECK(GroundRiders(PerK(40, 10), 3, false) == 3);
        // Pain: 2 per 5 (8 carriers at 20).
        CHECK(PainTargets(PerK(20, 5)) == 8 && PainTargets(PerK(10, 5)) == 4 && PainTargets(PerK(40, 5)) == 16);
        // The pack: 1 per 2 (10 at 20). GAP-1 (rule 20 B): 60,000 (H 80,000) against the bots' add rate (700 a second
        // per 3 damage dealers, 14 at 20): 18.4 s of the 22.5 s air run after the Shriek; heroic 24.5 s of the 32.5 s
        // run less a Snatch held on her (1.5% of 4.90 M at half the spec's 26,040: 5.6 s). The spec's 300,000: 92 s.
        CHECK(PerK(20, Tune::kBatsPerK) * BatHealth(false) == 60000u);
        CHECK(PerK(20, Tune::kBatsPerK) * BatHealth(true) == 80000u);
        CHECK(BatHealth(true) > BatHealth(false));
        {
            double const rate = 700.0 * 14.0 / 3.0;
            double const normalWindow = double(AirMs(false) - Tune::kShriekCastMs);
            double const snatchMs = 1000.0 * 0.015 * 4900000.0 / (26040.0 / 2.0);
            double const heroicWindow = double(AirMs(true) - Tune::kShriekCastMs) - snatchMs;
            double const normalMs = 1000.0 * double(PerK(20, Tune::kBatsPerK) * BatHealth(false)) / rate;
            double const heroicMs = 1000.0 * double(PerK(20, Tune::kBatsPerK) * BatHealth(true)) / rate;
            CHECK(normalMs < normalWindow && normalWindow - normalMs > 3000.0);    // a small margin (about 4 s)
            CHECK(heroicMs < heroicWindow && heroicWindow - heroicMs < normalWindow - normalMs);  // harder, makable
            CHECK(1000.0 * double(PerK(20, Tune::kBatsPerK)) * 30000.0 / rate > normalWindow);   // the spec's gap
        }
    }

    // GAP-1 (ruling 2): no Liquid Fire patch burns without its look and ring.
    void TestFireCap()
    {
        // The oldest go out first so the new one fits; a cap of 0 puts out everything.
        CHECK(FirePatchesToBurn(0, 150) == 0 && FirePatchesToBurn(149, 150) == 0);
        CHECK(FirePatchesToBurn(150, 150) == 1 && FirePatchesToBurn(160, 150) == 11);
        CHECK(FirePatchesToBurn(5, 0) == 5);
        // The wake's peak: up to 5 heroic strikes live in its 15 s (3 s spacing at the floor), 2 lanes of 13 circles
        // and 5 looks each.
        Lane const lane = LaneToward({ 0.f, 0.f }, { 100.f, 0.f }, Tune::kDiveLengthYd);
        std::uint32_t const circles = std::uint32_t(PointsAlong(lane, Tune::kWakeSpacingYd).size());
        std::uint32_t const looks = std::uint32_t(PointsAlong(lane, Tune::kWakeLookSpacingYd).size());
        CHECK(circles == 13 && looks == 5);
        std::uint32_t const strikes = Tune::kWakeMs / Tune::kMinDiveSpacingMs;
        CHECK(strikes * 2 * circles == Tune::kMaxWakeCircles);
        CHECK(strikes * 2 * looks == Tune::kMaxWakeLooks);
        // Every ring fits the map's budget, every look the look cap, with D1's cap (and D1H's low flight cap of 225,
        // whose wake is two 20 yd lanes every 8 s: 20 circles and 12 looks live at most).
        CHECK(Tune::kMaxFirePatches + Tune::kMaxWakeCircles <= Tune::kMapRingBudget);
        CHECK(Tune::kMaxFirePatches + Tune::kMaxWakeLooks <= Tune::kMaxFireLooks);
        CHECK(225u + 20u <= Tune::kMapRingBudget && 225u + 12u <= Tune::kMaxFireLooks);
        // Both together stay under BM-M1's 512 marker creatures with about 30 to spare for the other mechanics.
        CHECK(Tune::kMaxFirePatches * 2 + Tune::kMaxWakeCircles + Tune::kMaxWakeLooks + 30 <= 512u);
        CHECK(225u * 2 + 20u + 12u + 30u <= 512u);
        // Normal and heroic never reach it (so no 45 s patch ever goes out early): at 40 with the most riders (8 + 6),
        // the 35 s heroic air run at 4 s and the rest of a 45 s life on the ground at 8 s, one more each for the
        // stagger: 14 x 10 = 140.
        std::uint32_t const perRider = AirMs(true) / Tune::kBombEveryAirMs
            + (Tune::kFireLifeMs - AirMs(true)) / Tune::kBombEveryGroundMs + 1;
        CHECK(AirRiders(PerK(40, Tune::kRidersPerK), 100) * perRider <= Tune::kMaxFirePatches);
    }

    void TestDives()
    {
        // Normal run 1: 3 Dives 7 s apart from the Shriek's end + the warning.
        DivePlan const n1 = PlanDives(1, false);
        CHECK(n1.count == 3 && n1.spacingMs == 7000 && n1.firstStrikeMs == 5500);
        CHECK(n1.MarkAt(0) == Tune::kShriekCastMs);     // the first marker goes up as she lifts off
        // Normal run 3: 5 Dives (designer question 1: tighter than 7 s so they fit the 25 s run).
        DivePlan const n3 = PlanDives(3, false);
        CHECK(n3.count == 5 && n3.spacingMs < 7000 && n3.spacingMs >= Tune::kMinDiveSpacingMs);
        // Heroic runs 1-3: 3, 4, 5 Dives 5 s apart (run 3 a little tighter), the last 10 s left for Snatch.
        DivePlan const h1 = PlanDives(1, true);
        DivePlan const h2 = PlanDives(2, true);
        DivePlan const h3 = PlanDives(3, true);
        CHECK(h1.count == 3 && h1.spacingMs == 5000);
        CHECK(h2.count == 4 && h2.spacingMs == 5000);
        CHECK(h3.count == 5 && h3.spacingMs <= 5000);
        for (bool heroic : { false, true })
            for (std::uint32_t run = 1; run <= 12; ++run)
            {
                DivePlan const p = PlanDives(run, heroic);
                std::uint32_t const air = AirMs(heroic);
                std::uint32_t const tail = heroic ? Tune::kHeroicSnatchTailMs : Tune::kNormalAirTailMs;
                CHECK(p.count >= 1);
                CHECK(p.count <= Tune::kFirstDives + run - 1);
                CHECK(p.spacingMs >= Tune::kMinDiveSpacingMs);     // rule 26: the soft enrage's floor
                CHECK(p.LastStrike() <= air - tail);
                CHECK(p.LastStrike() + Tune::kSonicBoomDelayMs < air);
                // A marker never starts before the Shriek ends.
                CHECK(p.MarkAt(0) >= Tune::kShriekCastMs);
            }
        // The cap: the count stops growing (7 in a 25 s run, 7 in heroic's 25 s of Dives).
        CHECK(PlanDives(20, false).count == PlanDives(30, false).count);
        CHECK(PlanDives(20, false).count == 7);
        CHECK(PlanDives(20, true).count == 7);
        // Heroic: the Snatch's window after the last Dive's boom (rule 30, the beats meet).
        for (std::uint32_t run = 1; run <= 3; ++run)
        {
            DivePlan const p = PlanDives(run, true);
            std::uint32_t const snatchAt = p.LastStrike() + Tune::kSonicBoomDelayMs + Tune::kSnatchAfterDiveMs;
            CHECK(Tune::kHeroicAirMs - snatchAt >= 8000);
        }
    }

    void TestLanes()
    {
        float constexpr kPi = 3.14159265f;
        Lane const l = LaneThrough({ 0.f, 0.f }, 0.f, 60.f);
        CHECK(Near(l.from.x, -30.f) && Near(l.to.x, 30.f) && Near(l.from.y, 0.f));
        CHECK(Near(LaneLength(l), 60.f));
        CHECK(InLane(l, { 0.f, 4.9f }, 10.f));
        CHECK(!InLane(l, { 0.f, 5.1f }, 10.f));
        CHECK(!InLane(l, { 31.f, 0.f }, 10.f));
        // The crossing lane: a quarter turn, +/- 20 degrees.
        CHECK(Near(CrossingBearing(0.f, 0.f), kPi / 2.f));
        CHECK(Near(CrossingBearing(0.f, 1.f), kPi / 2.f + 20.f * kPi / 180.f));
        CHECK(Near(CrossingBearing(0.f, 5.f), kPi / 2.f + 20.f * kPi / 180.f));
        // The hard mode's 20 yd lane from where she is.
        Lane const t = LaneToward({ 10.f, 10.f }, { 10.f, 100.f }, 20.f);
        CHECK(Near(t.to.x, 10.f) && Near(t.to.y, 30.f) && Near(LaneLength(t), 20.f));
        // JK12: circles 5 yd apart cover a 60 yd lane end to end (13 of them).
        std::vector<Point2> const pts = PointsAlong(l, Tune::kWakeSpacingYd);
        CHECK(pts.size() == 13);
        CHECK(Near(pts.front().x, -30.f) && Near(pts.back().x, 30.f));
        for (std::size_t i = 1; i < pts.size(); ++i)
            CHECK(std::hypot(pts[i].x - pts[i - 1].x, pts[i].y - pts[i - 1].y) <= Tune::kWakeSpacingYd + 0.01f);
        // The wake's circles reach the lane's edge between centers (radius 5, spacing 5: 4.33 yd at the midpoint).
        CHECK(std::sqrt(Tune::kWakeRadiusYd * Tune::kWakeRadiusYd - 6.25f) > 4.f);
        CHECK(PointsAlong(l, Tune::kWakeLookSpacingYd).size() == 5);
    }

    void TestGroundPlan()
    {
        auto const plan = PlanGroundCasts();
        std::uint32_t busyUntil = 0;
        std::uint32_t slotCasts = 0;
        for (std::size_t i = 0; i < kGroundBeats.size(); ++i)
        {
            GroundBeat const& b = kGroundBeats[i];
            CHECK(plan[i] != kSkipped);         // nothing kicked: every cast of the phase fits
            CHECK(plan[i] >= b.atMs);
            if (i)
                CHECK(b.atMs >= kGroundBeats[i - 1].atMs);
            if (!UsesCastSlot(b.cast))
            {
                CHECK(plan[i] == b.atMs);       // the instants never slip
                continue;
            }
            ++slotCasts;
            CHECK(plan[i] >= busyUntil);        // never two casts at once (rule 23)
            busyUntil = plan[i] + CastMs(b.cast);
            CHECK(busyUntil <= Tune::kGroundMs);    // done before the Shriek
        }
        CHECK(slotCasts == 5);
        // The one meeting: the second Flay (27-33 s) holds the second Great Heal to 33 s (ends at 37).
        CHECK(plan[7] == 27000 && plan[8] == 33000);
        // Great Heal at 12 and 32, Flay at 5 and 27, Scream at 22, Pain at 3/18/33, Leech every 15 s from 8.
        CHECK(kGroundBeats[0].atMs == 3000 && kGroundBeats[1].atMs == 5000 && kGroundBeats[3].atMs == 12000);
        CHECK(kGroundBeats[5].atMs == 22000 && kGroundBeats[8].atMs == 32000);
        CHECK(kGroundBeats[6].atMs - kGroundBeats[2].atMs == 15000);
        CHECK(kGroundBeats[10].atMs - kGroundBeats[6].atMs == 15000);
        CHECK(CastStillFits(40000, GroundCast::Scream));
        CHECK(!CastStillFits(40000, GroundCast::Flay));
        // A shorter phase skips what no longer fits.
        auto const shortPlan = PlanGroundCasts(30000);
        CHECK(shortPlan[7] == kSkipped && shortPlan[8] == kSkipped);
        CHECK(std::strcmp(GroundCastName(GroundCast::GreatHeal), "great-heal") == 0);
    }

    void TestNumbers()
    {
        // The hard enrage: 10 s into the sixth ground phase (5 x 70 s + 10 s).
        CHECK(Tune::kHardEnrageMs == 5 * (Tune::kGroundMs + Tune::kAirMs) + 10000);
        CHECK(Near(Frenzied(10.f, true), 40.f) && Near(Frenzied(10.f, false), 10.f));
        // Heroic values.
        CHECK(Near(Pct(true, Tune::kShriekPct, Tune::kHeroicShriekPct), 40.f));
        CHECK(Near(Pct(false, Tune::kDivePct, Tune::kHeroicDivePct), 60.f));
        // Pain: 30% over 18 s in 3 s ticks.
        CHECK(Near(Tune::kPainTickPct * float(Tune::kPainMs / Tune::kPainTickMs), 30.f));
        // Heals round down, at least 1.
        CHECK(PctOf(4460000, 1.f) == 44600u);
        CHECK(PctOf(4460000, 0.5f) == 22300u);
        CHECK(PctOf(4460000, 5.f) == 223000u);
        CHECK(PctOf(10, 1.f) == 1u);
        CHECK(PctOf(0, 5.f) == 0u && PctOf(100, 0.f) == 0u);
        // Snatch drops at 1.5% of her health; never with 0 (the low flight).
        CHECK(!SnatchDrops(66899, 4460000, Tune::kSnatchDropPct));
        CHECK(SnatchDrops(66900, 4460000, Tune::kSnatchDropPct));
        CHECK(!SnatchDrops(4460000, 4460000, 0.f));
        // Drained: -25% a stack, capped above -100% (rule 26).
        CHECK(DrainedHealingPct(1) == -25 && DrainedHealingPct(2) == -50);
        CHECK(DrainedHealingPct(9) == -25 * std::int32_t(Tune::kDrainedMaxStacks));
        CHECK(DrainedHealingPct(9) > -100);
        CHECK(Tune::kDrainedSwapStacks < Tune::kDrainedMaxStacks);
        // Ignored, a held player dies in about 8 s (ruling 29): 12% a second of the reference row.
        CHECK(Tune::kSnatchPct * 8.f >= 90.f && Tune::kSnatchPct * 8.f <= 100.f);
        // The room holds the bowl (245 by 124 round the ground spot) and the leash sits inside it.
        CHECK(Tune::kArenaRadiusYd < Tune::kRoomRadiusYd);
        CHECK(kJeklikGroundSpot.x - Tune::kArenaRadiusYd < -12332.f);
        CHECK(kJeklikGroundSpot.x + Tune::kArenaRadiusYd > -12087.f);
        // The fire's look budget keeps a full normal run 3 at 40 (10 riders x 6 bombs) and its ground bombs.
        CHECK(Tune::kMaxFireLooks >= 10u * (Tune::kAirMs / Tune::kBombEveryAirMs) + 4u * 6u);
    }

    // BR-VJ ruling 3 (normal only; heroic unchanged).
    void TestBrVj()
    {
        // The fire: 20 s on normal (in the 20-25 s ruling, under the 25 s air run), heroic keeps 45 s.
        CHECK(FireLifeFor(false) == 20000u && FireLifeFor(true) == 45000u);
        CHECK(FireLifeFor(false) >= 20000u && FireLifeFor(false) <= 25000u);
        CHECK(FireLifeFor(false) < AirMs(false));
        CHECK(FireLifeFor(true) == Tune::kFireLifeMs);
        // A run's last fire is out before the ground phase's second half.
        CHECK(FireLifeFor(false) <= Tune::kGroundMs / 2);

        // The intro: 116 yd at 8 yd/s is about 14.6 s; the backstop is that plus 4 s, under the old 25 s cap.
        float const introYd = std::hypot(kJeklikGroundSpot.x - (-12291.9f), kJeklikGroundSpot.y - (-1380.08f));
        CHECK(introYd > 110.f && introYd < 125.f);
        std::uint32_t const flight = IntroFlightMs(introYd);
        CHECK(flight > 14000u && flight < 15500u);
        CHECK(IntroTimeoutFor(introYd) == flight + Tune::kIntroSlackMs);
        CHECK(IntroTimeoutFor(introYd) < Tune::kIntroTimeoutMs);
        CHECK(IntroTimeoutFor(1000.f) == Tune::kIntroTimeoutMs);
        CHECK(IntroFlightMs(0.f) == 0u && IntroTimeoutFor(0.f) == Tune::kIntroSlackMs);

        // The landing gather: kLandGatherLeadMs before the run's end, never before the last Sonic Boom, never after
        // the end. Run 1 (3 Dives): the last boom lands 20.5 s in, so the gather opens then (4.5 s before the end).
        std::uint32_t const air = AirMs(false);
        CHECK(LandGatherAt(air, 0) == air - Tune::kLandGatherLeadMs);
        CHECK(LandGatherAt(air, 21000) == 21000u);
        CHECK(LandGatherAt(air, air + 500) == air);
        for (std::uint32_t run = 1; run <= 6; ++run)
        {
            DivePlan const p = PlanDives(run, false);
            std::uint32_t const boom = p.LastStrike() + Tune::kSonicBoomDelayMs;
            std::uint32_t const at = LandGatherAt(air, boom);
            CHECK(at >= boom);                                  // never while a Dive is still to strike
            CHECK(at <= air);
            CHECK(air - at <= Tune::kLandGatherLeadMs);
        }
        CHECK(LandGatherAt(air, PlanDives(1, false).LastStrike() + Tune::kSonicBoomDelayMs) == 20500u);
        CHECK(Tune::kLandGatherYd >= Tune::kFireRadiusYd);      // a patch inside it leaves room to stand
        CHECK(Tune::kLandGatherLandMs > Tune::kLandTimeoutMs);  // the landing cancels it before it judges
        CHECK(kTagLandGather > kTagBurningWake && kTagLandGather <= 229u);
    }
}

int main()
{
    TestIds();
    TestCounts();
    TestDives();
    TestLanes();
    TestGroundPlan();
    TestNumbers();
    TestFireCap();
    TestBrVj();
    return Report("zg_jeklik_test");
}
