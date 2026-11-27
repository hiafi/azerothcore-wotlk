// Host tests for ReveloshLogic.h (Uldaman D1, Revelosh (6910)): the surge colors (never one twice in a row, two or
// three when Overcharged), the Wild Bolt's reroll off a locked school, the Arc Lattice pairs, the Grounded Shaft's arc
// target and Static, the Shaft's throw (section 7 #26 (a)), the beat clock (rule 11), the spark ceiling (rule 44),
// the ids and the timers (rule 24).
#include "../src/Uldaman/ReveloshLogic.h"
#include "check.h"
#include <cmath>
#include <set>

using namespace UldamanRevelosh;

namespace
{
    float Deg(float d)
    {
        return d * DungeonKit::kPi / 180.f;
    }

    void TestIds()
    {
        CHECK(kSpellSlice.first == 214740 && kSpellSlice.last == 214779);
        CHECK(SPELL_WILD_BOLT_ARCANE == 214740);
        CHECK(SPELL_SPARK_TOUCH_RED == 214740 + kSpellCount - 1);
        CHECK(kSpellCount <= kSpellSlice.Size());
        // The drill's tags 1-6 (MechanicDrill.h kUlTag*), in the Revelosh block 1-19.
        CHECK(kDrillTags.size() == 6);
        for (DrillTag const& t : kDrillTags)
            CHECK(t.tag >= 1 && t.tag <= 19);
        CHECK(TAG_OVERCHARGED_PULSE <= 19);
        // Texts 0-9 (SP's lines).
        CHECK(SAY_AGGRO == 0 && SAY_DEATH == 9 && EMOTE_SHAFT == 8);
        CHECK(UldamanRework::NPC_GROUNDED_SHAFT == 301210 && UldamanRework::NPC_WILD_SPARK == 301211);
    }

    void TestTimers()
    {
        // Rule 24: every warning at least 1.5 s; the Shaft's cadence is its warning + 0.5 s (RB-29).
        CHECK(Tune::kSurgeCastMs >= UldamanRework::kWarningFloorMs);
        CHECK(Tune::kCommandCastMs >= UldamanRework::kWarningFloorMs);
        CHECK(Tune::kSparkWarnMs >= UldamanRework::kWarningFloorMs);
        CHECK(Tune::kShaftArcEveryMs >= UldamanRework::kWarningFloorMs + 500);
        // SP: surges every 18 / 14 s from 8 s; Command halfway between them (17 / 15 s first).
        CHECK(Tune::kSurgeEveryMs(false) == 18000 && Tune::kSurgeEveryMs(true) == 14000);
        CHECK(Tune::kCommandFirstMs(false) == Tune::kSurgeFirstMs + Tune::kSurgeEveryMs(false) / 2);
        CHECK(Tune::kCommandFirstMs(true) == Tune::kSurgeFirstMs + Tune::kSurgeEveryMs(true) / 2);
        CHECK(Tune::kCommandEveryMs(false) == Tune::kSurgeEveryMs(false));
        CHECK(Tune::kCommandEveryMs(true) == Tune::kSurgeEveryMs(true));
        // The Command bar never overlaps a surge bar on a clean timeline (both 3 s, half a period apart).
        CHECK(Tune::kSurgeEveryMs(true) / 2 >= Tune::kSurgeCastMs + Tune::kCommandCastMs / 2);
        // The Shaft window: throw + stun + walk is about SP's 13 s, the walk capped (RB-4).
        float const walkMs = Tune::kThrowYd / Tune::kWalkBackSpeed * 1000.f;
        CHECK(walkMs <= float(Tune::kWalkBackMaxMs));
        CHECK(Tune::kStunMs == 3000);
        CHECK(Tune::kShaftFirstMs == 30000 && Tune::kShaftEveryMs == 40000);
        // SP percentages.
        CHECK(Tune::kBluePct(false) == 25.f && Tune::kBluePct(true) == 40.f);
        CHECK(Tune::kGoldPct(false) == 40.f && Tune::kGoldPct(true) == 45.f);
        CHECK(Tune::kRedPct(false) == 40.f && Tune::kRedPct(true) == 70.f);
        CHECK(Tune::kShaftArcPct(false) == 10.f && Tune::kShaftArcPct(true) == 15.f);
        CHECK(Tune::kSparkPct == 35.f && Tune::kOverchargedPulsePct == 25.f);
    }

    void TestSurgeColors()
    {
        CHECK(SurgeColorCount(false, false) == 1 && SurgeColorCount(false, true) == 1);
        CHECK(SurgeColorCount(true, false) == 2 && SurgeColorCount(true, true) == 3);

        // One color: never the last surge's color, and each of the other two is reachable.
        for (uint8_t last = 0; last < 3; ++last)
        {
            uint8_t const lastMask = static_cast<uint8_t>(1u << last);
            std::set<uint8_t> seen;
            for (uint32_t roll = 0; roll < 500; ++roll)
            {
                uint8_t const m = PickSurgeColors(lastMask, 1, roll * 2654435761u);
                CHECK(CountOf(m) == 1);
                CHECK(!(m & lastMask));
                seen.insert(m);
            }
            CHECK(seen.size() == 2);
        }
        // After a double, a single takes the one color left.
        for (uint32_t roll = 0; roll < 100; ++roll)
            CHECK(PickSurgeColors(0x3, 1, roll) == 0x4);
        // Two colors after a single: the two fresh ones.
        for (uint32_t roll = 0; roll < 300; ++roll)
        {
            uint8_t const m = PickSurgeColors(0x1, 2, roll * 40503u);
            CHECK(CountOf(m) == 2);
            CHECK(m == 0x6);
        }
        // Three: all of them, whatever came before.
        for (uint8_t last = 0; last < 8; ++last)
            CHECK(PickSurgeColors(last, 3, 12345u) == kAllColors);
        // After a triple, a single is any color (none is fresh).
        std::set<uint8_t> afterTriple;
        for (uint32_t roll = 0; roll < 300; ++roll)
            afterTriple.insert(PickSurgeColors(kAllColors, 1, roll * 2654435761u));
        CHECK(afterTriple.size() == 3);
        // A long random run never repeats a single color twice in a row.
        uint8_t last = 0;
        for (uint32_t i = 0; i < 1000; ++i)
        {
            uint8_t const m = PickSurgeColors(last, 1, i * 7919u + 17u);
            CHECK(m != last);
            last = m;
        }
    }

    void TestBoltSchool()
    {
        // No lockout: all four reachable.
        std::set<std::size_t> seen;
        for (uint32_t roll = 0; roll < 40; ++roll)
        {
            auto const pick = PickBoltSchool(0, roll);
            CHECK(pick.has_value());
            if (pick)
                seen.insert(*pick);
        }
        CHECK(seen.size() == 4);
        // A Shadow lockout (the kicked Command, 0x20) locks no bolt school.
        for (uint32_t roll = 0; roll < 40; ++roll)
            CHECK(PickBoltSchool(0x20, roll).has_value());
        // A locked Nature (0x08): never the Nature bolt.
        for (uint32_t roll = 0; roll < 100; ++roll)
        {
            auto const pick = PickBoltSchool(0x08, roll);
            CHECK(pick && kBoltSchoolMasks[*pick] != 0x08);
            CHECK(pick && kBoltSpells[*pick] != SPELL_WILD_BOLT_NATURE);
        }
        // Three locked: the one left; all four locked: none (the bolt waits).
        CHECK(PickBoltSchool(0x40 | 0x04 | 0x10, 99) == std::optional<std::size_t>(3));
        CHECK(!PickBoltSchool(0x40 | 0x04 | 0x10 | 0x08, 0).has_value());
    }

    void TestArcPairs()
    {
        // Tank and two melee on the boss at 5 yd, 120 degrees apart: 8.7 yd from each other, no arc (SP M1 Space).
        std::vector<Vec2> ring;
        for (int i = 0; i < 3; ++i)
            ring.push_back({ 5.f * std::cos(Deg(120.f * float(i))), 5.f * std::sin(Deg(120.f * float(i))) });
        CHECK(ArcPairs(ring, Tune::kBlueYd).empty());
        // A stacked pair and a third 6 yd off them: three pairs.
        std::vector<Vec2> pts{ { 0.f, 0.f }, { 0.5f, 0.f }, { 0.f, 6.f } };
        CHECK(ArcPairs(pts, Tune::kBlueYd).size() == 3);
        // Exactly 7 yd still arcs; 7.1 does not.
        CHECK(ArcPairs({ { 0.f, 0.f }, { 7.f, 0.f } }, Tune::kBlueYd).size() == 1);
        CHECK(ArcPairs({ { 0.f, 0.f }, { 7.1f, 0.f } }, Tune::kBlueYd).empty());
        // Five stacked players: ten arcs, four per player.
        std::vector<Vec2> stack(5, Vec2{ 1.f, 1.f });
        CHECK(ArcPairs(stack, Tune::kBlueYd).size() == 10);
    }

    void TestShaftArcs()
    {
        Vec2 const shaft{ 0.f, 0.f };
        // The nearest within 10 yd takes it alone.
        std::vector<Vec2> pts{ { 9.f, 0.f }, { 3.f, 0.f }, { 20.f, 0.f } };
        auto t = ShaftArcTargets(shaft, pts, Tune::kShaftSoakYd);
        CHECK(t.size() == 1 && t.front() == 1);
        // Nobody within 10 yd: everyone, the same.
        std::vector<Vec2> far{ { 11.f, 0.f }, { 0.f, 15.f }, { -30.f, 2.f } };
        t = ShaftArcTargets(shaft, far, Tune::kShaftSoakYd);
        CHECK(t.size() == 3);
        CHECK(ShaftArcTargets(shaft, {}, Tune::kShaftSoakYd).empty());
        // Static: +50% a stack on the arc; SP's highest hit, 15% at five stacks, is 52.5% (under 75%).
        CHECK(std::fabs(ShaftArcPct(15.f, 0) - 15.f) < 0.001f);
        CHECK(std::fabs(ShaftArcPct(15.f, 2) - 30.f) < 0.001f);
        CHECK(std::fabs(ShaftArcPct(15.f, 5) - 52.5f) < 0.001f);
        CHECK(ShaftArcPct(15.f, 5) < 75.f);
        // Normal: six arcs at 10% is SP's 60% for one soaker.
        CHECK(std::fabs(6.f * Tune::kShaftArcPct(false) - 60.f) < 0.001f);
        CHECK(Tune::kStaticClaimCap == 3);
    }

    void TestThrow()
    {
        // NAVMESH's walls from his spawn by 30 degrees (appendix D1, reach minus 1 yd at a wall): only bearings 60-150
        // and 210 take the full 12 yd.
        std::vector<ThrowCandidate> c;
        float const wall[12] = { 5.8f, 10.5f, 12.f, 12.f, 12.f, 12.f, 9.f, 12.f, 10.f, 8.5f, 9.f, 7.f };
        for (int i = 0; i < 12; ++i)
            c.push_back({ Deg(30.f * float(i)), wall[i] });
        // Facing north (0): away is 180 (a wall at 10 yd); 150 and 210 are both 30 off: either.
        auto pick = PickThrow(Deg(180.f), c, Tune::kThrowYd, Tune::kThrowMinYd);
        CHECK(pick && (*pick == 5 || *pick == 7));
        // Facing west (90): away is 270 (8.5 yd); the nearest full bearing is 210 (60 off).
        pick = PickThrow(Deg(270.f), c, Tune::kThrowYd, Tune::kThrowMinYd);
        CHECK(pick && *pick == 7);
        // Facing south (180): away 0 (wall at 5.8); the nearest full bearing is 60.
        pick = PickThrow(Deg(0.f), c, Tune::kThrowYd, Tune::kThrowMinYd);
        CHECK(pick && *pick == 2);
        // No full throw anywhere: the longest reach wins.
        std::vector<ThrowCandidate> shortOnes{ { 0.f, 4.f }, { Deg(90.f), 9.f }, { Deg(180.f), 6.f } };
        pick = PickThrow(Deg(180.f), shortOnes, Tune::kThrowYd, Tune::kThrowMinYd);
        CHECK(pick && *pick == 1);
        // Nothing reaches the minimum: no throw (he is stunned where he stands).
        std::vector<ThrowCandidate> walled{ { 0.f, 1.f }, { Deg(90.f), 2.f } };
        CHECK(!PickThrow(0.f, walled, Tune::kThrowYd, Tune::kThrowMinYd).has_value());
        // AngleBetween wraps.
        CHECK(std::fabs(AngleBetween(Deg(350.f), Deg(10.f)) - Deg(20.f)) < 0.001f);
    }

    void TestClocks()
    {
        // Rule 11: a beat that came on time keeps its cadence; a late one is never due again within half a period.
        CHECK(NextDue(8000, 18000, 8000) == 26000);
        CHECK(NextDue(8000, 18000, 30000) == 39000);
        // SP's timeline on normal: surges at 8, 26 and (after the 13 s plant at 30) 57; Commands at 17, then 48.
        uint32_t const plant = 13000;
        CHECK(Tune::kSurgeFirstMs + 2 * Tune::kSurgeEveryMs(false) + plant == 57000);
        CHECK(Tune::kCommandFirstMs(false) + Tune::kCommandEveryMs(false) + plant == 48000);
    }

    void TestSparks()
    {
        CHECK(SparkCanSpawn(0));
        CHECK(SparkCanSpawn(Tune::kSparkCeiling - 1));
        CHECK(!SparkCanSpawn(Tune::kSparkCeiling));
        // Ruling 36: no design cap; the ceiling sits far above a 90 s kill's 25-40.
        CHECK(Tune::kSparkCeiling >= 40);
        CHECK(Tune::kSparkSpawnMinYd > Tune::kSparkYd + 1.f);
        CHECK(Tune::kSparkLegMinYd < Tune::kSparkLegMaxYd);
    }
}

int main()
{
    TestIds();
    TestTimers();
    TestSurgeColors();
    TestBoltSchool();
    TestArcPairs();
    TestShaftArcs();
    TestThrow();
    TestClocks();
    TestSparks();
    return Report("uldaman_revelosh_test");
}
