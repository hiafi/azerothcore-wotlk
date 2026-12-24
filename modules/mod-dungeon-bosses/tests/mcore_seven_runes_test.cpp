// Host tests for SevenRunesLogic.h (D10H, the seven runes): when the phase is armed, the rise, the Living Flame, the
// damage taken, Kress at the hammer, the posts round his pool and the length of the phase.
#include "../src/MoltenCore/SevenRunesLogic.h"
#include "../src/MoltenCore/MoltenCoreKitLogic.h"
#include "../src/MoltenCore/RagnarosLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <vector>

using namespace McSevenRunes;

namespace
{
    using MoltenCoreKit::BrandTune;
    using MoltenCoreKit::TurnTune;

    constexpr Vec2 kHim{ kRagnarosSpot.x, kRagnarosSpot.y };

    void TestArming()
    {
        CHECK(kSlot == SLOT_RAGNAROS);
        CHECK(HardModeArmed(true, kBrandMaskAll));
        CHECK(!HardModeArmed(false, kBrandMaskAll));
        CHECK(!HardModeArmed(true, kBrandMaskAll & ~BrandBit(BRAND_MOHN)));
    }

    void TestIds()
    {
        CHECK(kSpellsHardMode.first == SPELL_LIVING_FLAME_HIT && kSpellLast <= kSpellsHardMode.last);
        CHECK(SPELL_RUNE_BURST == kSpellLast);
        CHECK(kGameObjectsHardMode.first == GO_RUNE_FLAME);
        CHECK(kDrillTagsHardMode.first == TAG_LIVING_FLAME && TAG_LEAD_FIRESWORN <= kDrillTagsHardMode.last);
        CHECK(SAY_RISE == McRagnaros::EMOTE_METEORS + 1);
    }

    void TestTheRise()
    {
        // One blow, the next update, then a blow he dies of.
        PhaseGate gate;
        CHECK(!gate.Rising() && !gate.Risen());
        CHECK(gate.Blow());
        CHECK(gate.Rising() && !gate.Risen());
        gate.Rise();
        CHECK(!gate.Rising() && gate.Risen());
        CHECK(!gate.Blow());
        CHECK(gate.Risen());

        // Many blows in one update: none of them kills him, one rise.
        PhaseGate many;
        for (int i = 0; i < 5; ++i)
            CHECK(many.Blow());
        CHECK(many.Rising());
        many.Rise();
        CHECK(!many.Blow() && !many.Blow());

        // A wipe between the blow and the rise: the next pull's package starts over.
        PhaseGate next;
        CHECK(!next.Rising() && next.Blow());
    }

    void TestLivingFlame()
    {
        CHECK(LivingFlamePct(0) == 0);
        CHECK(LivingFlamePct(1) == 15 && LivingFlamePct(2) == 20);
        CHECK(LivingFlamePct(7) == 45 && LivingFlamePct(9) == 55);      // the design's arithmetic
        CHECK(LivingFlamePct(Tune::kFlameStackCap - 1) < Tune::kFlameCeilingPct);
        CHECK(LivingFlamePct(Tune::kFlameStackCap) == Tune::kFlameCeilingPct);
        CHECK(LivingFlamePct(0xFFFFFFFFu) == Tune::kFlameCeilingPct);

        LivingFlame flame;
        std::uint32_t pulses = 0;
        for (std::uint32_t ms = 100; ms <= 95000; ms += 100)
            if (std::optional<std::uint32_t> const n = flame.Step(100))
            {
                ++pulses;
                CHECK(*n == pulses && ms == pulses * 10000);
            }
        CHECK(pulses == 9);

        // A long update: one pulse a step, and the grid stays.
        LivingFlame late;
        CHECK(late.Step(25000) == std::optional<std::uint32_t>(1));
        CHECK(late.Step(50) == std::optional<std::uint32_t>(2));
        CHECK(!late.Step(50) && late.NextAtMs() == 30000);

        LivingFlame hurried;
        CHECK(!hurried.Step(4000));
        hurried.Hurry();
        CHECK(hurried.Step(0) == std::optional<std::uint32_t>(1));
    }

    void TestKress()
    {
        CHECK(KressHolds(std::nullopt));
        CHECK(KressHolds(0u) && KressHolds(999u));
        CHECK(!KressHolds(1000u) && !KressHolds(3500u));
        CHECK(KressHolds(3501u) && KressHolds(7999u));
        // Fired at the last moment, its mark still ends with the hammer in the floor.
        CHECK(Tune::kKressToMs + BrandTune::kKressMarkMs < McRagnaros::Tune::kHammerMs);
        // A loop of the Smash always has room for it: the window is longer than any update.
        CHECK(Tune::kKressToMs - Tune::kKressFromMs >= 2000);

        // The two led spots, and a bot standing anywhere on one, are inside the hammer's circle.
        Vec2 const hammer{ 827.f, -853.f };
        CHECK(DungeonKit::Distance(HammerSpot(kHim, hammer, 0), HammerSpot(kHim, hammer, 1)) > 7.9f);
        for (std::uint32_t i = 0; i < Tune::kPoolBots; ++i)
            CHECK(DungeonKit::Distance(HammerSpot(kHim, hammer, i), hammer) + Tune::kPostYd
                < McRagnaros::Tune::kSmashYd);
        CHECK(Tune::kHammerInsideYd + Tune::kPostYd <= McRagnaros::Tune::kSmashYd);
    }

    // The director's own schedule against the Smash's clock, for a rise at any moment of its half minute.
    void TestKressWaitsForTheHammer()
    {
        std::uint32_t longest = 0;
        for (std::uint32_t rise = 0; rise < 30000; rise += 500)
        {
            MoltenCoreKit::BrandScheduleSpec beats;
            beats.firstMs = MoltenCoreKit::kTurnFirstMs;
            beats.periodMs = MoltenCoreKit::kTurnPeriodMs;
            MoltenCoreKit::BrandSchedule schedule;
            schedule.Start(beats, MoltenCoreKit::TurnOrderPacked(), kBrandMaskAll, BRAND_NONE);
            std::vector<std::uint32_t> order;
            std::uint32_t kress = 0;
            for (std::uint32_t ms = 50; ms <= 140000; ms += 50)
            {
                // The Smash lands at 0:13 of every half minute of the fight.
                std::uint32_t const loop = (rise + ms + 30000 - 13000) % 30000;
                std::optional<std::uint32_t> const age = loop < McRagnaros::Tune::kHammerMs
                    ? std::optional<std::uint32_t>(loop) : std::nullopt;
                auto const busy = [&](std::uint32_t) { return MoltenCoreKit::InWindows(MoltenCoreKit::kBusySmash,
                    rise + ms); };
                auto const holds = [&](std::uint32_t b) { return b == BRAND_KRESS && KressHolds(age); };
                for (MoltenCoreKit::BrandSchedule::Fired const& f : schedule.Update(50, busy, holds))
                {
                    order.push_back(f.brand);
                    if (f.brand != BRAND_KRESS)
                        continue;

                    kress = ms;
                    longest = std::max(longest, f.atMs - f.dueMs);
                    // Its pool lands inside the hammer's 8 s.
                    CHECK(age && *age >= Tune::kKressFromMs);
                    CHECK(age && *age + BrandTune::kKressMarkMs < McRagnaros::Tune::kHammerMs);
                }
            }
            CHECK(kress >= 65000 && kress <= 65000 + 30000);
            CHECK(order.size() == kBrandCount);
            CHECK(order[0] == BRAND_ZETH && order[1] == BRAND_KORO && order[2] == BRAND_THERI);
        }
        CHECK(longest < 28000);
        std::printf("seven runes: Kress waits %u ms for the hammer at most\n", longest);
    }

    void TestTaken()
    {
        CHECK(std::fabs(TakenFactor(0) - 1.f) < 0.001f);
        CHECK(std::fabs(TakenFactor(1) - 1.15f) < 0.001f);
        CHECK(std::fabs(TakenFactor(7) - 2.05f) < 0.001f);
        CHECK(std::fabs(TakenFactor(9) - 2.05f) < 0.001f);
    }

    void TestTheFlames()
    {
        for (std::size_t i = 0; i < kBrandCount; ++i)
        {
            CHECK(std::fabs(DungeonKit::Distance(FlameSpot(kHim, i), kHim) - Tune::kFlameRingYd) < 0.01f);
            // Seven flames 3.3 yd wide (the object at 0.6 of its size) that do not touch, and none reaches the ledge.
            CHECK(DungeonKit::Distance(FlameSpot(kHim, i), FlameSpot(kHim, (i + 1) % kBrandCount)) > 6.6f);
            for (Point3 const& post : kPosts)
                CHECK(DungeonKit::Distance(FlameSpot(kHim, i), post.XY()) > 3.3f + Tune::kPostYd);
        }
    }

    void TestThePosts()
    {
        for (std::size_t i = 0; i < kPosts.size(); ++i)
        {
            float const yards = DungeonKit::Distance(kPosts[i].XY(), kHim);
            // A bot on any part of a post turns a bomb or a portal.
            CHECK(yards > 16.f && yards + Tune::kPostYd < TurnTune::kNearYd);
            // Walking order.
            if (i)
                CHECK(LedgeAt(kHim, kPosts[i].XY()) > LedgeAt(kHim, kPosts[i - 1].XY()));
        }
        // From one end of the ledge to the other the walk is round the pool, not over it.
        Vec2 const first = kPosts.front().XY();
        Vec2 const last = kPosts.back().XY();
        CHECK(DungeonKit::Distance(first, last) < 35.f && WalkYd(kHim, first, last) > 80.f);
        CHECK(WalkYd(kHim, first, first) < 0.01f);
        // From the outer floor.
        Vec2 const outer{ 788.f, -822.f };
        CHECK(WalkYd(kHim, outer, first) > DungeonKit::Distance(outer, first));

        CHECK(ReachYd(1000) == 0.f && ReachYd(0) == 0.f);
        CHECK(std::fabs(ReachYd(BrandTune::kZethFuseMs) - 42.f) < 0.01f);
        CHECK(std::fabs(ReachYd(BrandTune::kMazjMarkMs) - 18.f) < 0.01f);
    }

    void TestPickPost()
    {
        // Alone: the nearest post.
        Vec2 const at = kPosts[8].XY();
        CHECK(PickPost(kHim, at, {}, 17.f, 42.f) == std::optional<std::size_t>(8));
        // The tank and the melee stand there: the carrier leaves them, and nobody is in its bomb.
        std::vector<Vec2> const crowd{ at, { 855.f, -830.f }, { 854.f, -836.f } };
        std::optional<std::size_t> const away = PickPost(kHim, at, crowd, 17.f, 42.f);
        CHECK(away && *away != 8);
        if (away)
            for (Vec2 const& o : crowd)
                CHECK(DungeonKit::Distance(o, kPosts[*away].XY()) >= 17.f);
        // Out of reach: nothing.
        CHECK(!PickPost(kHim, { 788.f, -780.f }, {}, 12.f, 18.f));
    }

    void TestTheChain()
    {
        // Every pair picked lies across him well inside what the director asks, wherever the two start on the ledge.
        float const reach = ReachYd(BrandTune::kTheriLifeMs - TurnTune::kChainMs);
        CHECK(Tune::kChainMissYd < TurnTune::kChainAcrossYd);
        std::uint32_t led = 0;
        std::uint32_t all = 0;
        for (Point3 const& a : kPosts)
            for (Point3 const& b : kPosts)
            {
                ++all;
                auto const pair = PickChainPosts(kHim, a.XY(), b.XY(), std::nullopt, reach);
                if (!pair)
                {
                    // Only two that start on the same end of the ledge: 63 yd of walking lie between two sides of him.
                    float const from = std::min(LedgeAt(kHim, a.XY()), LedgeAt(kHim, b.XY()));
                    float const to = std::max(LedgeAt(kHim, a.XY()), LedgeAt(kHim, b.XY()));
                    CHECK(to < 0.7f * DungeonKit::kPi || from > 1.2f * DungeonKit::kPi);
                    continue;
                }
                ++led;
                CHECK(AcrossHim(kHim, kPosts[pair->first].XY(), kPosts[pair->second].XY()));
                CHECK(WalkYd(kHim, a.XY(), kPosts[pair->first].XY()) <= reach);
                CHECK(WalkYd(kHim, b.XY(), kPosts[pair->second].XY()) <= reach);
            }
        CHECK(all == 196 && led == 146);

        // Already across him: they stay.
        auto const stay = PickChainPosts(kHim, kPosts[1].XY(), kPosts[10].XY(), std::nullopt, reach);
        CHECK(stay && stay->first == 1 && stay->second == 10);
        // The tank on that line: another one, when it is near.
        auto const spared = PickChainPosts(kHim, kPosts[1].XY(), kPosts[10].XY(), kPosts[10].XY(), reach);
        CHECK(spared && DungeonKit::SegmentDistance(kPosts[spared->first].XY(), kPosts[spared->second].XY(),
            kPosts[10].XY()) >= Tune::kChainTankYd);
        CHECK(!PickChainPosts(kHim, { 788.f, -780.f }, { 790.f, -780.f }, std::nullopt, reach));

        // Chained to a player: across him from wherever they stand.
        auto const across = PickAcrossPost(kHim, kPosts[2].XY(), kPosts[11].XY(), reach);
        CHECK(across && AcrossHim(kHim, kPosts[*across].XY(), kPosts[11].XY()));
        // Nothing lies across him from a player at the lava's side of the gap's far end.
        CHECK(!PickAcrossPost(kHim, kPosts[13].XY(), kPosts[13].XY(), 5.f));
    }

    void TestTheFiresworn()
    {
        Vec2 const near{ 838.f, -850.f };
        Vec2 const far{ 838.f, -880.f };
        Vec2 const farther{ 838.f, -900.f };
        CHECK(HoldFiresworn(kHim, far, near, TurnTune::kNearYd));           // on its way to him
        CHECK(!HoldFiresworn(kHim, near, near, TurnTune::kNearYd));         // there: burn it
        CHECK(!HoldFiresworn(kHim, far, farther, TurnTune::kNearYd));       // never comes near him: burn it
    }

    // Blaz, a marked bot led: it runs to its post, the Firesworn walks after it, and the others kill it as soon as the
    // hold lets go, or it touches first. Straight lines: the pathfinder's way round the lava is not in here.
    struct MarchRun
    {
        std::uint32_t releasedMs = 0;
        float burstYd = 0.f;            // from him
        bool touchedEarly = false;      // before the bot stood on its post
    };

    MarchRun RunMarch(Vec2 bot, Vec2 unit, Vec2 post)
    {
        MarchRun out;
        bool there = false;
        for (std::uint32_t ms = 0; ms < 120000; ms += 100)
        {
            float const step = Tune::kBotSpeed * 0.1f;
            there = DungeonKit::Distance(bot, post) <= step;
            bot = there ? post : ms < Tune::kBotReactMs ? bot
                : DungeonKit::Advance(bot, DungeonKit::BearingTo(bot, post), step);
            unit = DungeonKit::Advance(unit, DungeonKit::BearingTo(unit, bot), 0.25f);
            bool const touched = DungeonKit::Distance(unit, bot) <= Tune::kFireswornTouchYd;
            if (touched || ms >= Tune::kFireswornHoldMs || !HoldFiresworn(kHim, unit, post, TurnTune::kNearYd))
            {
                MoltenCoreKit::MarchClock clock;
                if (touched)
                    clock.Touch();
                else
                    clock.Kill();
                CHECK(clock.Step() != MoltenCoreKit::MarchStep::Marching);      // it moves no more
                out.releasedMs = ms;
                out.burstYd = DungeonKit::Distance(unit, kHim);
                out.touchedEarly = touched && !there;
                return out;
            }
        }
        return out;
    }

    void TestTheFireswornIsLed()
    {
        // From every post, the Firesworn 20 yd off on any side of the bot.
        std::uint32_t all = 0;
        std::uint32_t led = 0;
        std::uint32_t turned = 0;
        std::uint32_t longest = 0;
        for (Point3 const& start : kPosts)
            for (int side = 0; side < 12; ++side)
            {
                Vec2 const unit = DungeonKit::Advance(start.XY(), float(side) * DungeonKit::kPi / 6.f,
                    BrandTune::kBlazRiseYd);
                ++all;
                std::optional<std::size_t> const post = PickFireswornPost(kHim, start.XY(), unit, {},
                    TurnTune::kNearYd);
                if (!post)
                    continue;

                ++led;
                CHECK(DungeonKit::SegmentDistance(start.XY(), kPosts[*post].XY(), unit) >= Tune::kFireswornPassYd);
                MarchRun const run = RunMarch(start.XY(), unit, kPosts[*post].XY());
                CHECK(!run.touchedEarly && run.releasedMs < Tune::kFireswornHoldMs);
                turned += run.burstYd <= TurnTune::kNearYd ? 1 : 0;
                longest = std::max(longest, run.releasedMs);
            }
        CHECK(led == all && turned == led);
        std::printf("seven runes: the Firesworn, %u starts on the ledge, %u led, %u turned, %u ms at most\n", all, led,
            turned, longest);

        // From the outer floor, 45 yd out, on the side away from him: the longest walk it is waited out for.
        Vec2 const bot{ 838.f, -876.f };
        Vec2 const behind{ 838.f, -896.f };
        std::optional<std::size_t> const post = PickFireswornPost(kHim, bot, behind, {}, TurnTune::kNearYd);
        CHECK(post.has_value());
        if (post)
        {
            MarchRun const run = RunMarch(bot, behind, kPosts[*post].XY());
            CHECK(!run.touchedEarly && run.releasedMs < Tune::kFireswornHoldMs && run.burstYd <= TurnTune::kNearYd);
        }

        // Never past the Firesworn: it stands between the bot and the near posts, so the bot goes round, or stays.
        Vec2 const between{ 838.f, -862.f };
        std::optional<std::size_t> const around = PickFireswornPost(kHim, { 838.f, -882.f }, between, {},
            TurnTune::kNearYd);
        CHECK(!around || DungeonKit::SegmentDistance({ 838.f, -882.f }, kPosts[*around].XY(), between)
            >= Tune::kFireswornPassYd);
        // Not into the melee's burst when another post is free.
        std::vector<Vec2> const melee{ kPosts[8].XY(), kPosts[9].XY() };
        std::optional<std::size_t> const apart = PickFireswornPost(kHim, kPosts[8].XY(), { 876.f, -833.f }, melee,
            TurnTune::kNearYd);
        CHECK(apart.has_value());
        if (apart)
            for (Vec2 const& o : melee)
                CHECK(DungeonKit::Distance(o, kPosts[*apart].XY()) >= Tune::kFireswornBurstYd);
        // Too far to walk: nobody is sent, and the raid kills it at once.
        CHECK(!PickFireswornPost(kHim, { 760.f, -760.f }, { 750.f, -740.f }, {}, TurnTune::kNearYd));
        // The limit is shorter than the next brand but one, and inside Blaz's own cycle.
        CHECK(Tune::kFireswornHoldMs < 2 * MoltenCoreKit::kTurnPeriodMs);
    }

    // How long he lives: `perPlayer` damage a second a player, the runes broken at `brokenAt` (ms, rising).
    std::uint32_t PhaseMs(float perPlayer, std::vector<std::uint32_t> const& brokenAt)
    {
        float left = float(Tune::kBarPerPlayer);
        std::uint32_t ms = 0;
        for (; left > 0.f && ms < 600000; ms += 100)
        {
            std::uint32_t runes = 0;
            for (std::uint32_t const at : brokenAt)
                runes += at <= ms ? 1 : 0;
            left -= perPlayer * TakenFactor(runes) * 0.1f;
        }
        return ms;
    }

    void TestTheLength()
    {
        float const design = 31620.f / 20.f;
        // No rune: about 95 s, nine pulses.
        std::uint32_t const plain = PhaseMs(design, {});
        CHECK(plain > 94000 && plain < 96000 && plain / Tune::kFlameEveryMs == 9);
        // Every rune at its first firing: about 1:15, four broken, seven pulses.
        std::uint32_t const best = PhaseMs(design, { 13000, 33000, 53000, 73000 });
        CHECK(best > 74000 && best < 77000 && best / Tune::kFlameEveryMs == 7);
        // The bot band: 28,000 standing still, 20,000 moving, 12,500 moving a lot.
        std::uint32_t const still = PhaseMs(28000.f / 20.f, {});
        std::uint32_t const moving = PhaseMs(20000.f / 20.f, {});
        std::uint32_t const heavy = PhaseMs(12500.f / 20.f, {});
        CHECK(still / 1000 == 107 && moving / 1000 == 150 && heavy / 1000 == 240);
        // At 20,000 four runes save the raid two pulses and more; Mohn's turn (2:05) is reached only without them.
        std::uint32_t const helped = PhaseMs(20000.f / 20.f, { 13000, 33000, 53000, 73000 });
        CHECK(helped + 2 * Tune::kFlameEveryMs < moving);
        CHECK(helped < MoltenCoreKit::kTurnFirstMs + 6 * MoltenCoreKit::kTurnPeriodMs);
        CHECK(moving > MoltenCoreKit::kTurnFirstMs + 6 * MoltenCoreKit::kTurnPeriodMs);
    }
}

int main()
{
    TestArming();
    TestIds();
    TestTheRise();
    TestLivingFlame();
    TestKress();
    TestKressWaitsForTheHammer();
    TestTaken();
    TestTheFlames();
    TestThePosts();
    TestPickPost();
    TestTheChain();
    TestTheFiresworn();
    TestTheFireswornIsLed();
    TestTheLength();
    return Report("mcore_seven_runes_test");
}
