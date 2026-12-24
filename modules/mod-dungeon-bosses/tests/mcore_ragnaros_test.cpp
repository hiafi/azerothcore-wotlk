// Host tests for RagnarosLogic.h (D10, Ragnaros): the beats on the fight's clock, the waves, the bands and the Wraths
// that wait for them, the throws and their aim, the melee's places, the Sons, the seeds and the registry's load.
#include "../src/MoltenCore/RagnarosLogic.h"
#include "../src/MoltenCore/BrandsLogic.h"
#include "../src/MoltenCore/RagnarosFloor.h"
#include "check.h"
#include "mcore_ragnaros_heights.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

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
        CHECK(FlamesWarnMs(kBandNear | kBandMiddle) == 7000 && FlamesWarnMs(kBandNear) == 3000);
        CHECK(FlamesWarnMs(kBandMiddle | kBandFar) == 3000 && FlamesWarnMs(kBandNear | kBandFar) == 3000);
        CHECK(BandsIn(0) == 0 && BandsIn(kBandFar) == 1);
        CHECK(BandsIn(kBandNear | kBandFar) == 2 && BandsIn(kBandAll) == 3);
        // Bands that touch are one shape, near and far stay two; the shapes cover the very ground of the bands.
        auto const shapes = [](std::uint32_t mask, std::vector<std::pair<float, float>> const& want)
        {
            std::vector<std::pair<float, float>> has;
            for (Band const& b : FlameShapes(mask))
                has.emplace_back(b.inner, b.outer);
            return has == want;
        };
        CHECK(shapes(0, {}) && shapes(kBandNear, { { 0.f, 30.f } }) && shapes(kBandMiddle, { { 30.f, 48.f } }));
        CHECK(shapes(kBandFar, { { 48.f, 60.f } }) && shapes(kBandNear | kBandMiddle, { { 0.f, 48.f } }));
        CHECK(shapes(kBandMiddle | kBandFar, { { 30.f, 60.f } }) && shapes(kBandAll, { { 0.f, 60.f } }));
        CHECK(shapes(kBandNear | kBandFar, { { 0.f, 30.f }, { 48.f, 60.f } }));
        // Where the long warning does not fit the raid gets another pair, whatever burned last.
        for (std::uint32_t last = 0; last <= kBandAll; ++last)
            for (std::uint32_t roll = 0; roll < 6; ++roll)
            {
                std::uint32_t const mask = PickBands(2, last, roll, false);
                CHECK(BandsIn(mask) == 2 && mask != last && mask != (kBandNear | kBandMiddle));
            }
        // Only the seeds' call stands in its way: at 4:24 and 5:54.
        for (std::uint32_t n = 0; n < 14; ++n)
        {
            std::uint32_t const at = BeatAt(Beat::Flames, n);
            CHECK(LongFireFits(at, false));
            CHECK(LongFireFits(at, true) == (at % 90000 != 84000));
        }
        CHECK(!LongFireFits(264000, true) && !LongFireFits(354000, true) && LongFireFits(324000, true));

        // Two bands in stage 3 too, up to the wall: none is marked as it burns, and none after it.
        CHECK(!FlamesCome(114000, 112000, kNever) && FlamesCome(114000, 111000, kNever));
        CHECK(FlamesCome(264000, 240000, 240000 + Tune::kWallAfterMs));
        CHECK(FlamesCome(354000, 241000, 361000) && !FlamesCome(354000, 240000, 360000));
        for (std::uint32_t t = 0; t <= Tune::kWallEveryMs; t += 100)
            CHECK(!FlamesCome(384000, 240000, 384000 + t));
        CHECK(SpellOfBand(0) == SPELL_FLAMES_NEAR && SpellOfBand(2) == SPELL_FLAMES_FAR);
    }

    // Ruling R1, over every fight: he is back from each dive at any moment from its first second to its last, with
    // every pair of bands. What the boss does (Fire) with the clock's own beats.
    void TestWrathWaits()
    {
        // The rule alone.
        CHECK(WrathAfterFire(5000, 9000, kBandNear) == 5000 && WrathAfterFire(5000, kNever, kBandAll) == 5000);
        CHECK(WrathAfterFire(5000, 9000, kBandNear | kBandFar) == 9000);
        CHECK(WrathAfterFire(9000, 9000, kBandNear | kBandFar) == 9000);

        for (bool const heroic : { false, true })
        {
            // Due, and when it comes with a pair of 3 s and with near and middle (0: never waits).
            std::map<std::uint32_t, std::array<std::uint32_t, 2>> waits;
            // The ones left out: how many of the fights with a due one of theirs lose it, for either pair.
            std::map<std::uint32_t, std::array<std::uint32_t, 2>> dropped;
            for (std::uint32_t back2 = 95000; back2 <= 129000; back2 += 1000)
                for (std::uint32_t back3 = 220000; back3 <= 254000; back3 += 1000)
                    for (std::size_t kind = 0; kind < 2; ++kind)
                    {
                        std::uint32_t const wall = back3 + Tune::kWallAfterMs;
                        auto const stageAt = [&](std::uint32_t t) { return t < 90000 ? 1u : t < back3 ? 2u : 3u; };
                        auto const up = [&](std::uint32_t t)
                            { return t < 90000 || (t >= back2 && t < 215000) || t >= back3; };
                        // Every fire of this fight, then every Wrath.
                        std::vector<std::array<std::uint32_t, 3>> fires;    // from, to, mask
                        for (std::uint32_t n = 0; BeatAt(Beat::Flames, n) < 420000; ++n)
                        {
                            std::uint32_t const at = BeatAt(Beat::Flames, n);
                            std::uint32_t const stage = stageAt(at);
                            std::uint32_t const many = BandsAtOnce(stage, heroic);
                            if (!up(at) || !many
                                || !FlamesCome(at, stage == 3 ? back3 : back2, stage == 3 ? wall : kNever))
                                continue;
                            bool const fits = LongFireFits(at, heroic && stage == 3);
                            std::uint32_t const mask = many == 1 ? kBandNear
                                : kind == 1 && fits ? kBandNear | kBandMiddle : kBandNear | kBandFar;
                            fires.push_back({ at, at + FlamesWarnMs(mask), mask });
                        }
                        std::vector<std::uint32_t> came;
                        std::size_t due = 0;
                        std::size_t left = 0;
                        for (std::uint32_t n = 0; BeatAt(Beat::Wrath, n) < 420000; ++n)
                        {
                            std::uint32_t const at = BeatAt(Beat::Wrath, n);
                            if (!up(at))
                                continue;
                            ++due;
                            auto const fire = std::find_if(fires.begin(), fires.end(), [at](auto const& f)
                                { return f[0] <= at && at < f[1]; });
                            bool const seeds = heroic && stageAt(at) == 3;
                            std::uint32_t const slot = fire == fires.end() ? WrathSlot(at, kNever, 0, seeds)
                                : WrathSlot(at, (*fire)[1], (*fire)[2], seeds);
                            // What the boss asks of his clock (Fire): the beat after this one.
                            std::uint32_t const next = BeatAt(Beat::Wrath, n + 1);
                            if (WrathDropped(at, slot, next))
                            {
                                CHECK(slot > at && slot + Tune::kWrathMs + Tune::kWrathDropMs > next);
                                ++left;
                                ++dropped[at][(*fire)[2] == (kBandNear | kBandMiddle)];
                                // The next one comes all the same: he is up, and no fire holds it up.
                                CHECK(up(next) && std::none_of(fires.begin(), fires.end(), [next](auto const& f)
                                    { return f[0] <= next && next < f[1] && BandsIn(f[2]) >= 2; }));
                                continue;
                            }
                            CHECK(slot == at || slot + Tune::kWrathMs + Tune::kWrathDropMs <= next);
                            came.push_back(slot);
                            if (slot == at)
                            {
                                // Never one while two bands are marked.
                                CHECK(fire == fires.end() || BandsIn((*fire)[2]) == 1);
                                continue;
                            }
                            waits[at][(*fire)[2] == (kBandNear | kBandMiddle)] = slot;
                            // Not lost: he is up for all of it, in the stage it was due in.
                            CHECK(slot >= (*fire)[1] && up(slot) && up(slot + kWrathTakesMs)
                                && stageAt(slot + kWrathTakesMs) == stageAt(at));
                            // It meets nothing: its circles and throws, against each beat from its call to its end.
                            auto const free = [slot](std::uint32_t from, std::uint32_t to)
                                { return to <= slot || from >= slot + kWrathTakesMs; };
                            for (std::uint32_t k = 0; k < 20; ++k)
                            {
                                std::uint32_t const smash = BeatAt(Beat::Smash, k);
                                CHECK(free(smash, smash + 3000));
                                CHECK(free(BeatAt(Beat::HandWarn, k), BeatAt(Beat::Hand, k) + 1100));
                                CHECK(free(BeatAt(Beat::Trap, k), BeatAt(Beat::Trap, k) + 2000));
                                if (seeds)
                                    CHECK(free(BeatAt(Beat::SeedsStack, k), BeatAt(Beat::Seeds, k) + 8000));
                            }
                            for (auto const& f : fires)
                                CHECK(free(f[0], f[1]));
                        }
                        // Not lost and not doubled: each due one once, in order, the last over before the next.
                        CHECK(came.size() + left == due && left <= 1);
                        for (std::size_t i = 1; i < came.size(); ++i)
                            CHECK(came[i] >= came[i - 1] + kWrathTakesMs);
                    }
            std::printf("wraths that wait, %s:", heroic ? "heroic" : "normal");
            for (auto const& [at, slots] : waits)
                std::printf(" %.0f to %.1f/%.1f", at / 1000.f, slots[0] / 1000.f, slots[1] / 1000.f);
            std::printf(" (3 s pairs / near and middle)\n");
            std::printf("wraths left out, %s:", heroic ? "heroic" : "normal");
            for (auto const& [at, fights] : dropped)
                std::printf(" %.0f in %u/%u of %u fights", at / 1000.f, fights[0], fights[1], 35u * 35u);
            std::printf("%s\n", dropped.empty() ? " none" : "");
            CHECK(heroic ? dropped.size() == 1 && dropped.begin()->first == 355000 && dropped[355000][0]
                && !dropped[355000][1] : dropped.empty());
            using Row = std::pair<std::uint32_t const, std::array<std::uint32_t, 2>>;
            std::vector<Row> const want = heroic
                ? std::vector<Row>{ { 180000, { 0, 181000 } }, { 205000, { 207000, 211000 } },
                    { 330000, { 0, 331000 } } }
                : std::vector<Row>{ { 330000, { 0, 331000 } }, { 355000, { 357000, 361000 } } };
            CHECK(waits.size() == want.size() && std::equal(waits.begin(), waits.end(), want.begin()));
        }
    }

    // A Wrath that waited is left out when it would land within 10 s of the next one's call, never one that did not.
    void TestWrathDropped()
    {
        CHECK(!WrathDropped(355000, 355000, 356000) && !WrathDropped(355000, 368000, 380000));
        CHECK(WrathDropped(355000, 368001, 380000) && WrathDropped(355000, 373100, 380000));
        CHECK(!WrathDropped(355000, 373100, kNever));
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
        // The controls: the nearest six, whatever their health.
        CHECK((SonsToControl(sons) == SonOrder(sons, false)) && SonsToControl({}).empty());
        std::vector<SonView> many;
        for (std::uint64_t g = 1; g <= 16; ++g)
            many.push_back({ g, 100.f, 100.f - float(g) });
        CHECK((SonsToControl(many) == std::vector<std::uint64_t>{ 16, 15, 14, 13, 12, 11 }));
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

    // A meteor hunts a bot that is led by the rule, or only runs, until a Wrath lands 12 s on. The bot answers a word
    // after 0.75 s. Out: the throw would carry it over a trap / it reached its bot.
    struct Hunt
    {
        bool overTrap = false;
        bool touched = false;
        bool led = false;
    };

    Hunt RunHunt(Vec2 meteor, Vec2 prey, std::vector<TrapSpot> const& traps, std::vector<Vec2> const& others, bool lead)
    {
        constexpr std::uint32_t kStep = 50;
        constexpr std::uint32_t kDelay = 750;
        Hunt out;
        MeteorLead led;
        std::vector<std::pair<std::uint32_t, std::optional<Vec2>>> words;   // when heard: a place, or run
        std::optional<Vec2> goal;
        for (std::uint32_t now = 0; now < 12000; now += kStep)
        {
            if (lead && now % 250 == 0)
            {
                MeteorLead::Step const step = led.Update(LeadView{ kHim, meteor, prey, 12000 - now, traps, others },
                    [](Vec2, Vec2) { return true; });
                if (step == MeteorLead::Step::Go)
                    words.push_back({ now + kDelay, led.Plan().wait });
                else if (step == MeteorLead::Step::Stop)
                    words.push_back({ now + kDelay, std::nullopt });
                out.led = out.led || step == MeteorLead::Step::Go;
            }
            while (!words.empty() && words.front().first <= now)
            {
                goal = words.front().second;
                words.erase(words.begin());
            }
            float const yards = 7.f * kStep / 1000.f;
            if (goal)
                prey = DungeonKit::Advance(prey, DungeonKit::BearingTo(prey, *goal),
                    std::min(yards, DungeonKit::Distance(prey, *goal)));
            else if (DungeonKit::Distance(meteor, prey) < Tune::kMeteorFleeYd)
            {
                // Away from it, but round him where that way ends in the lava.
                float bearing = DungeonKit::BearingTo(meteor, prey);
                for (float turn = 0.f; turn < 3.f; turn += 0.2f)
                    for (float const side : { turn, -turn })
                    {
                        float const at = DungeonKit::Distance(kHim, DungeonKit::Advance(prey, bearing + side, 10.f));
                        if (at < 58.f && at > 15.f)
                        {
                            bearing += side;
                            turn = 3.f;
                            break;
                        }
                    }
                prey = DungeonKit::Advance(prey, bearing, yards);
            }
            meteor = DungeonKit::Advance(meteor, DungeonKit::BearingTo(meteor, prey),
                Tune::kMeteorSpeed * kStep / 1000.f);
            out.touched = out.touched || DungeonKit::Distance(meteor, prey) <= Tune::kMeteorReachYd;
        }
        out.overTrap = FirstTrapOnFlight(meteor, kHim, Tune::kThrowYd, traps, Tune::kTrapYd).has_value();
        return out;
    }

    void TestLead()
    {
        auto at = [](float bearing, float yards) { return DungeonKit::Advance(kHim, bearing, yards); };
        std::vector<TrapSpot> const one{ { 7, at(0.f, 45.f) } };
        auto clear = [](Vec2, Vec2) { return true; };
        // 24 yd round him, the Wrath as far off in time as the meteor's way: the bot waits past the place before it.
        LeadView v{ kHim, at(0.8f, 32.f), at(0.35f, 32.f), 0, one, {} };
        v.landsInMs = std::uint32_t(DungeonKit::Distance(v.meteor, at(0.f, 32.f)) / Tune::kMeteorSpeed * 1000.f);
        std::optional<LeadPlan> const plan = LeadOver(v, one[0], 13.f);
        CHECK(plan && plan->trap == 7 && Near(DungeonKit::Distance(plan->rest, at(0.f, 32.f)), 0.f, 0.05f));
        CHECK(plan && Near(DungeonKit::Distance(plan->rest, plan->wait), Tune::kLeadGapYd, 0.05f));
        CHECK(plan && Near(DungeonKit::Distance(v.meteor, plan->wait),
            DungeonKit::Distance(v.meteor, plan->rest) + Tune::kLeadGapYd, 0.05f));
        // Too early; too late; somebody where it would wait; a trap there; on the wrong side of the meteor; a trap
        // that leaves no room before it.
        LeadView w = v;
        w.landsInMs += 1500;
        CHECK(!LeadOver(w, one[0], 13.f));
        w.landsInMs = 1500;
        CHECK(!LeadOver(w, one[0], 13.f));
        w = v;
        w.others.push_back(DungeonKit::Advance(plan->wait, 1.f, 8.f));
        CHECK(!LeadOver(w, one[0], 13.f));
        w.others = { DungeonKit::Advance(plan->wait, 1.f, 9.5f) };
        CHECK(LeadOver(w, one[0], 13.f).has_value());
        w = v;
        w.traps.push_back({ 8, DungeonKit::Advance(plan->wait, 1.f, 3.5f) });
        CHECK(!LeadOver(w, one[0], 13.f));
        w = v;
        w.prey = at(1.2f, 32.f);
        CHECK(!LeadOver(w, one[0], 13.f));
        CHECK(!LeadOver(v, { 9, at(0.f, 12.f) }, 13.f));

        // The steps: sent once, kept while the place stands, sent again when it moves, and run again as it is near, as
        // the floor is no good or as nobody may be led.
        MeteorLead lead;
        CHECK(lead.Update(v, [](Vec2, Vec2) { return false; }) == MeteorLead::Step::None && !lead.Active());
        CHECK(lead.Update(v, clear) == MeteorLead::Step::Go && lead.Active());
        CHECK(lead.Update(v, clear) == MeteorLead::Step::Keep);
        w = v;
        w.prey = DungeonKit::Advance(v.meteor, DungeonKit::BearingTo(v.meteor, v.prey), 7.5f);
        CHECK(lead.Update(w, clear) == MeteorLead::Step::Stop && !lead.Active());
        CHECK(lead.Update(w, clear) == MeteorLead::Step::None);
        w.prey = DungeonKit::Advance(v.meteor, DungeonKit::BearingTo(v.meteor, v.prey), 11.f);
        CHECK(lead.Update(w, clear) == MeteorLead::Step::None);     // it starts with more room than it ends with
        CHECK(lead.Update(v, clear) == MeteorLead::Step::Go);
        CHECK(lead.Update(std::nullopt, clear) == MeteorLead::Step::Stop);
        // The off tank's trap is no goal, but one that lies in the way of another still counts.
        w = v;
        w.barred = 7;
        CHECK(lead.Update(w, clear) == MeteorLead::Step::None);
        w.traps.push_back({ 8, DungeonKit::Advance(plan->wait, 1.f, 3.5f) });
        w.barred = 8;
        CHECK(!LeadOver(w, one[0], 13.f));
        LeadView far = v;
        far.landsInMs = kNever;
        CHECK(lead.Update(far, clear) == MeteorLead::Step::None);

        // What it is worth: the same hunts led and not, 4 traps (two for each of two meteors), 18 others in his room.
        std::uint32_t state = 12345;
        auto unit = [&state]
        {
            state = state * 1664525u + 1013904223u;
            return float(state >> 8) / 16777216.f;
        };
        constexpr int kHunts = 2000;
        int over[2] = {}, touched[2] = {}, led = 0;
        for (int n = 0; n < kHunts; ++n)
        {
            std::vector<TrapSpot> traps;
            for (std::uint32_t i = 0; i < 4; ++i)
                traps.push_back({ i + 1, at(unit() * 6.28f, 25.f + unit() * 30.f) });
            std::vector<Vec2> others;
            for (int i = 0; i < 18; ++i)
                others.push_back(at(unit() * 6.28f, i < 8 ? 15.f + unit() * 8.f : 30.f + unit() * 20.f));
            Vec2 const meteor = at(unit() * 6.28f, 25.f + unit() * 25.f);
            Vec2 const prey = at(unit() * 6.28f, 25.f + unit() * 25.f);
            if (DungeonKit::Distance(meteor, prey) < 8.f)
                continue;
            for (int lead2 = 0; lead2 < 2; ++lead2)
            {
                Hunt const h = RunHunt(meteor, prey, traps, others, lead2 != 0);
                over[lead2] += h.overTrap;
                touched[lead2] += h.touched;
                led += h.led;
            }
        }
        std::printf("ragnaros lead: over a trap %d led, %d not; touched %d led, %d not; %d of %d hunts led\n", over[1],
            over[0], touched[1], touched[0], led, kHunts);
        CHECK(over[1] > over[0] * 3);
        CHECK(touched[1] <= touched[0] + kHunts / 100);
    }

    void TestMeteorPrey()
    {
        std::vector<MeteorPrey> const all{ { 2.f, true }, { 12.f, true }, { 30.f, false }, { 20.f, true } };
        std::set<std::size_t> seen;
        for (std::uint32_t roll = 0; roll < 50; ++roll)
            seen.insert(*MeteorPreyOf(all, roll));
        CHECK((seen == std::set<std::size_t>{ 1, 3 }));
        // Nobody free has room: whoever is free; nobody free: anyone; nobody: nothing.
        CHECK(MeteorPreyOf({ { 2.f, true }, { 30.f, false } }, 1) == std::size_t(0));
        CHECK(MeteorPreyOf({ { 2.f, false }, { 30.f, false } }, 1) == std::size_t(1));
        CHECK(!MeteorPreyOf({}, 3));
        CHECK(Tune::kMeteorFromYd >= Tune::kMeteorFleeYd);
    }

    // The drill's copy of his floor against the places this file and the navmesh report name.
    // Ruling R3.
    void TestAim()
    {
        CHECK(MayAim({ 0.f, 0.f }, std::nullopt) && MayAim({ 0.f, 0.f }, Vec2{ 12.f, 0.f }));
        CHECK(!MayAim({ 0.f, 0.f }, Vec2{ 11.9f, 0.f }));
        // Again a quarter second after the last time, up to 0.7 s before the circles land.
        CHECK(!AimAgain(1000, 3000, 249) && AimAgain(1000, 3000, 250));
        CHECK(AimAgain(2300, 3000, 250) && !AimAgain(2301, 3000, 1000));

        // The meteor 30 yd out rolls at its prey; a trap lies on its flight from there and from where it turns to.
        Vec2 const boss{ 0.f, 0.f };
        std::vector<TrapSpot> const traps{ { 1, { 40.f, 10.f } }, { 2, { 42.f, -2.f } } };
        Vec2 const meteor{ 30.f, 0.f };
        std::optional<Vec2> const first = AimSpot(boss, meteor, Vec2{ 30.f, 30.f }, { 30.f, -5.f }, 2000, traps);
        CHECK(first.has_value());
        // The prey turns: the place named again is beside where the meteor is by then, the old one is not.
        Vec2 const turned{ 30.f, -30.f };
        std::optional<Vec2> const again = AimSpot(boss, { 30.f, 1.f }, turned, *first, 700, traps);
        CHECK(again.has_value());
        Vec2 const lands{ 30.f, 1.f - Tune::kMeteorSpeed * 0.7f };
        CHECK(again && DungeonKit::Distance(*again, lands) < Tune::kWrathYd - Tune::kAimSpotYd + 0.1f);
        CHECK(first && DungeonKit::Distance(*first, lands) > DungeonKit::Distance(*again, lands));
        // It never rolls past its prey, and one that rests stays.
        std::optional<Vec2> const near = AimSpot(boss, meteor, Vec2{ 31.f, 0.f }, { 30.f, -5.f }, 2000, traps);
        CHECK(near && Near(DungeonKit::Distance(*near, { 31.f, 0.f }), Tune::kLineUpAsideYd, 0.05f));
        std::optional<Vec2> const rests = AimSpot(boss, meteor, std::nullopt, { 30.f, -5.f }, 2000, traps);
        CHECK(rests && Near(DungeonKit::Distance(*rests, meteor), Tune::kLineUpAsideYd, 0.05f));
    }

    // A throw is aimed only from a place that is fit for its carrier.
    void TestAimUsable()
    {
        Vec2 const spot{ 40.f, 0.f };
        Vec2 const carrier{ 40.f, 8.f };
        std::vector<Vec2> const away{ { 47.f, 0.f }, { 40.f, -7.f } };
        std::vector<TrapSpot> const traps{ { 1, { 40.f + Tune::kMeleeTrapClearYd, 0.f } } };
        CHECK(AimUsable(spot, carrier, false, true, away, traps));
        CHECK(!AimUsable(spot, { 40.f, 8.1f }, false, true, away, traps));
        CHECK(!AimUsable(spot, carrier, true, true, away, traps));
        CHECK(!AimUsable(spot, carrier, false, false, away, traps));
        CHECK(!AimUsable(spot, carrier, false, true, { { 46.9f, 0.f } }, traps));
        CHECK(!AimUsable(spot, carrier, false, true, away, { { 1, { 44.f, 0.f } } }));
        CHECK(AimUsable(spot, carrier, false, true, {}, {}));
        // In time: 8 yd are less than the way in the circle's 2 s, and nobody that near is hit by it.
        CHECK(Tune::kAimWalkYd < Tune::kBotSpeed * Tune::kWrathMs / 1000.f && Tune::kAimAloneYd > Tune::kWrathYd);
    }

    // The ranged bots' and the healers' places from stage 2 on.
    void TestStrip()
    {
        using Floor::Job;
        std::vector<Vec2> mouth;
        while (std::optional<Vec2> const at = Floor::MeleePlace(mouth, {}))
            mouth.push_back(*at);
        auto const outside = [](std::uint32_t mask)
        {
            return [mask](Vec2 at)
            {
                float const yd = std::hypot(at.x, at.y);
                for (std::size_t i = 0; i < kBands.size(); ++i)
                    if ((mask & (1u << i)) && yd >= kBands[i].inner && yd <= kBands[i].outer)
                        return false;
                return Floor::Dry(at);
            };
        };
        for (Job const job : { Job::Ranged, Job::Healer })
        {
            std::size_t both = 0;
            float middle = 0.f;
            float toMouth = 0.f;
            for (Vec2 const at : Floor::StripPlaces(job))
            {
                float const yd = std::hypot(at.x, at.y);
                CHECK(Floor::Dry(at, 1.5f) && Floor::Dry(Floor::Thrown(at, 20.f), 2.f));
                // Him in a caster's 30 yd and his reach; only the middle band ever burns there.
                CHECK(yd + Tune::kStripSpotYd <= 48.f && yd - Tune::kStripSpotYd >= 30.f);
                if (job == Job::Healer)
                    for (Vec2 const m : mouth)
                        toMouth = std::max(toMouth, DungeonKit::Distance(at, m));
                // Out of the middle band in its 3 s, half a second late; near and middle in 7 s.
                std::optional<float> const out = Floor::WayTo(at, Tune::kBotSpeed * 2.5f, outside(kBandMiddle));
                CHECK(out);
                middle = std::max(middle, out ? *out : 99.f);
                CHECK(Floor::WayTo(at, Tune::kBotSpeed * 6.5f, outside(kBandNear | kBandMiddle)));
                both += Floor::WayTo(at, Tune::kBotSpeed * 2.5f, outside(kBandMiddle | kBandFar)).has_value();
            }
            // Of all dry spots at a caster's 40 to 48 yd it is 764 in 995.
            CHECK(both * 100 >= Floor::StripPlaces(job).size() * 95);
            CHECK(toMouth + Tune::kStripSpotYd + Tune::kMeleeSpotYd <= 40.f);
            std::printf("%s: %zu starts, out of the middle band at most %.1f yd, out of middle and far in time from "
                "%zu, to the mouth's farthest place %.1f yd\n", job == Job::Healer ? "healers" : "ranged",
                Floor::StripPlaces(job).size(), middle, both, toMouth);
        }

        // A trap where the throw ends takes the place too.
        Floor::StripWish wish;
        Vec2 const first = *Floor::StripPlace(wish);
        wish.traps = { { 1, Floor::Thrown(first, 20.f) } };
        CHECK(Floor::StripTrapped(first, wish.traps));
        CHECK(DungeonKit::Distance(*Floor::StripPlace(wish), first) > 0.f);
    }

    // What the server says of his real floor (mcore_ragnaros_heights.h), as WorldObject::GetMapHeight and BM's
    // Mechanic::DryFloorNear do.
    std::optional<float> HighestUnder(Vec2 at, float fromZ)
    {
        constexpr float kUpYd = 2.f;
        std::optional<float> const z = RagnarosHeights::FloorZ(at.x, at.y);
        return z && *z <= fromZ + kUpYd ? z : std::nullopt;
    }

    std::optional<Point3> DryNearReal(Point3 const& p, float clearYd, float mostYd)
    {
        auto const floor = [&p](Vec2 at)
        {
            std::optional<float> const z = RagnarosHeights::FloorZ(at.x, at.y);
            return z && *z <= p.z + 3.f && *z >= p.z - 14.f ? z : std::nullopt;
        };
        for (float yd = 0.f; yd <= mostYd + 0.01f; yd += 1.f)
            for (int i = 0; i < (yd > 0.f ? 16 : 1); ++i)
            {
                Vec2 const at = DungeonKit::Advance(p.XY(), DungeonKit::kTwoPi * float(i) / 16.f, yd);
                bool dry = floor(at).has_value();
                for (int k = 0; dry && k < 8; ++k)
                {
                    Vec2 const beside = DungeonKit::Advance(at, DungeonKit::kTwoPi * float(k) / 8.f, clearYd);
                    dry = RagnarosHeights::At(beside.x, beside.y) != '~';
                }
                if (dry)
                    return Point3{ at.x, at.y, *floor(at), 0.f };
            }
        return std::nullopt;
    }

    struct RealRaid
    {
        std::vector<Vec2> melee;
        std::vector<Vec2> mouth;            // the healers there
        std::vector<Vec2> healers;          // and those among the ranged
        std::vector<Vec2> ranged;
        Floor::Refusals why;
    };

    // Everybody's places as HeldPlaces gives them (RagnarosLead.h), the ground searched from `up` yd higher than his.
    RealRaid PlacesOnRealFloor(std::size_t healers, std::size_t ranged, std::size_t melee,
        std::vector<TrapSpot> const& traps, float up = 0.f)
    {
        using Floor::Job;
        RealRaid out;
        std::vector<Vec2> all;
        for (Job const job : { Job::Melee, Job::Healer, Job::Ranged })
        {
            Floor::StripWish wish;
            wish.job = job;
            wish.traps = traps;
            wish.healers = job == Job::Ranged ? out.healers : std::vector<Vec2>();
            std::size_t const many = job == Job::Melee ? melee : job == Job::Healer ? healers : ranged;
            std::size_t const posts = job == Job::Healer ? Floor::PostsFor(healers) : 0;
            for (std::size_t i = 0; i < many; ++i)
            {
                bool const post = i >= many - posts;
                wish.post = post ? std::optional<std::size_t>(i - (many - posts)) : std::nullopt;
                wish.taken = all;
                std::optional<Point3> const at = Floor::HeldPlace(wish, kMajordomoAtRagnaros.z, out.why,
                    [up](Vec2 to, float fromZ) { return HighestUnder(to, fromZ + up); }, DryNearReal);
                if (!at)
                    continue;
                all.push_back(at->XY());
                (job == Job::Melee ? out.melee : job == Job::Healer ? out.healers : out.ranged).push_back(at->XY());
                if (job == Job::Healer && !post)
                    out.mouth.push_back(at->XY());
            }
        }
        return out;
    }

    // Raids of 10, 20 and 40 on the real floor: who gets a place, who is out of every healer's reach, and whom the fire
    // catches.
    void TestRealFloor()
    {
        // The two tables tell of the same floor.
        int same = 0;
        int cells = 0;
        for (int y = -60; y < 60; ++y)
            for (int x = -60; x < 60; ++x)
                if (Vec2 const at{ float(x) + 0.5f, float(y) + 0.5f }; std::hypot(at.x, at.y) >= 13.f
                    && std::hypot(at.x, at.y) <= 60.f)
                {
                    ++cells;
                    same += Floor::Dry(at) == RagnarosHeights::FloorZ(at.x, at.y).has_value();
                }
        std::printf("his floor: circles and heights agree on %d of %d square yards\n", same, cells);
        CHECK(same * 100 >= cells * 90);

        // Searched from the ledge's height alone, as it once was, the map refuses nearly everybody: this floor is not
        // flat, and the test sees it.
        RealRaid const flat = PlacesOnRealFloor(4, 8, 6, {}, -Floor::kGroundUpYd);
        std::printf("searched from the ledge's height: %zu of 4 healers, %zu of 8 ranged\n", flat.healers.size(),
            flat.ranged.size());
        CHECK(flat.ranged.size() <= 2 && flat.why.noEnd >= 50);

        auto const outOf = [](std::vector<Vec2> const& all, std::vector<Vec2> const& healers)
        {
            return std::size_t(std::count_if(all.begin(), all.end(), [&healers](Vec2 at)
            {
                return std::none_of(healers.begin(), healers.end(), [at](Vec2 h)
                    { return DungeonKit::Distance(h, at) <= 40.f; });
            }));
        };
        auto const pastFire = [](Vec2 at)
        {
            float const yd = std::hypot(at.x, at.y);
            return Floor::Dry(at) && (yd < 30.f || yd > 60.f);
        };
        // Where his victim may stand while the healers are held at the mouth: anywhere in his reach.
        std::vector<Vec2> tanks;
        for (int y = -23; y <= 23; ++y)
            for (int x = -23; x <= 23; ++x)
                if (Vec2 const at{ float(x), float(y) }; std::hypot(at.x, at.y) >= Floor::kLedgeFromYd
                    && std::hypot(at.x, at.y) <= Floor::kMeleeMostYd && Floor::Dry(at)
                    && DungeonKit::Distance(at, Floor::StripMiddle()) <= Floor::kVictimOutYd)
                    tanks.push_back(at);

        struct Raid { std::size_t healers; std::size_t ranged; std::size_t melee; };
        for (Raid const& r : { Raid{ 2, 4, 2 }, Raid{ 4, 8, 6 }, Raid{ 8, 16, 13 }, Raid{ 8, 20, 9 } })
            for (std::size_t const lie : { 0u, 6u, 14u })
            {
                std::size_t healers = 99;
                std::size_t ranged = 99;
                std::size_t melee = 99;
                std::size_t reach = 99;             // healers who reach the tank, at worst
                std::size_t rangedOut = 0;
                std::size_t rangedAll = 0;
                std::size_t meleeOut = 0;
                std::size_t tanksOut = 0;
                std::size_t late = 0;
                float apart = 99.f;
                std::uint32_t seed = 11;
                auto const roll = [&seed](float most)
                {
                    seed = seed * 1103515245u + 12345u;
                    return most * float(seed >> 16 & 0x7fff) / 32768.f;
                };
                for (int round = 0; round < (lie ? 30 : 1); ++round)
                {
                    std::vector<TrapSpot> traps;
                    while (traps.size() < lie)
                    {
                        Vec2 const at = DungeonKit::Advance({ 0.f, 0.f }, roll(DungeonKit::kTwoPi),
                            30.f + roll(38.f));
                        if (Floor::Dry(at, 2.f) && std::none_of(traps.begin(), traps.end(), [at](TrapSpot const& t)
                            { return DungeonKit::Distance(t.at, at) < 6.f; }))
                            traps.push_back({ std::uint32_t(traps.size() + 1), at });
                    }
                    RealRaid const raid = PlacesOnRealFloor(r.healers, r.ranged, r.melee, traps);
                    healers = std::min(healers, raid.healers.size());
                    ranged = std::min(ranged, raid.ranged.size());
                    melee = std::min(melee, raid.melee.size());
                    rangedAll += raid.ranged.size();
                    rangedOut += outOf(raid.ranged, raid.healers);
                    meleeOut += outOf(raid.melee, raid.healers);
                    tanksOut += outOf(tanks, raid.healers);
                    for (Vec2 const t : tanks)
                        reach = std::min(reach, std::size_t(std::count_if(raid.healers.begin(), raid.healers.end(),
                            [t](Vec2 h) { return DungeonKit::Distance(h, t) <= 40.f; })));
                    for (Vec2 const at : raid.ranged)
                        late += !Floor::WayTo(at, Tune::kBotSpeed * 2.5f, pastFire);
                    std::vector<Vec2> all = raid.healers;
                    all.insert(all.end(), raid.ranged.begin(), raid.ranged.end());
                    for (std::size_t i = 0; i < all.size(); ++i)
                        for (std::size_t j = 0; j < i; ++j)
                            apart = std::min(apart, DungeonKit::Distance(all[i], all[j]));
                }
                std::printf("real floor, %zu healers %zu ranged %zu melee, %zu traps: at least %zu %zu %zu placed, "
                    "%.1f yd apart; out of 40 yd: ranged %.0f%%, melee %zu, tank spots %zu; a tank has %zu healers at "
                    "worst; %zu of %zu ranged late at middle and far\n", r.healers, r.ranged, r.melee, lie, healers,
                    ranged, melee, apart, rangedAll ? 100.f * float(rangedOut) / float(rangedAll) : 0.f, meleeOut,
                    tanksOut, reach, late, rangedAll);
                CHECK(healers == r.healers && melee == r.melee && !meleeOut && !tanksOut);
                CHECK(reach >= (r.healers >= 4 ? 2u : 1u));
                if (r.ranged <= 8)
                    CHECK(ranged == r.ranged);
                if (!lie)
                    CHECK(!rangedOut);
            }
        // He goes and comes back at two distances, so nothing flips between.
        CHECK(Floor::VictimAtMouth(true, 36.f) && !Floor::VictimAtMouth(true, 36.1f));
        CHECK(Floor::VictimAtMouth(false, 31.f) && !Floor::VictimAtMouth(false, 31.1f));
        CHECK(!Floor::VictimAtMouth(true, DungeonKit::Distance(Floor::kPool, Floor::StripMiddle())));
        std::vector<Vec2> mouth;
        while (std::optional<Vec2> const at = Floor::MeleePlace(mouth, {}))
        {
            mouth.push_back(*at);
            CHECK(Floor::VictimAtMouth(false, DungeonKit::Distance(*at, Floor::StripMiddle()) + 3.f));
        }
        CHECK(Floor::PostsFor(2) == 0 && Floor::PostsFor(3) == 1 && Floor::PostsFor(4) == 1 && Floor::PostsFor(7) == 2
            && Floor::PostsFor(12) == 2);
    }

    // Ruling R2: the melee bots' places at the ledge's mouth, against his pool where they came in.
    void TestMouth()
    {
        std::vector<Vec2> mouth;
        while (std::optional<Vec2> const at = Floor::MeleePlace(mouth, {}))
            mouth.push_back(*at);
        CHECK(mouth.size() >= 16);          // a raid of 40's
        std::vector<Vec2> pool;
        for (std::size_t i = 0; i < 16; ++i)
            pool.push_back(*Floor::StandNear(Floor::kPool, Floor::kLedgeFromYd, Floor::kMeleeMostYd, pool));
        auto const outside = [](float yd)
            { return [yd](Vec2 at) { return Floor::Dry(at) && std::hypot(at.x, at.y) > yd; }; };
        // Healers and casters stand outside, he and the tanks here: everybody reaches everybody.
        std::vector<Vec2> const raid = Floor::Stand({ Floor::Job::Melee, Floor::Job::Melee, Floor::Job::Healer,
            Floor::Job::Healer, Floor::Job::Healer, Floor::Job::Healer, Floor::Job::Healer, Floor::Job::Healer,
            Floor::Job::Healer, Floor::Job::Healer }, false);
        float farthest = 0.f;
        for (std::size_t i = 0; i < mouth.size(); ++i)
        {
            Vec2 const at = mouth[i];
            float const deg = DungeonKit::BearingTo({ 0.f, 0.f }, at) * 180.f / DungeonKit::kPi;
            CHECK(Floor::Dry(at, 1.f) && std::hypot(at.x, at.y) <= Floor::kMeleeMostYd - 1.f);
            CHECK(std::fmod(deg + 360.f, 360.f) >= 180.f && std::fmod(deg + 360.f, 360.f) <= 250.f);
            for (std::size_t j = 0; j < i; ++j)
                CHECK(DungeonKit::Distance(at, mouth[j]) >= Floor::kApartYd);
            for (std::size_t j = 2; j < raid.size(); ++j)
                CHECK(DungeonKit::Distance(at, raid[j]) <= 40.f);
            // The near band in its 3 s, near and middle in their 7 s, each half a second late.
            CHECK(Floor::WayTo(at, Tune::kBotSpeed * 2.5f, outside(30.f)).has_value());
            CHECK(Floor::WayTo(at, Tune::kBotSpeed * 6.5f, outside(48.f)).has_value());
            // The Hand's throw ends on dry ground. It lands 3 s after the Flames' call at 2:27 and 4:57, 0.9 s in the
            // air: 3.1 s are left to leave the two bands from there.
            Vec2 const thrown = Floor::Thrown(at, Tune::kThrowYd);
            std::optional<float> const left = Floor::WayTo(thrown, Tune::kBotSpeed * 3.1f, outside(48.f));
            CHECK(Floor::Dry(thrown) && left);
            farthest = std::max(farthest, left ? *left : 99.f);
        }
        std::printf("the mouth's %zu places: thrown by the Hand, at most %.1f yd to the far band\n", mouth.size(),
            farthest);
        // From the pool no 7 s are enough, and every throw ends in the lava.
        CHECK(!Floor::WayTo(Floor::kPool, Tune::kBotSpeed * 7.f, outside(48.f)));
        // A Smash on any of 16 melee: whoever stands with him is out of the circle in the 1.8 s that it stays, over dry
        // ground and off the three waves. From the pool the longest way is no shorter.
        auto const worst = [](std::vector<Vec2> const& all)
        {
            float most = 0.f;
            for (Vec2 const marked : all)
                for (Vec2 const from : all)
                {
                    std::optional<float> const way = Floor::WayTo(from, 20.f, [marked](Vec2 to)
                    {
                        if (!Floor::Dry(to) || DungeonKit::Distance(to, marked) <= Tune::kSmashYd + 0.5f)
                            return false;
                        for (float const facing : WaveFacings({ 0.f, 0.f }, marked))
                            if (DungeonKit::SegmentDistance(marked, DungeonKit::Advance(marked, facing,
                                Tune::kWaveFromYd + Tune::kWaveTravelYd), to) < Tune::kWaveWidthYd / 2.f + 0.5f)
                                return false;
                        return true;
                    });
                    most = std::max(most, way ? *way : 99.f);
                }
            return most;
        };
        std::vector<Vec2> const sixteen(mouth.begin(), mouth.begin() + 16);
        float const here = worst(sixteen);
        float const there = worst(pool);
        std::printf("a smash's longest way out: mouth %.1f yd, pool %.1f yd\n", here, there);
        CHECK(here <= Tune::kBotSpeed * Tune::kSmashLockMs / 1000.f && here <= there);
        // A trap on a place: another one, clear of it.
        std::optional<Vec2> const off = Floor::MeleePlace({}, { { 1, mouth[0] } });
        CHECK(off && DungeonKit::Distance(*off, mouth[0]) >= Tune::kMeleeTrapClearYd);
        CHECK(Tune::kMeleeSpotRenewMs < Tune::kMeleeSpotMs && Tune::kMeleeLookMs < Tune::kMeleeSpotRenewMs);
    }

    void TestFloor()
    {
        auto const off = [](Point3 const& p) { return Vec2{ p.x - kRagnarosCenter.x, p.y - kRagnarosCenter.y }; };
        CHECK(!Floor::Dry({ 0.f, 0.f }) && !Floor::Dry({ 5.f, -5.f }) && Floor::Dry(Floor::kPool, 1.f));
        for (Point3 const& p : kSonRise)
            CHECK(Floor::Dry(off(p), 3.f));
        for (Point3 const& p : kSplitSpots)
            CHECK(Floor::Dry(off(p), 1.f));
        CHECK(!Floor::Dry({ Floor::kOutYd + 1.f, 0.f }));
        // The areas of the report's rings, dry square yards: within 6 in 100.
        struct Ring { float from; float to; int dry; };
        for (Ring const& r : { Ring{ 13.f, 26.f, 1052 }, Ring{ 26.f, 40.f, 899 }, Ring{ 40.f, 50.f, 1500 },
            Ring{ 50.f, 60.f, 2524 } })
        {
            int dry = 0;
            for (int y = -61; y <= 60; ++y)
                for (int x = -61; x <= 60; ++x)
                {
                    Vec2 const at{ float(x) + 0.5f, float(y) + 0.5f };
                    float const yd = std::hypot(at.x, at.y);
                    dry += yd >= r.from && yd < r.to && Floor::Dry(at);
                }
            CHECK(std::fabs(float(dry - r.dry)) <= 0.06f * float(r.dry));
        }

        // Everybody has a place of their own on dry ground, him in reach.
        using Floor::Job;
        std::vector<Job> raid(9, Job::Melee);
        raid.insert(raid.end(), 3, Job::Healer);
        raid.insert(raid.end(), 8, Job::Ranged);
        for (bool const pull : { true, false })
        {
            std::vector<Vec2> const at = Floor::Stand(raid, pull);
            CHECK(at.size() == raid.size());
            for (std::size_t i = 0; i < at.size(); ++i)
            {
                float const yd = std::hypot(at[i].x, at[i].y);
                CHECK(Floor::Dry(at[i], 1.f));
                CHECK(pull ? DungeonKit::Distance(at[i], Floor::kPool) <= 10.f
                    : raid[i] == Job::Melee ? yd <= Floor::kMeleeMostYd : yd >= 40.f && yd <= 48.f);
                for (std::size_t j = 0; j < i; ++j)
                    CHECK(DungeonKit::Distance(at[i], at[j]) >= Floor::kApartYd);
                // With two bands nobody on the ledge has an answer; without one everybody has.
                CHECK(Floor::AnswerYd(at[i], 0, 13.f).has_value());
                if (pull || raid[i] == Job::Melee)
                    CHECK(!Floor::AnswerYd(at[i], kBandNear | kBandMiddle, 13.f));
            }
        }
        // From the ledge's mouth the near band can be left in time and with an answer, from the pool it cannot.
        for (Vec2 const at : { Floor::Stand({ Job::Melee }, false)[0] })
            CHECK(Floor::AnswerYd(at, kBandNear, 13.f).has_value());
        CHECK(!Floor::AnswerYd(Floor::kPool, kBandNear, 13.f));
        CHECK(!Floor::AnswerYd({ 0.f, 0.f }, 0, 5.f));          // in the middle of his lava
        std::optional<Vec2> const shore = Floor::DryNear({ 8.f, 13.f }, 2.f, 12.f);
        CHECK(shore && Floor::Dry(*shore, 2.f));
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
    TestWrathWaits();
    TestWrathDropped();
    TestThrows();
    TestTraps();
    TestSons();
    TestSonGroups();
    TestSonPace();
    TestLead();
    TestMeteorPrey();
    TestAim();
    TestAimUsable();
    TestMouth();
    TestStrip();
    TestRealFloor();
    TestFloor();
    TestSeeds();
    TestNumbers();
    return Report("mcore_ragnaros_test");
}
