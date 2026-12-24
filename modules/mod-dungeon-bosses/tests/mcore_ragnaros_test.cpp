// Host tests for RagnarosLogic.h (D10, Ragnaros): the beats on the fight's clock, the waves, the bands, the throws, the
// Sons, the seeds and the registry's load.
#include "../src/MoltenCore/RagnarosLogic.h"
#include "../src/MoltenCore/BrandsLogic.h"
#include "check.h"
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

using namespace McRagnaros;

namespace
{
    constexpr Vec2 kHim{ kRagnarosSpot.x, kRagnarosSpot.y };

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSlot()
    {
        CHECK(kSlot == SLOT_RAGNAROS);
        CHECK(kBossEntries[kSlot] == NPC_RAGNAROS);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
        CHECK(kSpellsRagnaros.first <= SPELL_SMASH_BAR && kSpellLast <= kSpellsRagnaros.last);
        CHECK(SPELL_METEOR_MARK == kSpellLast);
        CHECK(kCreaturesRagnaros.first <= NPC_LIVING_METEOR && NPC_MOLTEN_ELEMENTAL <= kCreaturesRagnaros.last);
        CHECK(kGameObjectsRagnaros.first <= GO_BURIED_SULFURAS && GO_BURIED_SULFURAS <= kGameObjectsRagnaros.last);
        // 1767 to 1769 are the drills'.
        CHECK(kDrillTagsRagnaros.first == TAG_SMASH && TAG_LANDING < 1767);
    }

    void TestBeats()
    {
        CHECK(BeatAt(Beat::Wrath, 0) == 5000 && BeatAt(Beat::Smash, 0) == 10000);
        CHECK(BeatAt(Beat::Trap, 0) == 17000 && BeatAt(Beat::Hand, 0) == 22000);
        CHECK(BeatAt(Beat::HandHint, 0) == 17000 && BeatAt(Beat::HandWarn, 0) == 21000);
        CHECK(BeatAt(Beat::Split, 0) == 90000 && BeatAt(Beat::Split, 1) == 215000);
        CHECK(BeatAt(Beat::Split, 2) == kNever);
        CHECK(BeatAt(Beat::SeedsStack, 0) == 42000 && BeatAt(Beat::Seeds, 0) == 45000);
        // The three seconds a Smash keeps: 2:10, 4:40, 7:10.
        std::set<std::uint32_t> slid;
        for (std::uint32_t n = 0; n < 20; ++n)
            if (BeatAt(Beat::Wrath, n) != Tune::kWrathFirstMs + n * Tune::kWrathEveryMs)
                slid.insert(BeatAt(Beat::Wrath, n));
        CHECK((slid == std::set<std::uint32_t>{ 132000, 282000, 432000 }));
        for (std::uint32_t n = 0; n < 20; ++n)
            for (std::uint32_t m = 0; m < 20; ++m)
                CHECK(BeatAt(Beat::Wrath, n) != BeatAt(Beat::Smash, m));

        BeatClock clock;
        CHECK(clock.Due(4999).empty());
        CHECK((clock.Due(5000) == std::vector<Beat>{ Beat::Wrath }));
        CHECK(clock.Due(5000).empty());
        CHECK((clock.Due(10050) == std::vector<Beat>{ Beat::Smash }));
        CHECK(clock.NextAt(Beat::Smash) == 40000);
        // A long update fires a beat once and stays on the grid.
        std::vector<Beat> const late = clock.Due(100000);
        CHECK(late.size() == kBeats);
        CHECK(late.front() == Beat::Split);
        CHECK(clock.NextAt(Beat::Smash) == 130000 && clock.NextAt(Beat::Wrath) == 105000);
        for (std::size_t i = 0; i < kBeats; ++i)
            CHECK(std::string(BeatName(static_cast<Beat>(i))) != "?");

        // The brands keep off the Smash.
        CHECK(MoltenCoreKit::InWindows(MoltenCoreKit::kBusySmash, BeatAt(Beat::Smash, 3) + 1000));
        CHECK(!MoltenCoreKit::InWindows(MoltenCoreKit::kBusySmash, BeatAt(Beat::Smash, 3) + 5000));
        CHECK(Tune::kSmashFollowMs + Tune::kSmashLockMs == 3000);
        CHECK(SplitYell(0) == SAY_SPLIT_FIRST && SplitYell(1) == SAY_SPLIT_SECOND);
    }

    void TestWaves()
    {
        std::array<float, 3> const w = WaveFacings({ 0.f, 0.f }, { 20.f, 0.f });
        Vec2 const out = DungeonKit::Advance({ 0.f, 0.f }, w[0], 10.f);
        Vec2 const left = DungeonKit::Advance({ 0.f, 0.f }, w[1], 10.f);
        Vec2 const right = DungeonKit::Advance({ 0.f, 0.f }, w[2], 10.f);
        CHECK(Near(out.x, 10.f) && Near(out.y, 0.f));
        CHECK(Near(left.x, 0.f) && Near(left.y, 10.f));
        CHECK(Near(right.x, 0.f) && Near(right.y, -10.f));
    }

    void TestBands()
    {
        for (std::size_t i = 1; i < kBands.size(); ++i)
            CHECK(kBands[i].inner == kBands[i - 1].outer);
        CHECK(kBands[0].inner == 0.f && kBands[2].outer == 60.f);
        CHECK(BandsAtOnce(1, true) == 0 && BandsAtOnce(2, false) == 1 && BandsAtOnce(3, false) == 2);
        CHECK(BandsAtOnce(2, true) == 2 && BandsAtOnce(3, true) == 2);
        CHECK(PickBands(0, 0, 5) == 0 && PickBands(3, 0, 5) == kBandAll);
        for (std::uint32_t const atOnce : { 1u, 2u })
        {
            std::uint32_t last = 0;
            std::set<std::uint32_t> seen;
            for (std::uint32_t roll = 0; roll < 60; ++roll)
            {
                std::uint32_t const mask = PickBands(atOnce, last, roll * 7 + 3);
                std::uint32_t bits = 0;
                for (std::uint32_t b = 1; b <= kBandFar; b <<= 1)
                    bits += (mask & b) ? 1 : 0;
                CHECK(bits == atOnce && mask != last && (mask & ~kBandAll) == 0);
                seen.insert(mask);
                last = mask;
            }
            CHECK(seen.size() == 3);
        }
        CHECK(FlamesWarnMs(kBandNear | kBandMiddle) == 5000 && FlamesWarnMs(kBandNear) == 3000);
        CHECK(FlamesWarnMs(kBandMiddle | kBandFar) == 3000);
        CHECK(SpellOfBand(0) == SPELL_FLAMES_NEAR && SpellOfBand(2) == SPELL_FLAMES_FAR);
    }

    void TestThrows()
    {
        Vec2 const boss{ 0.f, 0.f };
        std::vector<TrapSpot> const traps{ { 1, { 45.f, 1.f } }, { 2, { 38.f, 0.f } }, { 3, { 30.f, 10.f } } };
        std::optional<TrapSpot> const hit = FirstTrapOnFlight({ 30.f, 0.f }, boss, 20.f, traps, 3.f);
        CHECK(hit && hit->id == 2);
        CHECK(!FirstTrapOnFlight({ 10.f, 0.f }, boss, 20.f, traps, 3.f));
        CHECK(!FirstTrapOnFlight({ 30.f, 0.f }, boss, 20.f, {}, 3.f));
        CHECK(!FirstTrapOnFlight({ -30.f, 0.f }, boss, 20.f, traps, 3.f));

        std::optional<Vec2> const spot = LineUpSpot(boss, { 30.f, 0.f }, { 30.f, -20.f }, { { 2, { 38.f, 0.f } } });
        CHECK(spot && Near(spot->x, 30.f, 0.05f) && Near(spot->y, -Tune::kLineUpAsideYd, 0.05f));
        // The meteor is inside the carrier's circle, and the carrier's own flight passes the trap.
        CHECK(spot && DungeonKit::Distance(*spot, { 30.f, 0.f }) < Tune::kWrathYd);
        CHECK(spot && !FirstTrapOnFlight(*spot, boss, Tune::kThrowYd, { { 2, { 38.f, 0.f } } }, Tune::kTrapYd));
        CHECK(!LineUpSpot(boss, { 30.f, 0.f }, { 30.f, -20.f }, { { 2, { 0.f, 38.f } } }));
    }

    void TestTraps()
    {
        std::vector<TrapSpot> const traps{ { 1, { 40.f, 0.f } }, { 2, { 10.f, 0.f } } };
        ClearView v;
        CHECK(!TrapToClear(v, { 0.f, 0.f }, traps));
        v.offTankReady = true;
        std::optional<TrapSpot> t = TrapToClear(v, { 0.f, 0.f }, traps);
        CHECK(t && t->id == 2);
        t = TrapToClear(v, { 50.f, 0.f }, traps);
        CHECK(t && t->id == 1);
        CHECK(!TrapToClear(v, { 0.f, 0.f }, {}));
        v.sinceLastMs = Tune::kTrapClearEveryMs - 1;
        CHECK(!TrapToClear(v, { 0.f, 0.f }, traps));
        v.sinceLastMs = Tune::kTrapClearEveryMs;
        v.raidBusy = true;
        CHECK(!TrapToClear(v, { 0.f, 0.f }, traps));
        v.raidBusy = false;
        v.meteors = 1;                                  // two traps, both kept for the meteor
        CHECK(!TrapToClear(v, { 0.f, 0.f }, traps));
        v.meteors = 0;
        CHECK(TrapToClear(v, { 0.f, 0.f }, traps).has_value());
    }

    void TestSons()
    {
        for (int last = -1; last < 3; ++last)
        {
            std::set<std::size_t> seen;
            for (std::uint32_t roll = 0; roll < 30; ++roll)
            {
                std::size_t const i = PickSplitSpot(last, roll);
                CHECK(i < kSplitSpots.size() && int(i) != last);
                seen.insert(i);
            }
            CHECK(seen.size() == (last < 0 ? 3u : 2u));
        }
        for (Point3 const& p : kSonRise)
        {
            float const yd = DungeonKit::Distance(kHim, p.XY());
            CHECK(yd >= 49.f && yd <= 61.f);
            CHECK(RagnarosArena().Contains(p.XY(), p.z));
        }
        for (Point3 const& hammer : kSplitSpots)
        {
            CHECK(RagnarosArena().Contains(hammer.XY(), hammer.z));
            for (std::uint32_t const count : { 4u, 8u, 16u })
            {
                std::vector<Point3> const spots = SonSpots(hammer.XY(), count);
                CHECK(spots.size() == count);
                for (std::size_t i = 0; i < spots.size(); ++i)
                {
                    CHECK(DungeonKit::Distance(spots[i].XY(), hammer.XY()) >= Tune::kSonRiseMinYd - 1.f);
                    for (std::size_t k = 0; k < i; ++k)
                        CHECK(DungeonKit::Distance(spots[i].XY(), spots[k].XY()) >= 2.9f);
                }
            }
        }
        CHECK(SonCount(2) == 4 && SonCount(4) == 8 && SonCount(8) == 16);
        CHECK(Near(SonSpeed(100.f, 0.f), 4.f) && Near(SonSpeed(50.f, 0.f), 1.5f));
        CHECK(Near(SonSpeed(100.f, 50.f), 2.f) && Near(SonSpeed(100.f, 150.f), 0.f));

        std::vector<SonView> const sons{ { 11, 100.f, 30.f }, { 12, 40.f, 10.f }, { 13, 80.f, 20.f } };
        CHECK((SonOrder(sons, false) == std::vector<std::uint64_t>{ 12, 13, 11 }));
        CHECK((SonOrder(sons, true) == std::vector<std::uint64_t>{ 13, 11, 12 }));
        CHECK(SonOrder({}, true).empty());
        // An untouched Son is at the hammer long before he is back.
        CHECK(80.f / Tune::kSonRunSpeed * 1000.f < Tune::kSubmergedMs);
    }

    std::uint64_t SonOf(std::vector<GroupSon> const& all, std::uint8_t group)
    {
        for (GroupSon const& g : all)
            if (g.group == group)
                return g.son;
        return 0;
    }

    void TestSonGroups()
    {
        CHECK(Tune::kSonGroupPrio > Tune::kSonPrio && Tune::kSonPrio > 16);
        std::vector<SonView> sons{ { 11, 100.f, 60.f }, { 12, 100.f, 50.f }, { 13, 100.f, 70.f }, { 14, 40.f, 5.f } };

        // As many groups as running Sons: one each, the walking one is nobody's.
        std::vector<GroupSon> got = SonsByGroup(sons, { 2, 0, 1, 1, 0 }, {});
        CHECK(got.size() == 3 && SonOf(got, 0) == 12 && SonOf(got, 1) == 11 && SonOf(got, 2) == 13);

        // The order to the hammer changes: they stay on theirs.
        std::swap(sons[0].yards, sons[1].yards);
        std::vector<GroupSon> const same = SonsByGroup(sons, { 0, 1, 2 }, got);
        CHECK(SonOf(same, 0) == 12 && SonOf(same, 1) == 11 && SonOf(same, 2) == 13);

        // Fewer groups than running Sons: the nearest ones, and the next when one begins to walk or dies.
        got = SonsByGroup(sons, { 4, 6 }, {});
        CHECK(got.size() == 2 && SonOf(got, 4) == 11 && SonOf(got, 6) == 12);
        sons[0].healthPct = 50.f;
        got = SonsByGroup(sons, { 4, 6 }, got);
        CHECK(got.size() == 2 && SonOf(got, 4) == 13 && SonOf(got, 6) == 12);

        // More groups than running Sons double up, evenly.
        got = SonsByGroup(sons, { 0, 1, 2, 3 }, {});
        CHECK(got.size() == 4 && SonOf(got, 0) == SonOf(got, 2) && SonOf(got, 1) == SonOf(got, 3));
        CHECK(SonOf(got, 0) == 12 && SonOf(got, 1) == 13);

        // A dead group is gone from the answer, and its Son goes to the next free one.
        got = SonsByGroup(sons, { 1, 3 }, { { 0, 12 }, { 1, 13 } });
        CHECK(got.size() == 2 && SonOf(got, 0) == 0 && SonOf(got, 1) == 13 && SonOf(got, 3) == 12);

        // No bots (a raid of humans), or nothing that runs: SonOrder alone.
        CHECK(SonsByGroup(sons, {}, got).empty());
        for (SonView& s : sons)
            s.healthPct = 30.f;
        CHECK(SonsByGroup(sons, { 0, 1 }, got).empty());
        CHECK(SonsByGroup({}, { 0, 1 }, got).empty());

        // A slow that lands or fades puts the engine's 12 yd/s back; the script's own is left alone.
        CHECK(SonSpeedOff(6.f, SonSpeed(100.f, 50.f)) && SonSpeedOff(12.f, SonSpeed(40.f, 0.f)));
        CHECK(!SonSpeedOff(SonSpeed(100.f, 50.f) / 7.f * 7.f, SonSpeed(100.f, 50.f)));
    }

    struct Wave
    {
        std::uint32_t novas = 0;
        std::uint32_t left = 0;             // still on the way at 35 s
        float seconds = 0.f;                // the last Son is gone
    };

    // One intermission by the rules above: `raid` damage a second, half of it melee on the nearest Son, half ranged in
    // `groups` even groups (0: all of them on SonOrder's first). `swapS`: what a change of target costs. No slow.
    Wave RunSons(Vec2 hammer, std::uint32_t fives, float raid, float health, std::uint32_t groups, float swapS)
    {
        constexpr float kStep = 0.05f;
        std::vector<SonView> sons;
        for (Point3 const& at : SonSpots(hammer, SonCount(fives)))
            sons.push_back({ sons.size() + 1, 100.f, DungeonKit::Distance(at.XY(), hammer) });
        std::vector<std::uint8_t> ids;
        for (std::uint32_t g = 0; g < groups; ++g)
            ids.push_back(std::uint8_t(g));
        std::size_t const teams = 1 + std::max(1u, groups);
        std::vector<std::uint64_t> on(teams, 0);
        std::vector<float> readyAt(teams, 0.f);
        std::vector<GroupSon> plan;
        Wave out;
        while (!sons.empty() && out.seconds < float(Tune::kSubmergedMs) / 1000.f)
        {
            plan = SonsByGroup(sons, ids, plan);
            std::vector<std::uint64_t> want(teams, SonOrder(sons, true).front());
            want[0] = SonOrder(sons, false).front();
            for (GroupSon const& g : plan)
                want[1 + g.group] = g.son;
            for (std::size_t t = 0; t < teams; ++t)
            {
                if (on[t] != want[t])
                {
                    on[t] = want[t];
                    readyAt[t] = out.seconds + swapS;
                }
                if (out.seconds < readyAt[t])
                    continue;
                float const rate = t == 0 ? raid / 2.f : raid / 2.f / float(teams - 1);
                for (SonView& s : sons)
                    if (s.guid == want[t])
                        s.healthPct -= rate * kStep / health * 100.f;
            }
            for (SonView& s : sons)
                s.yards -= SonSpeed(s.healthPct, 0.f) * kStep;
            std::erase_if(sons, [&out](SonView const& s)
            {
                bool const there = s.healthPct > 0.f && s.yards <= Tune::kSonReachYd;
                out.novas += there ? 1 : 0;
                return there || s.healthPct <= 0.f;
            });
            out.seconds += kStep;
        }
        out.left = std::uint32_t(sons.size());
        return out;
    }

    // The predicted pace, both orders: a model, not a sim.
    void TestSonPace()
    {
        struct Row
        {
            bool heroic;
            float raid;                     // at 20 players
        };
        for (Row const& row : { Row{ false, 24800.f }, Row{ false, 28000.f }, Row{ false, 20500.f },
            Row{ false, 12500.f }, Row{ true, 31620.f }, Row{ true, 28000.f }, Row{ true, 20500.f },
            Row{ true, 12500.f } })
            for (std::uint32_t const fives : { 4u, 8u })
                for (float const swapS : { 0.f, 1.5f })
                {
                    std::printf("sons %s %u players %.0f swap %.1f s:", row.heroic ? "heroic" : "normal", fives * 5,
                        row.raid * float(fives) / 4.f, swapS);
                    for (std::uint32_t const groups : { 0u, fives, fives / 2 })
                    {
                        std::printf(" | %u groups", groups);
                        for (Point3 const& hammer : kSplitSpots)
                        {
                            Wave const w = RunSons(hammer.XY(), fives, row.raid * float(fives) / 4.f,
                                float(Tune::kSonHealth(row.heroic)), groups, swapS);
                            std::printf(" %.1fs/%u+%u", w.seconds, w.novas, w.left);
                            // At the design's damage nobody gets there, whoever takes which, if a swap costs nothing.
                            if (swapS == 0.f && row.raid == (row.heroic ? 31620.f : 24800.f))
                                CHECK(w.novas == 0 && w.left == 0 && w.seconds < 25.5f);
                        }
                    }
                    std::printf("\n");
                }
    }

    void TestSeeds()
    {
        std::vector<Vec2> const seeds{ { 0.f, 0.f }, { 1.f, 0.f }, { 20.f, 0.f } };
        CHECK(SeedsOn({ 5.f, 0.f }, seeds) == 2);
        CHECK(SeedsOn({ 10.5f, 0.f }, seeds) == 3);
        CHECK(SeedsOn({ -13.f, 0.f }, seeds) == 0);
        CHECK(SeedRings(seeds).size() == 2);
        CHECK(SeedRings({}).empty());
        // The first ones of a stage 3 that began at about 4:10.
        CHECK(BeatAt(Beat::Seeds, 5) == 270000);
    }

    void TestNumbers()
    {
        CHECK(Near(Tune::kSmashPct(false), 60.f) && Near(Tune::kSmashPct(true), 70.f));
        CHECK(Near(Tune::kSupernovaPct(false), 35.f) && Near(Tune::kSupernovaPct(true), 50.f));
        CHECK(Tune::kSonHealth(false) == 75000 && Tune::kSonHealth(true) == 95000);
        CHECK(Tune::kMeteorSpeed > 3.5f && Tune::kMeteorSpeed < 7.f);
        // 40 players, all seven brands: well under the map's cap.
        CHECK(PeakMechanics(8, 4, true) + 19 < 256);
        CHECK(PeakMechanics(8, 4, false) < PeakMechanics(8, 4, true));
    }
}

int main()
{
    TestSlot();
    TestBeats();
    TestWaves();
    TestBands();
    TestThrows();
    TestTraps();
    TestSons();
    TestSonGroups();
    TestSonPace();
    TestSeeds();
    TestNumbers();
    return Report("mcore_ragnaros_test");
}
