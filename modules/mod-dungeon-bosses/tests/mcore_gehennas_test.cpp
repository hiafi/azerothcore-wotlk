// Host tests for GehennasLogic.h (D3, Gehennas): the beats of both difficulties, a Rain's ticks, what Fire burns off,
// and the tanks' trade.
#include "../src/MoltenCore/GehennasLogic.h"
#include "../src/MoltenCore/BrandsLogic.h"
#include "../src/MoltenCore/MoltenCoreKitLogic.h"
#include "check.h"
#include <cstdio>
#include <map>
#include <vector>

using namespace McGehennas;

namespace
{
    constexpr std::uint32_t kStep = 50;

    std::vector<std::uint32_t> Beats(std::uint32_t until, std::uint32_t every, std::uint32_t offset)
    {
        std::vector<std::uint32_t> out;
        for (std::uint32_t t = kStep; t <= until; t += kStep)
            if (auto const beat = Crossed(t - kStep, t, every, offset))
                out.push_back(*beat);
        return out;
    }

    void TestSlotAndIds()
    {
        CHECK(kSlot == SLOT_GEHENNAS);
        CHECK(kBossEntries[kSlot] == NPC_GEHENNAS);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
        for (std::uint32_t id : { SPELL_CURSE, SPELL_DROUGHT, SPELL_SUNDER, SPELL_FIST_STUN })
            CHECK(id >= kSpellsGehennas.first && id <= kSpellsGehennas.last);
        for (std::uint32_t tag : { TAG_RAIN, TAG_CURE, TAG_FIST, TAG_FIRESTORM, TAG_GUARD_PARK })
            CHECK(tag >= kDrillTagsGehennas.first && tag <= kDrillTagsGehennas.last);
    }

    void TestCrossed()
    {
        CHECK(!Crossed(0, 5999, 6000, 6000));
        CHECK(Crossed(5999, 6000, 6000, 6000) == 6000u);
        CHECK(!Crossed(6000, 6000, 6000, 6000));
        CHECK(!Crossed(6000, 6100, 6000, 6000));        // once
        CHECK(Crossed(11990, 12040, 6000, 6000) == 12000u);
        CHECK(Crossed(0, 60000, 6000, 6000) == 60000u); // a stall fires one, not ten
        CHECK(!Crossed(10, 20, 0, 0));
        CHECK(Beats(60000, Tune::kCurseEveryMs, Tune::kCurseEveryMs).size() == 10);     // ten stacks a minute
    }

    void TestSchedule()
    {
        // Volleys 2.5 s off, Fists at 4 and 10 of each 12, so one lands every 6 s.
        std::vector<std::uint32_t> const volleys = Beats(20000, Tune::kVolleyEveryMs, Tune::kVolleyOffsetMs);
        CHECK((volleys == std::vector<std::uint32_t>{ 2500, 7500, 12500, 17500 }));
        CHECK((Beats(30000, Tune::kFistEveryMs, Tune::kFistOffsetMs[0]) == std::vector<std::uint32_t>{ 4000, 16000,
            28000 }));
        CHECK((Beats(30000, Tune::kFistEveryMs, Tune::kFistOffsetMs[1]) == std::vector<std::uint32_t>{ 10000,
            22000 }));
        // The Sunder never shares a second with the curse.
        for (std::uint32_t t : Beats(60000, Tune::kSunderEveryMs, Tune::kSunderOffsetMs))
            CHECK(t % Tune::kCurseEveryMs != 0);
    }

    void TestPhases()
    {
        for (std::uint32_t t = 0; t < 300000; t += 500)
            CHECK(PhaseAt(t, false) == Phase::Burning);
        CHECK(PhaseAt(0, true) == Phase::Burning);          // no Drought at the pull
        CHECK(PhaseAt(19999, true) == Phase::Burning);
        CHECK(PhaseAt(49999, true) == Phase::Burning);
        CHECK(PhaseAt(50000, true) == Phase::Dark);
        CHECK(PhaseAt(59999, true) == Phase::Dark);
        CHECK(PhaseAt(60000, true) == Phase::Drought);
        CHECK(PhaseAt(79999, true) == Phase::Drought);
        CHECK(PhaseAt(80000, true) == Phase::Burning);
        CHECK(PhaseAt(110000, true) == Phase::Dark);
        CHECK(PhaseAt(120000, true) == Phase::Drought);
        CHECK(NextPhaseMs(0, Phase::Drought) == 60000);
        CHECK(NextPhaseMs(60000, Phase::Drought) == 120000);
        CHECK(NextPhaseMs(75000, Phase::Burning) == 80000);
        CHECK(NextPhaseMs(10, Phase::Dark) == 50000);
        CHECK(NextPhaseMs(55000, Phase::Dark) == 110000);
        CHECK(VolleyPerPlayers(Phase::Drought) == 0);
        CHECK(VolleyPerPlayers(Phase::Burning) == 5);
        CHECK(VolleyPerPlayers(Phase::Dark) == 3);
        // The brands stay out of a Drought's first 3 s, and only those.
        CHECK(MoltenCoreKit::InWindows(MoltenCoreKit::kBusyGehennas, DroughtMsIn(121000)));
        CHECK(!MoltenCoreKit::InWindows(MoltenCoreKit::kBusyGehennas, DroughtMsIn(123000)));
    }

    void TestRains()
    {
        std::map<std::uint32_t, bool> normal;
        std::map<std::uint32_t, bool> heroic;
        for (std::uint32_t t = kStep; t <= 130000; t += kStep)
        {
            if (auto const r = RainDue(t - kStep, t, false))
                normal[r->at] = r->storm;
            if (auto const r = RainDue(t - kStep, t, true))
                heroic[r->at] = r->storm;
        }
        CHECK(normal.size() == 13);
        for (auto const& [at, storm] : normal)
            CHECK(at % 10000 == 0 && !storm);
        std::map<std::uint32_t, bool> const want{ { 10000, false }, { 20000, false }, { 30000, false },
            { 40000, false }, { 50000, false }, { 60000, true }, { 65000, true }, { 70000, true }, { 75000, true },
            { 80000, false }, { 90000, false }, { 100000, false }, { 110000, false }, { 120000, true },
            { 125000, true }, { 130000, true } };
        CHECK(heroic == want);
    }

    // The cure is shut for exactly the hits that fall into a Drought, whenever their warning began.
    void TestCureShut()
    {
        std::uint32_t across = 0;
        for (std::uint32_t const offset : Tune::kFistOffsetMs)
            for (std::uint32_t at = offset; at < 600000; at += Tune::kFistEveryMs)
            {
                std::uint32_t const land = at + Tune::kFistWindupMs;
                CHECK(!CureShut(land, false));
                std::uint32_t const loop = land % Tune::kLoopMs;
                CHECK(CureShut(land, true) == (land >= Tune::kLoopMs && loop < Tune::kDroughtMs));
                across += PhaseAt(at, true) != Phase::Drought && CureShut(land, true);
                CHECK(!(PhaseAt(at, true) == Phase::Drought && !CureShut(land, true)));
            }
        CHECK(across == 10);        // 58 to 61, 118 to 121 ... 598 to 601
        CHECK(!CureShut(59900, true) && CureShut(60000, true) && CureShut(79999, true) && !CureShut(80000, true));

        // No Rain of the fight's own clock burns as a Drought begins: the last lands at 52 and hits last at 58.
        for (std::uint32_t drought = Tune::kLoopMs; drought < 600000; drought += Tune::kLoopMs)
            for (std::uint32_t t = 100; t < drought; t += 100)
                if (std::optional<RainBeat> const rain = RainDue(t - 100, t, true); rain && !rain->storm)
                    CHECK(!NextRainTick(rain->at + Tune::kRainWarnMs, drought - 1)
                        || rain->at + Tune::kRainWarnMs > drought);

        CHECK(InspiredPct(20.f, false) == 20.f && InspiredPct(20.f, true) == 25.f);
    }

    void TestRainTicks()
    {
        std::uint32_t const land = 12000;
        std::vector<std::uint32_t> ticks;
        std::uint32_t now = 10000;
        while (auto const next = NextRainTick(land, now))
        {
            ticks.push_back(*next);
            now = *next;
        }
        CHECK((ticks == std::vector<std::uint32_t>{ 12000, 14000, 16000, 18000 }));
        CHECK(ticks.size() == RainTicks());
        CHECK(NextRainTick(land, 14500) == 16000u);         // rebuilt between two ticks: the phase holds
        CHECK(!NextRainTick(land, 18000));
        // Ten stacks take four ticks: 80% of a health bar (H3).
        std::uint32_t stacks = Tune::kCurseCap;
        for (std::size_t i = 0; i < ticks.size(); ++i)
            stacks -= std::min(stacks, Tune::kBurnPerOwnHit);
        CHECK(stacks == 0);
        CHECK(Tune::kFirePct * float(RainTicks()) == 80.f);
        // One Rain is burnt out before the next lands on normal.
        CHECK(Tune::kRainBurnMs + Tune::kRainWarnMs <= Tune::kRainEveryMs + Tune::kRainWarnMs);
    }

    void TestBurn()
    {
        CHECK(OwedStacks(0, 1) == 0);
        CHECK(OwedStacks(1, 1) == 2);
        CHECK(OwedStacks(2, 2) == 4);       // a tick and a Fist in one poll
        CHECK(OwedStacks(1, 2) == 2);       // his fire and somebody else's
        CHECK(OwedStacks(1, 0) == 0);       // immune: noted, never counted
        CHECK(MoltenCoreKit::BurnedDown(10, 1, Tune::kBurnPerOtherHit) - OwedStacks(1, 1) == 7);
        CHECK(MoltenCoreKit::BurnedDown(10, 5, 0) == 10);   // the Drought: nothing burns
        CHECK(Tune::kCurseCap * Tune::kCurseHealingPct == 100);
    }

    constexpr std::uint64_t A = 11;
    constexpr std::uint64_t B = 22;

    void TestSwaps()
    {
        SwapPlan const none;
        CHECK(DecideSwap({}) == none);
        CHECK(DecideSwap({ A, 0, { { B, B } }, { { 4, 4 } }, 4 }) == none);
        CHECK((DecideSwap({ A, 0, { { B, B } }, { { 5, 5 } }, 5 }) == SwapPlan{ Swap::Guards, 3 }));
        CHECK(DecideSwap({ A, 2, { { B, B } }, { { 5, 5 } }, 5 }) == none);         // the taker is not clean yet
        CHECK((DecideSwap({ A, 1, { { A, B } }, { { 1, 5 } }, 5 }) == SwapPlan{ Swap::Guards, 2 }));    // half done
        CHECK((DecideSwap({ A, 1, { { A, A } }, { { 1, 1 } }, 5 }) == SwapPlan{ Swap::Boss, 0 }));
        CHECK(DecideSwap({ B, 5, { { A, A } }, { { 1, 1 } }, 1 }) == none);                             // done
        CHECK((DecideSwap({ A, 0, { { A, A } }, { { 0, 0 } }, 0 }) == SwapPlan{ Swap::Guards, 3 }));    // the pull
        CHECK((DecideSwap({ A, 1, { { B, A } }, { { 1, 1 } }, 1 }) == SwapPlan{ Swap::Guards, 2 }));
        CHECK(DecideSwap({ A, 5, { { 0, 0 } }, { { 0, 0 } }, 0 }) == none);         // both Flamewakers dead
        CHECK((DecideSwap({ A, 0, { { B, 0 } }, { { 5, 0 } }, 5 }) == SwapPlan{ Swap::Guards, 1 }));
    }

    // Ten minutes of two bot tanks who follow the plan with one taunt each `tauntMs`: the trades go on for ever, both
    // ways, and nobody holds everything for longer than a trade needs.
    void TestTradesGoOnForever(std::uint32_t tauntMs)
    {
        struct Tank
        {
            std::uint32_t stacks = 0;
            std::uint32_t until = 0;
            std::uint32_t tauntAt = 0;
        };
        std::map<std::uint64_t, Tank> tanks{ { A, {} }, { B, {} } };
        std::uint64_t boss = A;
        std::array<std::uint64_t, 2> guard{ { A, A } };
        std::uint32_t trades = 0;
        std::uint32_t allOnOne = 0;
        std::uint32_t longestAll = 0;
        std::uint32_t capped = 0;
        for (std::uint32_t t = 1000; t <= 600000; t += 1000)
        {
            for (auto& [who, tank] : tanks)
                if (tank.stacks && t >= tank.until)
                    tank.stacks = 0;
            if (Crossed(t - 1000, t, Tune::kSunderEveryMs, Tune::kSunderOffsetMs))
                for (std::uint64_t who : { A, B })
                    if (guard[0] == who || guard[1] == who)
                    {
                        Tank& tank = tanks[who];
                        capped += tank.stacks >= Tune::kSunderMax ? 1 : 0;
                        tank.stacks = std::min(tank.stacks + 1, Tune::kSunderMax);
                        tank.until = t + Tune::kSunderMs;
                    }
            std::uint64_t const other = boss == A ? B : A;
            SwapPlan const plan = DecideSwap({ boss, tanks[boss].stacks, guard,
                { { tanks[guard[0]].stacks, tanks[guard[1]].stacks } }, tanks[other].stacks });
            if (plan.what == Swap::Boss && t >= tanks[other].tauntAt)
            {
                tanks[other].tauntAt = t + tauntMs;
                boss = other;
                ++trades;
            }
            else if (plan.what == Swap::Guards)
                for (std::size_t i = 0; i < guard.size(); ++i)
                {
                    std::uint64_t const taker = guard[i] == A ? B : A;
                    if (!(plan.guards & (1u << i)) || t < tanks[taker].tauntAt)
                        continue;
                    tanks[taker].tauntAt = t + tauntMs;
                    guard[i] = taker;
                    break;
                }
            allOnOne = guard[0] == boss && guard[1] == boss ? allOnOne + 1 : 0;
            longestAll = std::max(longestAll, allOnOne);
        }
        std::printf("  a taunt every %u s: %u trades in 10 min, %u s at most with everything on one tank, %u Sunders "
            "on a tank at five\n", tauntMs / 1000, trades, longestAll, capped);
        CHECK(trades >= 10);
        CHECK(longestAll <= tauntMs / 1000 + 2);
    }
}

int main()
{
    TestSlotAndIds();
    TestCrossed();
    TestSchedule();
    TestPhases();
    TestRains();
    TestCureShut();
    TestRainTicks();
    TestBurn();
    TestSwaps();
    for (std::uint32_t tauntMs : { 1000, 8000, 10000 })
        TestTradesGoOnForever(tauntMs);
    return Report("mcore_gehennas_test");
}
