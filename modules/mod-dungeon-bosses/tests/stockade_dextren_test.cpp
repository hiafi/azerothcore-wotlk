// Host tests for DextrenLogic.h (Stormwind Stockade D3, Dextren Ward (1663)): the spells in his slice, the tuning
// against the build spec and the warning floor, the raise counts (normal caps, heroic plus one and the ceiling), the
// body picks, the rule 43 guard assignment, the bodies on the hall's floor and out of the props, the cloud's refear
// lockout, the flask's flight, the plague's tick and the beat clock. Reads StockadeRework.h (WP-S0's, the
// orchestrator's): the slice, the health, the rooms, the corner hostage spot.
#include "../src/Stockade/DextrenLogic.h"
#include "check.h"
#include <cmath>
#include <set>

using namespace StockadeDextren;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    BodyView Hall(float x, float y, bool lying = true)
    {
        BodyView b;
        b.kind = BodyKind::Hall;
        b.at = Vec2{ x, y };
        b.lying = lying;
        return b;
    }

    void TestSpells()
    {
        std::set<std::uint32_t> ids;
        for (std::uint32_t id : { SPELL_DW_DRAUGHT_CAST, SPELL_DW_VIAL, SPELL_DW_RISE, SPELL_DW_GNAW, SPELL_DW_FUMES,
            SPELL_DW_PLAGUE, SPELL_DW_PLAGUE_FLASH, SPELL_DW_GRAVE_DUST_CAST, SPELL_DW_GRAVE_DUST,
            SPELL_DW_GRAVE_DUST_FEAR, SPELL_DW_HUNGRY, SPELL_DW_BITE, SPELL_DW_DUST_CLOUD, SPELL_DW_DUST_TO_DUST })
        {
            CHECK(kSpellsDextren.Contains(id));
            CHECK(ids.insert(id).second);
        }
        CHECK(ids.size() == 14);
        CHECK(SPELL_DW_DRAUGHT_CAST == 216690);
        CHECK(SPELL_DW_DUST_TO_DUST == 216703);
        CHECK(kSpellsDextren.first == 216690 && kSpellsDextren.last == 216749);
        // The stock spells he keeps are not in any build slice; the shared shout is never his.
        for (StockadeRework::IdSlice const& slice : StockadeRework::kSpellSlices)
        {
            CHECK(!slice.Contains(SPELL_STOCK_STRIKE));
            CHECK(!slice.Contains(SPELL_STOCK_BATTLE_STANCE));
            CHECK(!slice.Contains(SPELL_STOCK_FRIGHTENING_SHOUT));
        }
        // G1's sweep key (BM MechanicDrill.h kStkTagGraveDust = 461, owner G1).
        CHECK(TAG_DW4_GRAVE_DUST == 461);
        CHECK(TAG_DW6_DUST != TAG_DW4_GRAVE_DUST);
        // The guards' lines sit in Dextren's band of the shared 301520 entry (orchestrator ruling: 20-29).
        CHECK(kGuardTextBandFirst == 20 && kGuardTextBandLast == 29);
        for (std::uint8_t group : { std::uint8_t(SAY_GUARD_GNAWED), std::uint8_t(SAY_GUARD_THANKS) })
            CHECK(group >= kGuardTextBandFirst && group <= kGuardTextBandLast);
        CHECK(SAY_EAT_THEM < kGuardTextBandFirst);
    }

    void TestTune()
    {
        // SP Build spec DW1-DW7.
        CHECK(Tune::kDraughtFirstMs == 10000 && Tune::kDraughtEveryMs == 20000 && Tune::kDraughtCastMs == 1500);
        CHECK(Tune::kRiseMs == 2000 && Tune::kGnawMs == 8000 && Near(Tune::kRisenSpeedYdPerS, 3.f));
        CHECK(Tune::kRaiseCapNormal == 4 && Tune::kUpCapNormal == 8);
        CHECK(Near(Tune::kFumesPct.normal, 8.f) && Near(Tune::kFumesPct.heroic, 15.f));
        CHECK(Near(Tune::kPlagueTotalPct.normal, 12.f) && Near(Tune::kPlagueTotalPct.heroic, 30.f));
        CHECK(Tune::kPlagueMs == 12000 && Tune::kPlagueTickMs == 3000);
        CHECK(Tune::kDustFirstMs == 6000 && Tune::kDustEveryMs == 12000 && Tune::kDustCastMs == 2000);
        CHECK(Near(Tune::kDustAngleDeg, 60.f) && Near(Tune::kDustLengthYd, 15.f));
        CHECK(Near(Tune::kDustPct.normal, 25.f) && Near(Tune::kDustPct.heroic, 50.f));
        CHECK(Tune::kFearMs == 2000);
        CHECK(Near(Tune::kBitePct.normal, 10.f) && Near(Tune::kBitePct.heroic, 15.f) && Tune::kBiteEveryMs == 2000);
        CHECK(Near(Tune::kCloudRadiusYd, 5.f) && Tune::kCloudMs == 20000 && Tune::kCloudTickMs == 2000);
        CHECK(Near(Tune::kCloudPct, 20.f) && Tune::kCloudRefearMs == 6000);
        CHECK(Tune::kStrikeMinMs == 4000 && Tune::kStrikeMaxMs == 6000);
        // Rule 53 (teaching below 35): every bar at least 1.5 s.
        CHECK(Tune::kDraughtCastMs >= StockadeRework::kWarningFloorMs);
        CHECK(Tune::kDustCastMs >= StockadeRework::kWarningFloorMs);
        // No hit past 75% (SP approval check).
        CHECK(Tune::kDustPct.heroic <= 75.f && Tune::kFumesPct.heroic <= 75.f && Tune::kCloudPct <= 75.f);
        // Health (s3.6): the kit adds at the spec's numbers, the Risen Guard three times the heroic Risen.
        CHECK(Tune::kRisenInmateHealth.normal == 900 && Tune::kRisenInmateHealth.heroic == 11875);
        CHECK(Tune::kRisenGuardHealth == 35625);
        CHECK(StockadeRework::Health::kDextren.normal == 35999 && StockadeRework::Health::kDextren.heroic == 250000);
        // Rule 18 (s3.6 window check): a Risen's 900 in its window (2 s rise + 8.7 s walk + 8 s Gnaw) at the spec's
        // three damage dealers (95 each) is about 3.2 s; at half the spec's throughput (the bots) about 6.3 s.
        float const window = (Tune::kRiseMs + Tune::kGnawMs) / 1000.f + 26.1f / Tune::kRisenSpeedYdPerS;
        CHECK(window > 18.f && window < 19.f);
        CHECK(900.f / (3.f * 95.f) < 3.3f);
        CHECK(900.f / (3.f * 95.f / 2.f) < window);
        // The plague's tick in hundredths, as dextren_ward.py declares it (300 / 750).
        CHECK(PlagueTickHundredths(false) == 300 && PlagueTickHundredths(true) == 750);
    }

    void TestRaiseCounts()
    {
        // Normal: 1 + 1 per dead guard, at most 4 a raise, at most 8 up.
        CHECK(NormalRaiseCount(0, 0) == 1);
        CHECK(NormalRaiseCount(1, 0) == 2);
        CHECK(NormalRaiseCount(2, 0) == 3);
        CHECK(NormalRaiseCount(3, 0) == 4);
        CHECK(NormalRaiseCount(5, 0) == 4);
        CHECK(NormalRaiseCount(3, 5) == 3);
        CHECK(NormalRaiseCount(3, 7) == 1);
        CHECK(NormalRaiseCount(3, 8) == 0);
        CHECK(NormalRaiseCount(0, 20) == 0);
        // Heroic: one at 10 s, two at 30 (one slain body plus one new), and so on; the ceiling holds.
        CHECK(HeroicRaiseCount(0, 0) == 1);
        CHECK(HeroicRaiseCount(1, 0) == 2);
        CHECK(HeroicRaiseCount(4, 1) == 5);
        CHECK(HeroicRaiseCount(10, Tune::kHeroicLiveCeiling - 3) == 3);
        CHECK(HeroicRaiseCount(10, Tune::kHeroicLiveCeiling) == 0);
        CHECK(HeroicRaiseCount(0, Tune::kHeroicLiveCeiling + 5) == 0);
        // The heroic soft enrage (SP): the fifth raise is 59,375 of Risen.
        CHECK(HeroicRaiseCount(4, 0) * Tune::kRisenInmateHealth.heroic == 59375);
    }

    void TestBodies()
    {
        // The six hall bodies (D3 digest): 3.5 yd around the center, inside the arena (the west hall), never in a prop.
        StockadeRework::Arena const arena = StockadeRework::DextrenArena();
        std::set<std::pair<int, int>> seen;
        for (std::size_t i = 0; i < kBodySpots.size(); ++i)
        {
            Vec2 const p = kBodySpots[i];
            CHECK(arena.Contains(p, kHallZ));
            CHECK(DungeonKit::Distance(p, StockadeRework::kWestHallCenter) < StockadeRework::kWestHallRadius - 2.f);
            CHECK(!StockadeRework::InsideProp(p));
            CHECK(seen.insert({ int(p.x * 100.f), int(p.y * 100.f) }).second);
            if (i < kHallBodyCount)
                CHECK(std::fabs(DungeonKit::Distance(p, kBodiesCenter) - 3.5f) < 0.1f);
        }
        // The walk (D3 digest): the bodies are about 25 yd from the corner, which is the trio's first spot.
        CHECK(Near(kGuardCorner.x, StockadeRework::kHostageSpots[StockadeRework::HostageBit(
            StockadeRework::TRIO_DEXTREN, 0)].x));
        CHECK(Near(kGuardCorner.y, StockadeRework::kHostageSpots[StockadeRework::HostageBit(
            StockadeRework::TRIO_DEXTREN, 0)].y));
        for (std::size_t i = 0; i < kHallBodyCount; ++i)
            CHECK(DungeonKit::Distance(kBodySpots[i], kGuardCorner) > 20.f);
        CHECK(arena.Contains(kGuardCorner, kChamberZ));
        // Spots cycle past the list from the first ring spot.
        CHECK(Near(BodySpot(0).x, kBodySpots[0].x));
        CHECK(Near(BodySpot(kBodySpots.size()).x, kBodySpots[kFirstCycleSpot].x));
        CHECK(Near(BodySpot(kBodySpots.size() + 1).y, kBodySpots[kFirstCycleSpot + 1].y));
        CHECK(Near(BodySpot(2 * kBodySpots.size() - kFirstCycleSpot).x, kBodySpots[kFirstCycleSpot].x));

        // Normal picks: farthest from the corner first, inmates only, lying only.
        std::vector<BodyView> bodies{ Hall(150.f, 100.f), Hall(158.f, 130.f), Hall(140.f, 100.f, false),
            Hall(152.f, 110.f) };
        BodyView guard;
        guard.kind = BodyKind::Guard;
        guard.at = Vec2{ 120.f, 80.f };
        bodies.push_back(guard);
        std::vector<std::size_t> picks = PickNormalBodies(bodies, 2);
        CHECK(picks.size() == 2);
        CHECK(picks.size() == 2 && picks[0] == 0 && picks[1] == 3);
        picks = PickNormalBodies(bodies, 10);
        CHECK(picks.size() == 3);   // the risen one and the guard never
        CHECK(picks.size() == 3 && picks[2] == 1);
        CHECK(PickNormalBodies(bodies, 0).empty());

        // Heroic picks: the bodies that count (slain Risen, guards, players) in book order, then the hall props that
        // never rose; cut at the count.
        BodyView player;
        player.kind = BodyKind::Player;
        bodies.push_back(player);
        bodies[3].raisedBefore = true;      // a slain Risen's corpse
        CHECK(HeroicLyingCount(bodies) == 3);
        picks = PickHeroicBodies(bodies, 100);
        CHECK(picks.size() == 5);
        CHECK(picks.size() == 5 && picks[0] == 3 && picks[1] == 4 && picks[2] == 5 && picks[3] == 0 && picks[4] == 1);
        picks = PickHeroicBodies(bodies, 2);
        CHECK(picks.size() == 2 && picks[0] == 3 && picks[1] == 4);
        picks = PickHeroicBodies(bodies, HeroicRaiseCount(HeroicLyingCount(bodies), 0));
        CHECK(picks.size() == 4 && picks[3] == 0);  // the three that count plus one new: the first prop
    }

    // R-1-A M1: the six hall props are not "every body in the room" on heroic. The first Draught raises one Risen,
    // the second the slain one plus one new, the third the two slain plus one new (SP: one at 10 s, two at 30, three
    // at 50); a dead guard adds his own body.
    void TestHeroicRaiseSequence()
    {
        std::vector<BodyView> bodies;
        for (std::size_t n = 0; n < kHallBodyCount; ++n)
            bodies.push_back(Hall(kBodySpots[n].x, kBodySpots[n].y));
        // A raise as the engine runs it: the picks rise (and are slain before the next one).
        auto raise = [&bodies]()
        {
            std::uint32_t const count = HeroicRaiseCount(HeroicLyingCount(bodies), 0);
            std::vector<std::size_t> picks = PickHeroicBodies(bodies, count);
            while (picks.size() < count)
            {
                bodies.push_back(Hall(0.f, 0.f));   // AddHallBody
                picks.push_back(bodies.size() - 1);
            }
            for (std::size_t i : picks)
                bodies[i].raisedBefore = true;      // rose, then slain: its corpse lies
            return picks;
        };
        CHECK(HeroicLyingCount(bodies) == 0);
        std::vector<std::size_t> picks = raise();
        CHECK(picks.size() == 1 && picks[0] == 0);
        picks = raise();
        CHECK(picks.size() == 2 && picks[0] == 0 && picks[1] == 1);
        picks = raise();
        CHECK(picks.size() == 3 && picks[2] == 2);
        BodyView guard;
        guard.kind = BodyKind::Guard;
        bodies.push_back(guard);
        picks = raise();
        CHECK(picks.size() == 5);   // three slain + the guard + one new
        CHECK(picks.size() == 5 && picks[3] == bodies.size() - 1 && picks[4] == 3);
        picks = raise();
        CHECK(picks.size() == 6 && picks[5] == 4);
        picks = raise();
        CHECK(picks.size() == 7 && picks[6] == 5);
        picks = raise();
        CHECK(picks.size() == 8);   // past the six props: AddHallBody
        CHECK(bodies.size() == kHallBodyCount + 1 + 1);   // the guard and one added body
        CHECK(picks.size() == 8 && picks[7] == bodies.size() - 1);
        // A live Risen is not lying.
        bodies[0].lying = false;
        CHECK(HeroicLyingCount(bodies) == 7);
    }

    void TestGuards()
    {
        // Rule 43: the fewest held first, then the nearest.
        std::vector<GuardView> guards(3);
        guards[0].at = Vec2{ 159.777f, 133.108f };
        guards[1].at = Vec2{ 161.236f, 133.457f };
        guards[2].at = Vec2{ 159.921f, 131.615f };
        Vec2 const from = kBodySpots[0];
        std::optional<std::size_t> pick = AssignGuard(guards, from);
        CHECK(pick && *pick == 2);  // the nearest of three free guards to the hall
        guards[2].held = 1;
        pick = AssignGuard(guards, from);
        CHECK(pick && *pick == 0);
        guards[0].held = 1;
        guards[1].held = 1;
        pick = AssignGuard(guards, from);
        CHECK(pick && *pick == 2);  // all held once: the nearest again
        CHECK(!AssignGuard({}, from));
        // Three Risen at once take three different guards.
        std::vector<GuardView> free(3);
        free[0].at = guards[0].at;
        free[1].at = guards[1].at;
        free[2].at = guards[2].at;
        std::set<std::size_t> taken;
        for (int n = 0; n < 3; ++n)
        {
            std::optional<std::size_t> const p = AssignGuard(free, from);
            CHECK(p.has_value());
            if (!p)
                continue;
            taken.insert(*p);
            ++free[*p].held;
        }
        CHECK(taken.size() == 3);
        // The trio's spots: three hostages within 2 yd of the corner (s10 STAGE-S0 Q3).
        for (std::uint32_t g = 0; g < StockadeRework::kGuardsPerTrio; ++g)
        {
            StockadeRework::Point3 const& s = StockadeRework::kHostageSpots[StockadeRework::HostageBit(
                StockadeRework::TRIO_DEXTREN, g)];
            CHECK(DungeonKit::Distance(s.XY(), kGuardCorner) <= 2.f);
        }
    }

    void TestSmallRules()
    {
        CHECK(CloudFearAllowed(std::nullopt, 0));
        CHECK(!CloudFearAllowed(std::optional<std::uint64_t>(1000), 6999));
        CHECK(CloudFearAllowed(std::optional<std::uint64_t>(1000), 7000));
        CHECK(VialFlightMs(0.f) == Tune::kVialMinFlightMs);
        CHECK(VialFlightMs(20.f) == 1000);
        CHECK(VialFlightMs(100.f) == Tune::kVialMaxFlightMs);
        CHECK(!GnawComplete(0, Tune::kGnawMs));
        CHECK(!GnawComplete(Tune::kGnawMs - Tune::kGnawCompleteSlackMs - 1, Tune::kGnawMs));
        CHECK(GnawComplete(Tune::kGnawMs - Tune::kGnawCompleteSlackMs, Tune::kGnawMs));
        CHECK(GnawComplete(Tune::kGnawMs, Tune::kGnawMs));
    }

    void TestClock()
    {
        BeatClock clock;
        CHECK(!clock.Due(0));
        clock.Start(0, Tune::kDraughtFirstMs);
        CHECK(!clock.Due(9999));
        CHECK(clock.Due(10000));
        clock.Fired(10000, Tune::kDraughtEveryMs);
        CHECK(clock.DueMs() == 30000);
        // Fired late (held behind a bar): never sooner than half a period from now (rule 11).
        clock.Fired(49000, Tune::kDraughtEveryMs);
        CHECK(clock.DueMs() == 59000);
        clock.Stop();
        CHECK(!clock.Due(100000));
    }
}

int main()
{
    TestSpells();
    TestTune();
    TestRaiseCounts();
    TestBodies();
    TestHeroicRaiseSequence();
    TestGuards();
    TestSmallRules();
    TestClock();
    return Report("stockade_dextren_test");
}
