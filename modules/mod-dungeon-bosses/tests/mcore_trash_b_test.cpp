// Host tests for TrashKitsBLogic.h (T2): the numbers and pure rules of the six kinds of trash kit B.
#include "../src/MoltenCore/TrashKitsBLogic.h"
#include "check.h"
#include <cmath>

using namespace McTrashB;

namespace
{
    bool Near(float a, float b)
    {
        return std::fabs(a - b) < 0.01f;
    }

    void TestIds()
    {
        for (std::uint32_t const id : { SPELL_SURGE_MARK, SPELL_SURGE_BAR, SPELL_SURGE_HIT, SPELL_SURGE_KNOCK,
            SPELL_TREMOR_BAR, SPELL_TREMOR_HIT, SPELL_TREMOR_LOCK, SPELL_BLOSSOM_CHANNEL, SPELL_BLOSSOM_TICK,
            SPELL_BLOSSOM_END, SPELL_CONE_BAR, SPELL_CONE_HIT, SPELL_BARRAGE_BAR, SPELL_BARRAGE_HIT, SPELL_REAVE_BAR,
            SPELL_REAVE_HIT, SPELL_MOLTEN_STRIKE })
            CHECK(kSpellsTrashB.Contains(id));
        for (std::uint32_t const tag : { TAG_SURGE, TAG_TREMOR, TAG_BLOSSOM, TAG_CONE, TAG_BARRAGE, TAG_REAVE })
            CHECK(kDrillTagsTrashB.Contains(tag));
    }

    void TestStagger()
    {
        // The first of a kind keeps the clock, the second runs half a period behind, the third is the first again.
        CHECK(Stagger(kBarrageFirstMs, kBarrageEveryMs, 0) == kBarrageFirstMs);
        CHECK(Stagger(kBarrageFirstMs, kBarrageEveryMs, 1) == kBarrageFirstMs + kBarrageEveryMs / 2);
        CHECK(Stagger(kBarrageFirstMs, kBarrageEveryMs, 2) == kBarrageFirstMs);
        // Two Destroyers never shake in the same second, and the second's windup starts after the first's ended.
        CHECK(Stagger(kTremorFirstMs, kTremorEveryMs, 1) - Stagger(kTremorFirstMs, kTremorEveryMs, 0)
            >= kTremorWarnMs);
        CHECK(Stagger(kReaveFirstMs, kReaveEveryMs, 1) - Stagger(kReaveFirstMs, kReaveEveryMs, 0) >= 1000);
    }

    void TestSurge()
    {
        // The lane is longer than its mark: a charge of 60 yd and the overrun fits the longest run it is given.
        CHECK(kSurgeMinYd < kSurgeMaxYd && kSurgeSkipYd < kSurgeMinYd);
        CHECK((kSurgeMaxYd + kSurgeOverrunYd) / kSurgeSpeed * 1000.f <= float(kSurgeRunMaxMs));
        // A 30% hit on a 3 s mark: walking out of a 6 yd lane takes a player on foot well under 3 s.
        CHECK(kSurgeWidthYd / 2.f / kRunnerSpeed * 1000.f < float(kSurgeWarnMs));
        CHECK(Near(kSurgePct, 30.f));
    }

    void TestBlossom()
    {
        CHECK(kBlossomTicks == 6 && kBlossomTicks * kBlossomTickMs == kBlossomMs);
        CHECK(Near(BlossomPct(1), 2.f) && Near(BlossomPct(5), 10.f) && Near(BlossomPct(6), 12.f));
        CHECK(Near(BlossomPct(9), 12.f));                       // no tick past the sixth
        // Everything it can take: 2 + 4 + 6 + 8 + 10 + 12 = 42% of the row, less every tick it is broken early.
        CHECK(Near(BlossomTaken(6), 42.f) && Near(BlossomTaken(0), 0.f) && Near(BlossomTaken(3), 12.f));
        CHECK(Near(BlossomTaken(9), 42.f));
        // The break is 30 yd: 28 yd away is not enough on its own, a runner breaks it in the first or second second.
        CHECK(!BlossomBroken(29.9f) && BlossomBroken(30.f) && BlossomBroken(45.f));
        CHECK(kBlossomPickYd < kBlossomBreakYd);
        CHECK(BlossomBreaksAt(28.f, kRunnerSpeed) == 1 && BlossomBreaksAt(10.f, kRunnerSpeed) == 3);
        CHECK(BlossomBreaksAt(0.f, kRunnerSpeed) == 5 && BlossomBreaksAt(0.f, 1.f) == 0);
        // Standing still costs 42%; nobody picked within 28 yd is more than 3 s of running from free.
        CHECK(BlossomBreaksAt(kBlossomPickYd, kRunnerSpeed) <= 1);
        CHECK(kBlossomEveryMs > kBlossomMs + kBlossomRetryMs);  // a channel is over before the next one is due
        // It ends with its channel, but the channel's own end at 6 s is no early one.
        CHECK(!BlossomCutShort(true, 0) && !BlossomCutShort(true, 9000));
        CHECK(BlossomCutShort(false, 50) && BlossomCutShort(false, 5700));
        CHECK(!BlossomCutShort(false, 5750) && !BlossomCutShort(false, 6000) && !BlossomCutShort(false, 6400));
    }

    void TestCone()
    {
        // It holds its turn for the windup and a quarter second more, never longer than the cadence leaves.
        CHECK(kConeHoldMs == kConeWarnMs + 250);
        CHECK(kConeHoldMs < kConeEveryMs && kConeArcDeg < 180.f && kConeYd == 20.f);
        CHECK(Near(kConePct, 50.f));
    }

    void TestBarrage()
    {
        CHECK(BarrageTargets(10) == 2 && BarrageTargets(20) == 4 && BarrageTargets(40) == 8);
        CHECK(BarrageTargets(5) >= 1);
        for (std::uint32_t held = 10; held <= 40; ++held)
            CHECK(BarrageTargets(held) >= 2 && BarrageTargets(held) <= held / 3);  // a third of the raid at most
        CHECK(Near(kBarragePct, 40.f) && Near(kBarrageRadius, 5.f));
    }

    void TestReaver()
    {
        // Section 7 #20 A: 50% on normal, 60% on heroic; nothing else about the Reave changes.
        CHECK(Near(ReavePct(false), 50.f) && Near(ReavePct(true), 60.f) && ReavePct(true) >= ReavePct(false));
        // The stacks climb with every Reave, capped at 5; the trade is at 3.
        CHECK(StrikeStacks(0) == 0 && StrikeStacks(3) == 3 && StrikeStacks(5) == 5 && StrikeStacks(40) == 5);
        CHECK(kStrikeSwapStacks <= kStrikeMaxStacks);
        // The third stack lands 3 s + 2 x 5 s + 2 s into the fight: 15 s, inside the 15 s the stacks last.
        CHECK(FirstSwapMs() == 15000);
        CHECK(kStrikeMs >= kReaveEveryMs * kStrikeMaxStacks / 2);
        // Each stack is 1% of the tank row a second; the last one the swap allows is 3%.
        CHECK(kStrikeHundredths == 100);
        // A Reaver in the 1.5 weight of pull 23 lives long enough for the trade at the design's 24,800 DPS.
        CHECK(kReaverWeight / 3.5f * 900000.f / 24800.f * 1000.f >= float(FirstSwapMs()));
    }

    void TestWeights()
    {
        CHECK(Near(kSurgerWeight, 1.f) && Near(kFirewalkerWeight, 1.f) && Near(kFlameguardWeight, 1.f));
        CHECK(Near(kElementalWeight, 1.f) && Near(kDestroyerWeight, 1.2f) && Near(kReaverWeight, 1.5f));
    }
}

int main()
{
    CHECK(kMapMoltenCore == 409);
    TestIds();
    TestStagger();
    TestSurge();
    TestBlossom();
    TestCone();
    TestBarrage();
    TestReaver();
    TestWeights();
    return Report("mcore_trash_b_test");
}
