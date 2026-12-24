// Host tests for GolemaggLogic.h (D8, Golemagg): the slag clock, the crack and the heat, the shapes, the spots on his
// floor, the registry's budget and the brand beats against his busy window.
#include "../src/Kit/DungeonKitCrossingLogic.h"
#include "../src/MoltenCore/BrandsLogic.h"
#include "../src/MoltenCore/GolemaggLogic.h"
#include "check.h"
#include <cmath>
#include <string>
#include <utility>
#include <vector>

using namespace McGolemagg;

namespace
{
    constexpr std::uint32_t kTick = 100;
    constexpr Vec2 kBoss{ 793.248f, -998.265f };
    constexpr float kBossZ = -206.762f;

    struct Counts
    {
        std::vector<std::uint32_t> splash;
        std::vector<std::uint32_t> sic;
        std::vector<std::uint32_t> quake;
        std::vector<std::uint32_t> hardened;
        std::vector<std::uint32_t> cooled;
    };

    Counts Run(SlagLoop& loop, std::uint32_t ms)
    {
        Counts out;
        for (std::uint32_t t = kTick; t <= ms; t += kTick)
        {
            SlagStep const step = loop.Update(kTick);
            if (step.splash)
                out.splash.push_back(t);

            if (step.sic)
                out.sic.push_back(t);

            if (step.quake)
                out.quake.push_back(t);

            if (step.hardened)
                out.hardened.push_back(t);

            if (step.cooled)
                out.cooled.push_back(t);
        }
        return out;
    }

    void TestSlot()
    {
        CHECK(kSlot == SLOT_GOLEMAGG);
        CHECK(kBossEntries[kSlot] == NPC_GOLEMAGG);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
        for (std::uint32_t id = SPELL_MOLTEN; id <= SPELL_SIC_MARK; ++id)
            CHECK(kSpellsGolemagg.Contains(id));

        for (std::uint32_t tag = TAG_SPLASH; tag <= TAG_DOG_HOLD; ++tag)
            CHECK(kDrillTagsGolemagg.Contains(tag));
    }

    // Nobody touches the dogs: 30 s, then 20 s, over and over.
    void TestLoop()
    {
        SlagLoop loop;
        loop.Start(false);
        Counts const c = Run(loop, 100000);
        CHECK(c.hardened == (std::vector<std::uint32_t>{ 30000, 80000 }));
        CHECK(c.cooled == (std::vector<std::uint32_t>{ 50000, 100000 }));
        CHECK(c.sic == (std::vector<std::uint32_t>{ 10000, 60000 }));
        CHECK(c.splash.size() == 58 && c.splash.front() == 1000 && c.splash[28] == 29000 && c.splash[29] == 51000);
        // Four a full Crusted: the warning 2 s ahead, landing 5, 10, 15 and 20 s in.
        CHECK(c.quake == (std::vector<std::uint32_t>{ 33000, 38000, 43000, 48000, 83000, 88000, 93000, 98000 }));
        for (std::uint32_t const at : { c.quake[0], c.quake[1], c.quake[2], c.quake[3] })
            CHECK((at + Tune::kQuakeWarnMs - 30000) % Tune::kQuakeEveryMs == 0);
    }

    // One long step never loses a state change.
    void TestLongStep()
    {
        SlagLoop loop;
        loop.Start(true);
        CHECK(loop.Update(30500).hardened);
        CHECK(!loop.Molten() && loop.StateMs() == 500);
        CHECK(loop.Update(19600).cooled);
        CHECK(loop.Molten() && loop.StateMs() == 100);
    }

    void TestCrack()
    {
        SlagLoop loop;
        loop.Start(true);
        CHECK(!loop.Halved(0) && !loop.Halved(1));          // Molten: a wound, no crack
        CHECK(!loop.WasHalved(0));
        Run(loop, 35000);
        CHECK(!loop.Halved(1) && loop.WasHalved(1));
        CHECK(!loop.Halved(1));                             // the same dog twice is not both dogs
        CHECK(!loop.Halved(2));
        CHECK(loop.Halved(0));
        CHECK(loop.Molten() && loop.StateMs() == 0 && loop.Heat() == 1);
        CHECK(!loop.WasHalved(0) && !loop.WasHalved(1));    // the next Crusted starts clean

        Run(loop, 31000);
        CHECK(!loop.Halved(0) && loop.Halved(1) && loop.Heat() == 2);
        // A Crusted that runs out cools him to nothing.
        Counts const c = Run(loop, 50000);
        CHECK(c.cooled.size() == 1 && loop.Heat() == 0);

        SlagLoop normal;
        normal.Start(false);
        Run(normal, 31000);
        CHECK(!normal.Halved(0) && normal.Halved(1));
        CHECK(normal.Molten() && normal.Heat() == 0);
    }

    void TestCeiling()
    {
        SlagLoop loop;
        loop.Start(true);
        for (std::uint32_t i = 0; i < Tune::kHeatCeiling + 5; ++i)
        {
            Run(loop, Tune::kMoltenMs);
            loop.Halved(0);
            CHECK(loop.Halved(1));
        }
        CHECK(loop.Heat() == Tune::kHeatCeiling);
        // No kill lasts ten cracks: Molten and 5 s of Crusted each, against 6 min.
        CHECK(Tune::kHeatCeiling * (Tune::kMoltenMs + 5000) >= 350000);
        loop.SetHeat(99);
        CHECK(loop.Heat() == Tune::kHeatCeiling);
    }

    void TestNumbers()
    {
        // 20 and 40 players: 1 per 10, and 1 per 20 a stack.
        CHECK(SplashCount(2, 1, 0) == 2 && SplashCount(4, 2, 0) == 4);
        CHECK(SplashCount(2, 1, 2) == 4 && SplashCount(4, 2, 2) == 8);
        CHECK(QuakeRadius(0) == 18.f && QuakeRadius(2) == 24.f);
        CHECK(WoundOf(6600000, false) == 132000 && WoundOf(12000000, true) == 150000);
        CHECK(WoundOf(24000000, true) == 300000);
        CHECK(RagerHealth(false, 20) == 250000 && RagerHealth(true, 20) == 300000);
        CHECK(!ChainTaut(false, 30.f) && ChainTaut(false, 30.1f));
        CHECK(ChainTaut(true, 27.5f) && !ChainTaut(true, 27.f));
        CHECK(BotsCrack(false, 9) && BotsCrack(true, 0) && BotsCrack(true, 1) && !BotsCrack(true, 2));
        // The melee bots wait only in a heroic Crusted that nobody cracks, and past the ring as wide as it is then.
        CHECK(MeleeWaitYd(true, false, 2) == QuakeRadius(2) + Tune::kMeleeWaitYd);
        CHECK(MeleeWaitYd(true, false, 4) > QuakeRadius(4));
        CHECK(MeleeWaitYd(true, true, 2) == 0.f && MeleeWaitYd(true, false, 1) == 0.f);
        // Their places: where each stands if it can, never near the dogs' hold, and all the way round.
        CHECK(MeleeWaitBearings(2.f, 0.f).front() == 2.f);
        for (float own = -3.1f; own < 3.2f; own += 0.1f)
        {
            std::vector<float> const all = MeleeWaitBearings(own, 1.05f);
            CHECK(all.size() >= 12);
            for (float const b : all)
                CHECK(std::fabs(std::remainder(b - 1.05f, 6.2831853f)) >= Tune::kMeleeAsideRad);
        }
        // No bot can go to him and be back in the time a renewed call leaves.
        CHECK(2.f * (QuakeRadius(2) - 5.f) / 7.f * 1000.f > float(Tune::kMeleeSpotMs)
            && Tune::kMeleeSpotRenewMs < Tune::kMeleeSpotMs);
        CHECK(MeleeWaitYd(false, false, 0) == 0.f && MeleeWaitYd(false, false, 9) == 0.f);
        CHECK(Tune::kSicSpeed < 7.f);
        CHECK(Tune::kSicAtMs + Tune::kSicMs < Tune::kMoltenMs);
    }

    // The chain's light over a dog that walks between `lowYd` and `highYd` for 20 s, 1 s each way: {warnings, ms lit}.
    std::pair<std::uint32_t, std::uint32_t> Hover(float lowYd, float highYd)
    {
        DungeonKit::ChainLight light;
        bool taut = false;
        std::uint32_t warnings = 0;
        std::uint32_t litMs = 0;
        for (std::uint32_t t = 0; t < 20000; t += kTick)
        {
            float const part = static_cast<float>(t % 1000) / 1000.f;
            float const yd = lowYd + (highYd - lowYd) * (t / 1000 % 2 ? 1.f - part : part);
            taut = ChainTaut(taut, yd);
            warnings += light.Set(taut, t, Tune::kChainWarnMs) == DungeonKit::ChainLight::Change::Warning;
            light.Poll(t);
            litMs += light.Lit() ? kTick : 0;
        }
        return { warnings, litMs };
    }

    // User ruling: 2 s of warning before a chain burns, and a dog that hovers at 30 yd does not start it over.
    void TestPrey()
    {
        // 0 beside the dog, 1 and 3 far, 2 a spared one far off.
        std::vector<PreyView> const all{ { 4.f, false }, { 10.f, false }, { 30.f, true }, { 22.f, false } };
        std::array<int, 4> hits{};
        for (std::uint32_t roll = 0; roll < 100; ++roll)
            ++hits[*PreyOf(all, roll)];
        CHECK(hits[0] == 0 && hits[1] == 50 && hits[2] == 0 && hits[3] == 50);
        // Nobody far enough: whoever is not spared, near as they stand; then the spared; then nobody.
        CHECK(PreyOf({ { 4.f, false }, { 30.f, true }, { 9.9f, false } }, 1) == std::size_t(2));
        CHECK(PreyOf({ { 4.f, true }, { 30.f, true } }, 0) == std::size_t(0));
        CHECK(!PreyOf({}, 5));
        // A lone tank keeps every order; beside another one the main tank leaves the hunting dog.
        CHECK(!MainTankLeavesHunter(0) && !MainTankLeavesHunter(1) && MainTankLeavesHunter(2));
    }

    void TestChain()
    {
        CHECK(Tune::kChainWarnMs == 2000);
        auto const [warnings, litMs] = Hover(28.f, 32.f);
        CHECK(warnings == 1);
        CHECK(litMs >= 17000 && litMs <= 18000);
        CHECK(Hover(20.f, 29.9f).first == 0);
        CHECK(Hover(20.f, 32.f).second == 0);           // in and out again within the warning: it never burns
        // A bots' dog anywhere in its hold (1 yd deep: BossMechanics.Bots.Park.DepthYd) has a slack chain.
        CHECK(!ChainTaut(true, Tune::kHoldYd + Tune::kHoldRadius - 1.f));
        // A Sic's chain, taut at once, still burns most of the hunt.
        CHECK(Tune::kSicMs >= 4 * Tune::kChainWarnMs);
    }

    // The bots' dog spot: on his floor with room round it, within Trust, outside an Earthquake at the bots' heat.
    void TestHold()
    {
        Vec2 const spot = HoldSpot(kBoss);
        Arena const room = ArenaFor(kSlot);
        float const yd = std::hypot(spot.x - kBoss.x, spot.y - kBoss.y);
        CHECK(std::fabs(yd - Tune::kHoldYd) < 0.05f);
        CHECK(yd >= 20.f && yd + Tune::kHoldRadius < Tune::kTautYd);
        CHECK(yd > QuakeRadius(Tune::kBotHeat));
        CHECK(Tune::kHoldBearingDeg >= 0.f && Tune::kHoldBearingDeg <= 125.f);
        CHECK(room.Contains(kBoss, kBossZ));
        for (int i = 0; i < 8; ++i)
        {
            float const a = static_cast<float>(i) * 0.785398f;
            CHECK(room.Contains({ spot.x + std::cos(a) * 8.f, spot.y + std::sin(a) * 8.f }, kBossZ));
        }
        CHECK(Tune::kHoldRenewMs < Tune::kHoldMs);
    }

    // 256 mechanics a map: 40 players, every brand but his own, at the heat's ceiling.
    void TestBudget()
    {
        std::uint32_t const own = PeakMechanics(4, 2, Tune::kHeatCeiling);
        std::uint32_t const brands = MoltenCoreKit::PeakBrandMechanics(8);
        std::printf("golemagg peak at 40: own %u (bots' heat %u), brands %u\n", own, PeakMechanics(4, 2,
            Tune::kBotHeat), brands);
        CHECK(own + brands < 256);
        CHECK(PeakMechanics(4, 2, Tune::kBotHeat) + brands < 80);
    }

    struct Beats
    {
        std::uint32_t fired = 0;
        std::uint32_t late = 0;             // waited at all
        std::uint32_t forced = 0;           // fired inside the busy window
        std::uint32_t maxWait = 0;
        std::uint32_t earliestForced = Tune::kMoltenMs;
    };

    // Ten minutes against his real loop. `crackMs`: both dogs down this far into every Crusted (0: never).
    Beats RunBeats(std::uint32_t crackMs)
    {
        SlagLoop loop;
        loop.Start(false);
        MoltenCoreKit::BrandSchedule beats;
        beats.Start({}, 0, 0x3F, BRAND_NONE);
        Beats out;
        for (std::uint32_t t = kTick; t <= 600000; t += kTick)
        {
            loop.Update(kTick);
            if (crackMs && !loop.Molten() && loop.StateMs() >= crackMs)
            {
                loop.Halved(0);
                loop.Halved(1);
            }
            auto const busy = [&loop](std::uint32_t)
            {
                return loop.Molten() && MoltenCoreKit::InWindows(MoltenCoreKit::kBusyGolemagg, loop.StateMs());
            };
            for (MoltenCoreKit::BrandSchedule::Fired const& f : beats.Update(kTick, busy,
                [](std::uint32_t) { return false; }))
            {
                ++out.fired;
                out.maxWait = std::max(out.maxWait, f.atMs - f.dueMs);
                out.late += f.atMs > f.dueMs;
                if (busy(f.brand))
                {
                    ++out.forced;
                    out.earliestForced = std::min(out.earliestForced, loop.StateMs());
                }
            }
        }
        return out;
    }

    // The window is 10 s and the wait 5 s, so a beat due in its first half is forced in. It can never land on the start
    // of a Sic: the hunt is 5 s old by then. Golemagg never meets his own brand (the second chain pair).
    void TestBrandBeats()
    {
        CHECK((BrandsAgainst(kSlot, kBrandMaskAll) & BrandBit(BRAND_THERI)) == 0);
        for (std::uint32_t const crackMs : { 0u, 10000u, 12000u })
        {
            Beats const b = RunBeats(crackMs);
            std::printf("golemagg beats, crack at %u s: %u fired, %u waited, %u forced in, longest wait %u ms, "
                "earliest forced %u ms into a Molten\n", crackMs / 1000, b.fired, b.late, b.forced, b.maxWait,
                b.earliestForced);
            CHECK(b.fired >= 19);
            CHECK(b.maxWait <= MoltenCoreKit::kBrandMaxWaitMs);
            CHECK(b.forced * 2 <= b.fired);
            CHECK(b.forced == 0 || b.earliestForced >= Tune::kSicAtMs + MoltenCoreKit::kBrandMaxWaitMs - kTick);
        }
    }
}

int main()
{
    TestSlot();
    TestLoop();
    TestLongStep();
    TestCrack();
    TestCeiling();
    TestNumbers();
    TestPrey();
    TestChain();
    TestHold();
    TestBudget();
    TestBrandBeats();
    return Report("mcore_golemagg_test");
}
