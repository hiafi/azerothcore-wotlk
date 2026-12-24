// Host tests for TrashKitsALogic.h (T1): the numbers and pure rules of the six kinds of trash kit A.
#include "../src/MoltenCore/TrashKitsALogic.h"
#include "check.h"
#include <cmath>

using namespace McTrashA;

namespace
{
    bool Near(float a, float b)
    {
        return std::fabs(a - b) < 0.01f;
    }

    void TestIds()
    {
        for (std::uint32_t const id : { SPELL_FISTS_BAR, SPELL_FISTS_SHARE, SPELL_KNOCK_AWAY, SPELL_SOUL_BURN,
            SPELL_SPAWN_RISE, SPELL_FIREBALL, SPELL_PATH_MARK, SPELL_PATH_BURN, SPELL_PATH_LOOK, SPELL_NOVA_BAR,
            SPELL_NOVA_HIT, SPELL_SERRATED_BITE, SPELL_HOUND_RISE, SPELL_KINDLING_MARK, SPELL_KINDLING_BURN,
            SPELL_BREATH_BAR, SPELL_BREATH_HIT, SPELL_BREATH_TANK, SPELL_DETONATE_HIT, SPELL_DETONATE_LOOK })
            CHECK(kSpellsTrashA.Contains(id));
        for (std::uint32_t const tag : { TAG_FISTS, TAG_PATH_FLEE, TAG_PATH_BURN, TAG_KINDLING_MARK, TAG_KINDLING_POOL,
            TAG_BREATH })
            CHECK(kDrillTagsTrashA.Contains(tag));
        CHECK(kCreaturesTrashA.Contains(NPC_LAVA_SPAWN));
    }

    void TestGiant()
    {
        CHECK(Near(FistsTotalPct(20), 200.f) && Near(FistsTotalPct(40), 400.f));
        CHECK(Near(FistsTotalPct(3), 100.f) && Near(FistsTotalPct(60), 400.f));     // clamped as every count
        CHECK(FistsBodies(10) == 4 && FistsBodies(20) == 6 && FistsBodies(40) == 11);
        // With the helpers in, nobody takes more than 40%; alone, the tank takes a whole health bar or more.
        for (std::uint32_t held = 10; held <= 40; ++held)
        {
            CHECK(FistsTotalPct(held) / float(FistsBodies(held)) <= 40.f);
            CHECK(FistsTotalPct(held) >= 100.f);
        }
        // Two Giants never wind up together, and his knock never lands in his own windup or the other's.
        CHECK(Stagger(kFistsFirstMs, kFistsEveryMs, 1) - kFistsFirstMs >= kFistsWarnMs);
        CHECK(Stagger(kFistsFirstMs, kFistsEveryMs, 2) == kFistsFirstMs);
        CHECK(kKnockEveryMs == kFistsEveryMs && kKnockFirstMs >= kFistsFirstMs + kFistsWarnMs);
    }

    void TestFirelord()
    {
        CHECK(SpawnHealth(true) * 4 == SpawnHealth(false) * 5);         // heroic: +25%, as every trash mob
        CHECK(SpawnFits(0) && SpawnFits(15) && !SpawnFits(16) && !SpawnFits(17));
        // Left alone, one Spawn is two after 15 s, four after 30 and sixteen after 60; then none is added.
        std::size_t living = 1;
        for (std::uint32_t ms = kSplitMs; ms <= 6 * kSplitMs; ms += kSplitMs)
        {
            std::size_t const before = living;
            for (std::size_t i = 0; i < before; ++i)
                if (SpawnFits(living))
                    ++living;
            CHECK(living == std::min<std::size_t>(kSpawnCap, std::size_t(1) << (ms / kSplitMs)));
        }
        // A Spawn is two or three seconds of a raid's damage: the design's 24,800 at 20 players, the bots' 19,000.
        CHECK(20 * SpawnHealth(false) / 24800 <= 3 && 20 * SpawnHealth(true) / 19000 <= 4);
        // Two Firelords never burn or raise in the same second.
        CHECK(Stagger(kSoulBurnFirstMs, kSoulBurnEveryMs, 1) - kSoulBurnFirstMs == 5000);
        CHECK(Stagger(kSpawnFirstMs, kSpawnEveryMs, 1) - kSpawnFirstMs == 7500);
    }

    void TestAnnihilator()
    {
        CHECK(kPathSpeed < 7.f && kPathMs < kPathEveryMs);
        // The longest path, and how much of it still burns when the next one starts: none.
        float const walked = kPathSpeed * float(kPathMs) / 1000.f;
        CHECK(walked / kPathStepYd <= 12.f);
        CHECK(kPathLifeMs <= kPathEveryMs - kPathMs);
        // No gap between two patches.
        CHECK(kPathStepYd <= 2.f * kPathRadius);
        // Two take turns.
        CHECK(Stagger(kPathFirstMs, kPathEveryMs, 1) - kPathFirstMs >= kPathMs);
    }

    void TestImps()
    {
        CHECK(SwarmSize(10) == 20 && SwarmSize(15) == 30 && SwarmSize(20) == 40 && SwarmSize(40) == 40);
        CHECK(SwarmSize(3) == 20);
        CHECK(Near(ChorusPct(40, 40), 30.f) && Near(ChorusPct(20, 40), 15.f) && Near(ChorusPct(0, 40), 0.f));
        CHECK(Near(ChorusPct(20, 20), 30.f));                           // the same at every raid size
        CHECK(Near(ChorusPct(41, 40), 30.f) && Near(ChorusPct(1, 0), 0.f));
        CHECK(Near(SwarmMelee(40) * 40.f, 10.f) && Near(SwarmMelee(20) * 20.f, 10.f) && Near(SwarmMelee(10), 1.f));
        CHECK(ChorusBeat(0) == 0 && ChorusBeat(7999) == 0 && ChorusBeat(8000) == 1 && ChorusBeat(16000) == 2);
        CHECK(!ChorusWindsUp(0) && !ChorusWindsUp(6499) && ChorusWindsUp(6500) && ChorusWindsUp(7999)
            && !ChorusWindsUp(8000));
    }

    void TestHounds()
    {
        CHECK(HoundPack(10) == 5 && HoundPack(20) == 5 && HoundPack(24) == 6 && HoundPack(32) == 8
            && HoundPack(40) == 8);
        HoundWindow w;
        CHECK(w.Step(60000, 5, 0) == HoundVerdict::Wait && w.Ms() == 0);        // no clock before a fall
        CHECK(w.Step(4000, 5, 1) == HoundVerdict::Wait);
        CHECK(w.Step(5900, 5, 4) == HoundVerdict::Wait && w.Ms() == 9900);      // a later fall does not restart it
        CHECK(w.Step(100, 5, 4) == HoundVerdict::Rise && w.Ms() == 0);
        CHECK(w.Step(100, 5, 0) == HoundVerdict::Wait);
        CHECK(w.Step(9900, 5, 2) == HoundVerdict::Wait);
        CHECK(w.Step(5000, 5, 5) == HoundVerdict::AllDead);                     // all down: the clock is too late
        w.Reset();
        CHECK(w.Ms() == 0 && w.Step(1, 1, 1) == HoundVerdict::AllDead);
    }

    void TestAncient()
    {
        // The pool of a loop lies before its breath, and the next mark falls after it.
        CHECK(kKindlingFirstMs + kKindlingMarkMs < kBreathFirstMs);
        CHECK(kBreathFirstMs + kBreathWarnMs <= kKindlingFirstMs + kKindlingEveryMs);
        CHECK(kKindlingEveryMs == kBreathEveryMs);
        // Two dogs: one's windup never meets the other's.
        CHECK(Stagger(kBreathFirstMs, kBreathEveryMs, 1) - kBreathFirstMs > kBreathWarnMs);

        float const pi = 3.14159265f;
        CHECK(BreathTouches(0.f, 0.f, 0.f, 20.f, 0.f, 4.f));
        CHECK(BreathTouches(0.f, 0.f, 0.f, 38.f, 0.f, 4.f) && !BreathTouches(0.f, 0.f, 0.f, 40.f, 0.f, 4.f));
        CHECK(!BreathTouches(0.f, 0.f, 0.f, -20.f, 0.f, 4.f) && BreathTouches(0.f, 0.f, 0.f, -3.f, 0.f, 4.f));
        CHECK(!BreathTouches(0.f, 0.f, 0.f, 0.f, 20.f, 4.f));
        // 20 yd out the edge is at 27 degrees; a 4 yd pool reaches 11.5 degrees past it.
        auto at = [](float deg, float yd, float facing)
        {
            float const a = deg * 3.14159265f / 180.f + facing;
            return BreathTouches(5.f, -7.f, facing, 5.f + yd * std::cos(a), -7.f + yd * std::sin(a), 4.f);
        };
        CHECK(at(26.f, 20.f, 0.f) && at(38.f, 20.f, 0.f) && !at(40.f, 20.f, 0.f));
        CHECK(at(-38.f, 20.f, 0.f) && !at(-40.f, 20.f, 0.f));
        CHECK(at(38.f, 20.f, pi) && !at(40.f, 20.f, pi) && at(-38.f, 20.f, 6.f) && !at(-40.f, 20.f, 6.f));
    }
}

int main()
{
    TestIds();
    TestGiant();
    TestFirelord();
    TestAnnihilator();
    TestImps();
    TestHounds();
    TestAncient();
    return Report("mcore_trash_a_test");
}
