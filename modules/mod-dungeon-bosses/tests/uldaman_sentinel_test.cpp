// Host tests for ObsidianSentinelLogic.h (Uldaman D4, the Obsidian Sentinel (7023)): the ids and tags, the directive
// cycle and its cast slots (section 7 #26 (d): never the same ability twice in a row across a switch), the marks
// crumbling at Destruction, Splintered's factor, the farthest and nearest picks (section 7 #24 A, OS6), the Glass
// Lance's run inside the cavern and its target swap (section 7 #26 (c)), the heals, the Reforging Shard's fate, the
// shard ceiling (rule 44), a dead shard's mirrors dropped (OS6) and the timers (rule 24).
#include "../src/Uldaman/ObsidianSentinelLogic.h"
#include "check.h"
#include <cmath>
#include <set>
#include <string>

using namespace UldamanSentinel;

namespace
{
    float Deg(float d)
    {
        return d * DungeonKit::kPi / 180.f;
    }

    bool Near(float a, float b, float eps = 1e-3f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIds()
    {
        CHECK(kSpellSlice.first == 214870 && kSpellSlice.last == 214909);
        CHECK(SPELL_DIRECTIVE_DESTRUCTION == 214870);
        CHECK(SPELL_MIRROR_HIT == 214870 + kSpellCount - 1);
        CHECK(kSpellCount <= kSpellSlice.Size());
        CHECK(SPELL_RECONSTITUTE == 214892 && SPELL_REFORGE == 214887);
        // The drill's Sentinel block 60-69 (MechanicDrill.h kUlTag*, WP-G2), every tag once.
        std::set<std::uint32_t> tags;
        for (DrillTag const& t : kDrillTags)
        {
            CHECK(t.tag >= 60 && t.tag <= 69);
            tags.insert(t.tag);
        }
        CHECK(tags.size() == kDrillTags.size());
        // Texts 0-6 (SP's lines).
        CHECK(SAY_AGGRO == 0 && EMOTE_DESTRUCTION == 1 && EMOTE_PRESERVATION == 2 && EMOTE_EXCAVATION == 3);
        CHECK(EMOTE_REFORGING_SHARD == 4 && EMOTE_RECONSTITUTE == 5 && SAY_DEATH == 6);
        CHECK(UldamanRework::NPC_OBSIDIAN_SENTINEL == 7023 && UldamanRework::NPC_OBSIDIAN_SHARD == 7209);
        CHECK(UldamanRework::NPC_REFORGING_SHARD == 301225);
        CHECK(NPC_SENTINEL_MARK == 301226);
        CHECK(UldamanRework::BOSS_OBSIDIAN_SENTINEL == 3);
        CHECK(SPELL_STOCK_SHARD_REFLECTION == 9941);
    }

    void TestTimers()
    {
        // Rule 24: every warning at least 1.5 s.
        CHECK(Tune::kSlamCastMs(false) == 3000 && Tune::kSlamCastMs(true) == 2500);
        CHECK(Tune::kSlamCastMs(true) >= UldamanRework::kWarningFloorMs);
        CHECK(Tune::kSplinterCastMs == 2000 && Tune::kSplinterMarkMs == 2500);
        CHECK(Tune::kLanceCastMs == 2500 && Tune::kReconstituteCastMs == 3000);
        CHECK(Tune::kMarkWarnMs >= UldamanRework::kWarningFloorMs);
        // SP OS1: 25 s / 20 s; casts at +4 / +11 / +18 (heroic +3 / +9 / +15), 7 s (heroic 6 s) apart.
        CHECK(Tune::kDirectiveMs(false) == 25000 && Tune::kDirectiveMs(true) == 20000);
        for (bool heroic : { false, true })
        {
            auto const& slots = Tune::kSlotMs(heroic);
            std::uint32_t const gap = heroic ? 6000 : 7000;
            CHECK(slots[0] == (heroic ? 3000u : 4000u));
            CHECK(slots[1] - slots[0] == gap && slots[2] - slots[1] == gap);
            // Every bar (the longest: Slam 3 s or Reconstitute 3 s) ends before the next slot and the next switch.
            std::uint32_t const longest = std::max(Tune::kSlamCastMs(heroic), Tune::kReconstituteCastMs);
            CHECK(slots[0] + longest < slots[1] && slots[1] + longest < slots[2]);
            CHECK(slots[2] + longest < Tune::kDirectiveMs(heroic));
            // A Splinter in the last slot lands its impact (2 s bar + 2.5 s marker) inside its directive (the Pit).
            CHECK(slots[2] + Tune::kSplinterCastMs + Tune::kSplinterMarkMs < Tune::kDirectiveMs(heroic));
        }
        // SP percents (Build spec).
        CHECK(Tune::kSlamPct(false) == 40.f && Tune::kSlamPct(true) == 60.f);
        CHECK(Tune::kSlamDigPct(false) == 30.f && Tune::kSlamDigPct(true) == 45.f);
        CHECK(Tune::kSplinterOutPct(false) == 40.f && Tune::kSplinterOutPct(true) == 55.f);
        CHECK(Tune::kSplinterDigPct(false) == 30.f && Tune::kSplinterDigPct(true) == 45.f);
        CHECK(Tune::kLanceOutPct(false) == 40.f && Tune::kLanceOutPct(true) == 60.f);
        CHECK(Tune::kLanceDigPct(false) == 30.f && Tune::kLanceDigPct(true) == 45.f);
        CHECK(Tune::kMarkPctPerSec(false) == 5.f && Tune::kMarkPctPerSec(true) == 8.f);
        CHECK(Tune::kReforgePctPerSec(false) == 1.f && Tune::kReforgePctPerSec(true) == 1.5f);
        CHECK(Tune::kReconstitutePct(false) == 8.f && Tune::kReconstitutePct(true) == 12.f);
        CHECK(Tune::kReforgeMs == 15000 && Tune::kReforgeTickMs == 1000);
        // Weakened only under 50% (SP approval check): the Excavation hits 30 / 45, never the 60% Destruction ones.
        CHECK(Tune::kSlamDigPct(true) < 50.f && Tune::kLanceDigPct(true) < 50.f && Tune::kSplinterDigPct(true) < 50.f);
        CHECK(Tune::kSlamOutYd == 15.f && Tune::kSlamInInnerYd == 6.f && Tune::kSlamInOuterYd == 20.f);
        CHECK(Tune::kSlamDigYd == 6.f && Tune::kSplinterYd == 6.f && Tune::kPitYd == 5.f && Tune::kRubbleYd == 6.f);
        CHECK(Tune::kLanceOutWidthYd == 5.f && Tune::kLanceDigWidthYd == 4.f && Tune::kLanceMinBehindYd == 10.f);
    }

    void TestDirectives()
    {
        CHECK(NextDirective(Directive::Destruction) == Directive::Preservation);
        CHECK(NextDirective(Directive::Preservation) == Directive::Excavation);
        CHECK(NextDirective(Directive::Excavation) == Directive::Destruction);
        CHECK(MarksCrumbleOn(Directive::Destruction));
        CHECK(!MarksCrumbleOn(Directive::Preservation) && !MarksCrumbleOn(Directive::Excavation));
        // Every order is a permutation of the three.
        for (Order const& o : kOrders)
        {
            std::set<Ability> s(o.begin(), o.end());
            CHECK(s.size() == 3);
        }
        // At the pull any of the six; after a switch never the last fired one first (section 7 #26 (d)).
        std::set<std::size_t> seen;
        for (std::uint32_t roll = 0; roll < 60; ++roll)
        {
            Order const o = PickOrder(std::nullopt, roll);
            for (std::size_t i = 0; i < kOrders.size(); ++i)
                if (kOrders[i] == o)
                    seen.insert(i);
        }
        CHECK(seen.size() == 6);
        for (std::uint8_t a = 0; a < kAbilityCount; ++a)
        {
            Ability const last = static_cast<Ability>(a);
            std::set<Ability> firsts;
            for (std::uint32_t roll = 0; roll < 200; ++roll)
            {
                Order const o = PickOrder(last, roll * 7919u + 13u);
                CHECK(o[0] != last);
                firsts.insert(o[0]);
            }
            CHECK(firsts.size() == 2);      // both other abilities can open
        }
        // A whole fight (100 s normal, 80 s heroic): the cycle D, P, E, D; three casts each; never twice in a row.
        for (bool heroic : { false, true })
        {
            std::uint32_t const period = Tune::kDirectiveMs(heroic);
            Directive d = Directive::Destruction;
            std::optional<Ability> last;
            std::uint32_t roll = 1;
            std::vector<Directive> seq;
            for (std::uint32_t at = 0; at < period * 4; at += period)
            {
                seq.push_back(d);
                Order const o = PickOrder(last, roll);
                roll = roll * 1103515245u + 12345u;
                if (last)
                    CHECK(o[0] != *last);
                last = o[2];
                d = NextDirective(d);
            }
            CHECK(seq.size() == 4 && seq[0] == Directive::Destruction && seq[1] == Directive::Preservation
                && seq[2] == Directive::Excavation && seq[3] == Directive::Destruction);
        }
        CHECK(std::string(NameOf(Directive::Excavation)) == "excavation");
        CHECK(std::string(NameOf(Ability::Lance)) == "lance");
        CHECK(std::string(NameOf(ReforgeEnd::Kicked)) == "kicked");
    }

    void TestSplintered()
    {
        CHECK(Near(SplinteredFactor(0), 1.f));
        CHECK(Near(SplinteredFactor(1), 0.95f));
        CHECK(Near(SplinteredFactor(3), 0.85f));
        CHECK(Near(SplinteredFactor(7), 0.85f));    // capped at 3 stacks
        CHECK(kSplinteredMaxStacks == 3 && kSplinteredScalePctPerStack == 10.f);
    }

    void TestPicks()
    {
        Vec2 const boss{ -163.76f, 387.99f };
        std::vector<Vec2> players{ { -160.f, 390.f }, { -150.f, 365.f }, { -175.f, 400.f }, { -163.f, 388.f } };
        CHECK(FarthestIndex(boss, players) == std::optional<std::size_t>(1));
        CHECK(!FarthestIndex(boss, {}));
        CHECK(NearestIndex(boss, players) == std::optional<std::size_t>(3));
        CHECK(!NearestIndex(boss, {}));
        // ties to the lower index
        CHECK(FarthestIndex({ 0.f, 0.f }, { { 1.f, 0.f }, { -1.f, 0.f } }) == std::optional<std::size_t>(0));
        CHECK(NearestIndex({ 0.f, 0.f }, { { 1.f, 0.f }, { -1.f, 0.f } }) == std::optional<std::size_t>(0));
    }

    void TestLance()
    {
        UldamanRework::RoomBox const& box = UldamanRework::kSentinelRoom;
        Vec2 const boss{ -163.76f, 387.99f };
        // East (+x) to maxX -133: 30.76 yd; north (+y) to maxY 409: 21.01 yd; capped by the maximum.
        CHECK(Near(RunInsideBox(boss, 0.f, 60.f, box), -133.f + 163.76f, 0.01f));
        CHECK(Near(RunInsideBox(boss, Deg(90.f), 60.f, box), 409.f - 387.99f, 0.01f));
        CHECK(Near(RunInsideBox(boss, Deg(180.f), 60.f, box), 190.f - 163.76f, 0.01f));
        CHECK(Near(RunInsideBox(boss, Deg(270.f), 60.f, box), 387.99f - 360.f, 0.01f));
        CHECK(Near(RunInsideBox(boss, 0.f, 10.f, box), 10.f));
        CHECK(RunInsideBox({ 0.f, 0.f }, 0.f, 60.f, box) == 0.f);   // outside the cavern
        // Diagonal: the nearer of the two walls.
        float const diag = RunInsideBox(boss, Deg(45.f), 60.f, box);
        CHECK(Near(diag, (409.f - 387.99f) / std::sin(Deg(45.f)), 0.01f));

        // Section 7 #26 (c): 10 yd of floor behind the target or it is swapped.
        CHECK(LanceTargetOk({ 10.f, 20.f }, 10.f));
        CHECK(!LanceTargetOk({ 12.f, 20.f }, 10.f));
        std::vector<LanceCandidate> c{ { 5.f, 9.f }, { 8.f, 30.f }, { 20.f, 25.f } };
        for (std::uint32_t roll = 0; roll < 20; ++roll)
            CHECK(PickLanceTarget(c, 10.f, roll) == std::optional<std::size_t>(1));
        std::vector<LanceCandidate> none{ { 5.f, 9.f }, { 20.f, 25.f } };
        std::set<std::size_t> any;
        for (std::uint32_t roll = 0; roll < 20; ++roll)
            any.insert(*PickLanceTarget(none, 10.f, roll));
        CHECK(any.size() == 2);     // nobody qualifies: anyone (tank included)
        CHECK(!PickLanceTarget({}, 10.f, 3));
        CHECK(Tune::kLanceMaxYd >= 58.f && Tune::kLanceMinYd == 5.f);   // NAVMESH: 5 to 58 yd
    }

    void TestHealsAndFates()
    {
        // OS3b / OS4b on the built health (UldamanRework.h Health).
        std::uint32_t const n = UldamanRework::Health::kObsidianSentinel(false);
        std::uint32_t const h = UldamanRework::Health::kObsidianSentinel(true);
        CHECK(PctOf(n, Tune::kReforgePctPerSec(false)) == 1050);
        CHECK(PctOf(h, Tune::kReforgePctPerSec(true)) == 6500);
        CHECK(PctOf(n, Tune::kReconstitutePct(false)) == 8400);
        CHECK(PctOf(h, Tune::kReconstitutePct(true)) == 52000);
        // The whole Reforge at most 15% / 22.5% back (SP: up to N 15%, H 22%).
        CHECK(Tune::kReforgeMs / Tune::kReforgeTickMs * Tune::kReforgePctPerSec(false) == 15.f);
        CHECK(ReforgingShardFate(false) == ShardFate::Crumble);
        CHECK(ReforgingShardFate(true) == ShardFate::Mirror);
        // The shards at the spec's numbers (s3.6: kit adds unscaled).
        CHECK(UldamanRework::Health::kObsidianShard(false) == 4000);
        CHECK(UldamanRework::Health::kObsidianShard(true) == 20000);
        CHECK(UldamanRework::Health::kReforgingShard(false) == 2500);
        CHECK(UldamanRework::Health::kReforgingShard(true) == 12500);
        // Rule 44: a ceiling, not a cap.
        CHECK(ShardCanSpawn(0) && ShardCanSpawn(Tune::kShardCeiling - 1) && !ShardCanSpawn(Tune::kShardCeiling));
        CHECK(Tune::kMirrorCeiling >= 2);   // SP: two at once is the designed case
    }

    // OS6 (R-2-S2A m1): a shard killed during the Lance's bar relays nothing; its mirrors leave the bar (their
    // handles are cancelled), the living shard's stay, in order.
    void TestMirrorsOfDeadShard()
    {
        struct M
        {
            int shard;
            int handle;
        };
        std::vector<M> mirrors{ { 1, 10 }, { 2, 20 }, { 1, 11 } };
        std::vector<M> const taken = TakeMirrorsOf(mirrors, [](int s) { return s == 1; });
        CHECK(taken.size() == 2 && taken[0].handle == 10 && taken[1].handle == 11);
        CHECK(mirrors.size() == 1 && mirrors[0].shard == 2 && mirrors[0].handle == 20);
        CHECK(TakeMirrorsOf(mirrors, [](int s) { return s == 1; }).empty());     // already dropped: nothing twice
        CHECK(mirrors.size() == 1);
        CHECK(TakeMirrorsOf(mirrors, [](int) { return true; }).size() == 1 && mirrors.empty());
    }

    void TestClock()
    {
        CHECK(NextDue(25000, 25000, 25000) == 50000);
        CHECK(NextDue(25000, 25000, 28000) == 50000);   // a switch held 3 s by a bar keeps the cadence
        CHECK(NextDue(25000, 25000, 70000) == 82500);   // never starves (rule 11)
    }
}

int main()
{
    TestIds();
    TestTimers();
    TestDirectives();
    TestSplintered();
    TestPicks();
    TestLance();
    TestHealsAndFates();
    TestMirrorsOfDeadShard();
    TestClock();
    return Report("uldaman_sentinel_test");
}
