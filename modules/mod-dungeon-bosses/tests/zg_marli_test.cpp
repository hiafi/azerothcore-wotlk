// Host tests for MarliLogic.h (Zul'Gurub D3, High Priestess Mar'li): the ids against ZulGurubRework.h, the counts at
// 10 / 20 / 30 / 40, the soft enrage and its cap, the cycle grid and rule 30's "when do these beats meet" table,
// feeding, eggs and their ceiling, and the picks.
#include "../src/ZulGurub/MarliLogic.h"
#include "check.h"
#include <cstring>
#include <set>

using namespace ZulGurubRework;
using namespace ZgMarli;

namespace
{
    void TestIds()
    {
        CHECK(kSlot == DATA_MARLI);
        CHECK(kEntry == 14510u);
        CHECK(std::strcmp(kKey, kBossKeys[kSlot]) == 0);
        CHECK(kWave == kSlotWave[kSlot]);
        CHECK(kSpellSlice.first == 215600u && kSpellSlice.last == 215669u);
        CHECK(kCreatureRange.first == 301420u && kCreatureRange.last == 301434u);
        CHECK(!kCreaturesFramework.Contains(kCreatureRange.first));
        // the spells are contiguous from the slice's start and stay inside D3's part of it
        CHECK(SPELL_SILK_WRAP == kSpellSlice.first);
        CHECK(SPELL_MOTHER_FEED_HEAL == kSpellSlice.first + kSpellCount - 1);
        CHECK(kSpellSlice.Contains(SPELL_MOTHER_FEED_HEAL));
        CHECK(!kSpellsMarliHardMode.Contains(SPELL_MOTHER_FEED_HEAL));
        // the creatures sit below D3H's top of the range
        for (std::uint32_t entry : { std::uint32_t(NPC_SILK_COCOON), std::uint32_t(NPC_HATCHLING),
                 std::uint32_t(NPC_BROOD_WEBBER), std::uint32_t(NPC_BROOD_BURSTER), std::uint32_t(NPC_BROOD_LEAPER) })
        {
            CHECK(kCreatureRange.Contains(entry));
            CHECK(!kHardModeCreatures.Contains(entry));
        }
        CHECK(kCreatureRange.Contains(kHardModeCreatures.first) && kCreatureRange.Contains(kHardModeCreatures.last));
        CHECK(ZgMarli::NPC_SPAWN_OF_MARLI == 15041u);
        CHECK(ZgMarli::GO_SPIDER_EGG == 179985u);
        // the tags sit in the Mar'li block (tag = 249 + the ML number)
        for (std::uint32_t tag : { std::uint32_t(TAG_WEB_SPRAY), std::uint32_t(TAG_POISON_SHOCK),
                 std::uint32_t(TAG_EGG_CARRIER), std::uint32_t(TAG_BURSTER), std::uint32_t(TAG_EGG_RING) })
            CHECK(tag >= 250u && tag <= 269u);
        CHECK(TAG_WEB_SPRAY == 249u + 4u && TAG_POISON_SHOCK == 249u + 6u && TAG_EGG_RING == 249u + 18u);
        // texts: the stock groups 0-4 untouched, the new ones after them, D3H's after those
        CHECK(EMOTE_WRAP == 5 && EMOTE_BROOD_WAKES == 9 && kFirstHardModeText == 10);
        // the frame's names
        CHECK(kHealthPerPlayer == 210000u && kHeroicHealthPerPlayer == 215000u);
    }

    void TestCounts()
    {
        std::uint32_t const sizes[] = { 10, 20, 30, 40 };
        std::uint32_t const cocoons[] = { 2, 4, 6, 8 };
        std::uint32_t const brood[] = { 3, 5, 8, 10 };         // 1 per 4, round half up
        std::uint32_t const broodH[] = { 3, 7, 10, 13 };       // 1 per 3
        std::uint32_t const lanes[] = { 1, 2, 3, 4 };
        std::uint32_t const lanesH[] = { 2, 4, 6, 8 };
        std::uint32_t const webbers[] = { 1, 2, 3, 4 };
        std::uint32_t const bursters[] = { 2, 4, 6, 8 };
        for (std::size_t i = 0; i < 4; ++i)
        {
            std::uint32_t const n = sizes[i];
            CHECK(CocoonCount(n) == cocoons[i]);
            CHECK(BroodCount(n, 1, false) == brood[i]);
            CHECK(BroodCount(n, 1, true) == broodH[i]);
            CHECK(LaneCount(n, false) == lanes[i]);
            CHECK(LaneCount(n, true) == lanesH[i]);
            CHECK(MixedWave(n).webbers == webbers[i]);
            CHECK(MixedWave(n).bursters == bursters[i]);
            CHECK(MixedWave(n).leapers == webbers[i]);
            CHECK(NestBroodCount(n) == cocoons[i]);
        }
        // below 10 and above 40 the count is clamped
        CHECK(CocoonCount(1) == 2 && CocoonCount(45) == 8);

        // the soft enrage: one more Spawn each wrap; the spec's "35 hatch by the fifth wrap at 20 players, 60 at 40"
        std::uint32_t at20 = 0;
        std::uint32_t at40 = 0;
        for (std::uint32_t w = 1; w <= 5; ++w)
        {
            at20 += BroodCount(20, w, false);
            at40 += BroodCount(40, w, false);
        }
        CHECK(at20 == 35);
        CHECK(at40 == 60);
        CHECK(BroodCount(20, 5, false) == 9);
        // rule 26: the cap, never reached before the hard enrage (7 wraps by 6:30; heroic 40: 13 + 6 = 19)
        CHECK(BroodCount(40, WrapsBy(Tune::kHardEnrageMs), true) == 19);
        CHECK(BroodCount(40, WrapsBy(Tune::kHardEnrageMs), true) < Tune::kBroodCap);
        CHECK(BroodCount(40, 100, true) == Tune::kBroodCap);

        // the wrap at 20 players after GAP-1 (rule 20 B): 4 cocoons (40,000) and 5 Spawn (25,000) = 65,000 (the
        // spec's 445,000 took the bots about 135 s)
        std::uint32_t const wrapHealth = CocoonCount(20) * Tune::kCocoonHealth
            + BroodCount(20, 1, false) * Tune::kSpawnHealth;
        CHECK(wrapHealth == 65000u);
        // her health at 20 (section 3.6): 4.20M normal, 4.30M heroic
        CHECK(DungeonKit::RaidCount::Clamp(20) * Tune::kHealthPerPlayer == 4200000u);
        CHECK(DungeonKit::RaidCount::Clamp(20) * Tune::kHeroicHealthPerPlayer == 4300000u);
        // Full Grown is three times a Spawn
        CHECK(Tune::kFullGrownHealth == 3 * Tune::kSpawnHealth);
    }

    void TestGrid()
    {
        CHECK(WrapAtMs(1) == 50000u && WrapAtMs(5) == 250000u);
        CHECK(WrapsBy(49999) == 0 && WrapsBy(50000) == 1 && WrapsBy(99999) == 1 && WrapsBy(100000) == 2);
        // seven wraps before the hard enrage (0:50 ... 5:50)
        CHECK(WrapsBy(Tune::kHardEnrageMs) == 7);
        CHECK(Tune::kHardEnrageMs % Tune::kWrapEveryMs != 0);

        // the troll beats in order from the pull
        TrollBeatAt b = NextTrollBeat(0);
        CHECK(b.atMs == 10000u && b.beat == TrollBeat::Volley);
        b = NextTrollBeat(b.atMs);
        CHECK(b.atMs == 15000u && b.beat == TrollBeat::Drain);
        b = NextTrollBeat(b.atMs);
        CHECK(b.atMs == 25000u && b.beat == TrollBeat::Enlarge);
        b = NextTrollBeat(45000);
        CHECK(b.atMs == 60000u && b.beat == TrollBeat::Volley);
        b = NextTrollBeat(49999);
        CHECK(b.atMs == 60000u);
        CHECK(std::strcmp(TrollBeatName(TrollBeat::Drain), "drain") == 0);

        // rule 30, "when do these beats meet": over the whole fight no troll beat lands on a wrap, the brood tick or
        // the enrage, the Drain channel (7 s) ends before the next troll beat, and the Enlarge bar (2 s) too.
        std::set<std::uint32_t> wraps;
        for (std::uint32_t n = 1; WrapAtMs(n) < Tune::kHardEnrageMs + Tune::kWrapEveryMs; ++n)
            wraps.insert(WrapAtMs(n));
        std::uint32_t at = 0;
        std::uint32_t beats = 0;
        while (true)
        {
            TrollBeatAt const next = NextTrollBeat(at);
            if (next.atMs > Tune::kHardEnrageMs)
                break;
            ++beats;
            CHECK(!wraps.count(next.atMs));
            CHECK(!wraps.count(next.atMs - Tune::kBroodAfterWrapMs));
            CHECK(next.atMs != Tune::kHardEnrageMs);
            std::uint32_t const bar = next.beat == TrollBeat::Drain ? Tune::kDrainMs
                : next.beat == TrollBeat::Enlarge ? Tune::kEnlargeCastMs : 0u;
            // the bar ends before the next troll beat and before the next wrap
            CHECK(next.atMs + bar < NextTrollBeat(next.atMs).atMs);
            CHECK(next.atMs + bar < WrapAtMs(WrapsBy(next.atMs) + 1));
            at = next.atMs;
        }
        // seven whole cycles (6 beats each) and five of the eighth's before 6:30
        CHECK(beats == 6u * 7u + 5u);

        // the spider beats after a wrap never share a tick: Corrosive 2 + 8k, Spray 4, Shock 6 + 8k, the mother 8
        // (H), the brood 1, the mixed wave 25 (H), within the 50 s until the next wrap
        std::set<std::uint32_t> spider;
        std::uint32_t spiderBeats = 0;
        auto add = [&spider, &spiderBeats](std::uint32_t offset)
        {
            ++spiderBeats;
            CHECK(!spider.count(offset));
            spider.insert(offset);
        };
        add(Tune::kBroodAfterWrapMs);
        add(Tune::kSprayAfterWrapMs);
        add(Tune::kMotherAfterWrapMs);
        add(Tune::kMixedWaveAfterWrapMs);
        for (std::uint32_t t = Tune::kCorrosiveFirstMs; t < Tune::kWrapEveryMs; t += Tune::kCorrosiveEveryMs)
            add(t);
        for (std::uint32_t t = Tune::kShockFirstMs; t < Tune::kWrapEveryMs; t += Tune::kShockEveryMs)
            add(t);
        CHECK(spiderBeats == spider.size());
        CHECK(!spider.count(0));
        // a heroic lane outlasts the 50 s cycle (60 s): two sprays overlap for 10 s (registry peak in the report)
        CHECK(Tune::kHeroicSprayLastsMs > Tune::kWrapEveryMs && Tune::kSprayLastsMs < Tune::kWrapEveryMs);
    }

    void TestFeeding()
    {
        CHECK(!IsFullGrown(19999, false) && IsFullGrown(20000, false));
        CHECK(!IsFullGrown(14999, true) && IsFullGrown(15000, true));
        CHECK(FeedScale(0, false) == Tune::kSpawnScale);
        CHECK(FeedScale(20000, false) == Tune::kFullGrownScale);
        CHECK(FeedScale(50000, false) == Tune::kFullGrownScale);
        CHECK(FeedScale(10000, false) > 1.99f && FeedScale(10000, false) < 2.01f);
        CHECK(FeedScale(7500, true) > 1.99f && FeedScale(7500, true) < 2.01f);
        // a fed player takes 5% a second for 20 s: 100% (H 8% for 15 s: 120%) from one Spawn: healers must answer
        CHECK(Tune::kFeedPct * float(Tune::kFullGrownFedMs / Tune::kFeedTickMs) == 100.f);
        CHECK(Tune::kHeroicFeedPct * float(Tune::kHeroicFullGrownFedMs / Tune::kFeedTickMs) == 120.f);

        // eggs: 1 per 2 s, the ceiling 20 (rule 26)
        CHECK(EggsFor(0) == 0 && EggsFor(1999) == 0 && EggsFor(2000) == 1 && EggsFor(9000) == 4);
        CHECK(EggsFor(40000) == Tune::kEggCap && EggsFor(400000) == Tune::kEggCap);
        // the Hatchlings of a capped carrier: 20 x 2,000 = 40,000, a wrap's four cocoons at 20 (GAP-1)
        CHECK(Tune::kEggCap * Tune::kHatchlingHealth == CocoonCount(20) * Tune::kCocoonHealth);
        CHECK(Tune::kHatchlingHealth < Tune::kSpawnHealth);

        // heals: 0.5% (Drain Life) and 1% (the mother) of her health, rounded down, at least 1
        CHECK(PctOfMax(4200000, Tune::kDrainHealBasisPoints) == 21000u);
        CHECK(PctOfMax(4300000, Tune::kMotherHealBasisPoints) == 43000u);
        CHECK(PctOfMax(199, Tune::kDrainHealBasisPoints) == 1u);
        CHECK(PctOfMax(0, Tune::kDrainHealBasisPoints) == 1u);

        // the drag follows the fastest free latched unit; none: it stops
        CHECK(DragRate(1.f, {}) == 0.f);
        CHECK(DragRate(1.f, { 0.5f, 1.2f }) == 1.f);
        CHECK(DragRate(2.f, { 0.3f }) > 0.59f && DragRate(2.f, { 0.3f }) < 0.61f);
        CHECK(DragRate(1.f, { -1.f }) == 0.f);
        // normal walk 2.5 yd/s for the 20 s of feeding: 50 yd, short of the 52 yd field (no nest loss on normal);
        // heroic run at 45% (3.15 yd/s) for 15 s: 47 yd (a second latch finishes a 52 yd drag)
        CHECK(2.5f * Tune::kDragWalkRate * float(Tune::kFullGrownFedMs / 1000) < 52.f);
        CHECK(7.f * Tune::kDragRunRate * float(Tune::kHeroicFullGrownFedMs / 1000) < 52.f);
    }

    void TestPicks()
    {
        // at most one tank among the wrapped
        std::vector<WrapCandidate> const c = { { 1, true }, { 2, false }, { 3, true }, { 4, false }, { 5, false } };
        std::vector<std::uint64_t> w = PickWrapTargets(c, { 0, 2, 1, 3, 4 }, 4);
        CHECK(w.size() == 4);
        CHECK(w[0] == 1 && w[1] == 2 && w[2] == 4 && w[3] == 5);
        w = PickWrapTargets(c, { 2, 0, 1 }, 4);
        CHECK(w.size() == 2 && w[0] == 3 && w[1] == 2);
        w = PickWrapTargets(c, { 1, 1, 9, 3 }, 2);
        CHECK(w.size() == 2 && w[0] == 2 && w[1] == 4);
        CHECK(PickWrapTargets(c, {}, 4).empty());
        CHECK(PickWrapTargets(c, { 0, 1 }, 0).empty());
        // BR-ML: the whole order for the backfill still holds one tank
        w = PickWrapTargets(c, { 0, 2, 1, 3, 4 }, std::uint32_t(c.size()));
        CHECK(w.size() == 4 && w[0] == 1 && w[3] == 5);

        // BR-ML backfill: try while short of the count, at most 2 x the count tries
        CHECK(WrapBackfillWants(4, 0, 0));
        CHECK(WrapBackfillWants(4, 3, 6));
        CHECK(!WrapBackfillWants(4, 4, 4));
        CHECK(!WrapBackfillWants(4, 1, 8));
        CHECK(!WrapBackfillWants(0, 0, 0));
        // the bot run's wrap 1: four refused, then four more tries wrap the rest
        std::uint32_t wrapped = 0;
        std::uint32_t tried = 0;
        for (bool const seats : { false, false, false, false, true, true, true, true, true })
        {
            if (!WrapBackfillWants(4, wrapped, tried))
                break;
            ++tried;
            wrapped += seats ? 1 : 0;
        }
        CHECK(tried == 8 && wrapped == 4);

        // the cocoon a brood unit goes for: the fewest claims, then the nearest
        CHECK(!PickCocoon({}).has_value());
        std::vector<CocoonSlot> slots = { { 10, 2, 5.f }, { 11, 1, 40.f }, { 12, 1, 20.f } };
        CHECK(*PickCocoon(slots) == 2);
        slots[2].claimed = 3;
        CHECK(*PickCocoon(slots) == 1);

        // the Burster's largest group
        std::vector<Point2> const players = { { 0.f, 0.f }, { 30.f, 0.f }, { 31.f, 1.f }, { 32.f, -1.f },
            { 60.f, 0.f } };
        CHECK(*LargestGroup(players, Tune::kGroupRadiusYd) == 1);
        CHECK(!LargestGroup({}, Tune::kGroupRadiusYd).has_value());
        CHECK(*LargestGroup({ { 0.f, 0.f } }, Tune::kGroupRadiusYd) == 0);

        // the Leaper's band, egg carriers first
        std::vector<LeapCandidate> const leap = { { 1, 5.f, false }, { 2, 15.f, false }, { 3, 39.f, false },
            { 4, 45.f, true } };
        std::vector<std::uint64_t> pool = LeapPool(leap, Tune::kLeapMinYd, Tune::kLeapMaxYd);
        CHECK(pool.size() == 2 && pool[0] == 2 && pool[1] == 3);
        std::vector<LeapCandidate> withCarrier = leap;
        withCarrier[2].eggCarrier = true;
        pool = LeapPool(withCarrier, Tune::kLeapMinYd, Tune::kLeapMaxYd);
        CHECK(pool.size() == 1 && pool[0] == 3);
        CHECK(LeapPool({ { 1, 5.f, true } }, Tune::kLeapMinYd, Tune::kLeapMaxYd).empty());
    }

    // GAP-1 (user ruling 2026-12-03, rule 20 B): the wrap against the bots' measured add rate (700 a second per 3
    // damage dealers; 14 of them at 20: about 3,267 a second). The latched brood must die inside the Full Grown clock
    // (heroic: with the mother's cocoon first, the bots' kill order), and the heroic drag must not reach the field
    // first.
    void TestRule20()
    {
        double const rate20 = 700.0 * 14.0 / 3.0;
        auto clearMs = [](std::uint64_t health, double rate) { return 1000.0 * double(health) / rate; };
        // normal: every wrap to the hard enrage (7 wraps) makes it; wrap 1 at 7.7 s, wrap 7 at 16.8 s of 20 s
        for (std::uint32_t w = 1; w <= WrapsBy(Tune::kHardEnrageMs); ++w)
            CHECK(clearMs(std::uint64_t(BroodCount(20, w, false)) * Tune::kSpawnHealth, rate20)
                < double(FullGrownFedMs(false)));
        CHECK(clearMs(std::uint64_t(BroodCount(20, 1, false)) * Tune::kSpawnHealth, rate20) < 8000.0);
        // heroic wrap 1: 7 Spawn and the mother's cocoon, 45,000 in 13.8 s of the 15 s clock (harder, makable)
        std::uint64_t const heroic1 = std::uint64_t(BroodCount(20, 1, true)) * Tune::kSpawnHealth + Tune::kCocoonHealth;
        CHECK(heroic1 == 45000u);
        CHECK(clearMs(heroic1, rate20) < double(FullGrownFedMs(true)));
        // heroic falls behind from wrap 2 (the soft enrage): 50,000 is 15.3 s
        CHECK(clearMs(heroic1 + Tune::kSpawnHealth, rate20) > double(FullGrownFedMs(true)));
        // the heroic drag (52 yd at 3.15 yd/s, 16.5 s) outlasts the bots' clear of wrap 1
        CHECK(1000.0 * 52.0 / (7.0 * Tune::kDragRunRate) > clearMs(heroic1, rate20));
        // the mother's (and the hard mode Avatar's) feed: a 10,000 cocoon opens in about 3 s at the bots' rate, so the
        // 1% a second heal returns about 3% of the bar (GAP-1: 10,000 a cocoon; the spec's 80,000 took 3.1 s at 26,040)
        CHECK(clearMs(Tune::kCocoonHealth, rate20) < 3100.0);
        // a normal wrap's cocoons after the brood: all open before the next wrap (50 s) at the bots' rate
        CHECK(clearMs(std::uint64_t(CocoonCount(20)) * Tune::kCocoonHealth
            + std::uint64_t(BroodCount(20, WrapsBy(Tune::kHardEnrageMs), false)) * Tune::kSpawnHealth, rate20)
            < double(Tune::kWrapEveryMs));
    }
}

int main()
{
    TestIds();
    TestCounts();
    TestGrid();
    TestFeeding();
    TestPicks();
    TestRule20();
    return Report("zg_marli_test");
}
