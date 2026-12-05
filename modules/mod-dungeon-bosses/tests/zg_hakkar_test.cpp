// Host tests for HakkarLogic.h (Zul'Gurub D10, Hakkar the Soulflayer): the ids against ZulGurubRework.h, the deck
// traced from the navmesh (area, the stair heads, the block, Hakkar's free disc), the Sons' edge spots and the wave
// picks, the 60 s cycle's beats (normal and heroic), the counts at 10 / 20 / 30 / 40, the cup's arithmetic (the
// Tuning model's drink), Corrupted Blood's jump rule, the caps (rule 26) and rule 30's "when do these beats meet".
#include "../src/ZulGurub/HakkarLogic.h"
#include "check.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace ZulGurubRework;
using namespace ZgHakkar;

namespace
{
    bool Near(float a, float b, float eps)
    {
        return std::fabs(a - b) <= eps;
    }

    // A fixed sequence for the picks (deterministic).
    struct Seq
    {
        std::uint32_t s = 12345;
        std::uint32_t operator()(std::uint32_t n)
        {
            s = s * 1103515245u + 12345u;
            return n ? (s >> 8) % n : 0;
        }
    };

    std::uint32_t BeatOffset(std::vector<BeatAt> const& beats, Beat b)
    {
        for (BeatAt const& x : beats)
            if (x.beat == b)
                return x.offsetMs;
        return 0xFFFFFFFFu;
    }
}

int main()
{
    // ---- ids ----
    CHECK(kSlot == DATA_HAKKAR);
    CHECK(kEntry == 14834u);
    CHECK(std::strcmp(kKey, kBossKeys[kSlot]) == 0);
    CHECK(kWave == kSlotWave[kSlot]);
    CHECK(kSpellSlice.first == 216190u && kSpellSlice.last == 216259u);
    CHECK(kCreatureRange.first == 301491u && kCreatureRange.last == 301509u);
    CHECK(!kCreaturesFramework.Contains(kCreatureRange.first));
    CHECK(SPELL_SIPHON_DRAIN == kSpellSlice.first);
    CHECK(SPELL_ENDLESS_THIRST == kSpellSlice.first + kSpellCount - 1);
    CHECK(kSpellSlice.Contains(SPELL_ENDLESS_THIRST));
    CHECK(kSpellSlice.last < kSpellsHakkarHardMode.first);       // D10H keeps its own slice
    CHECK(kPoisonousBloodCopy == 216195u);                       // Df-28: the id WP-PB adds
    CHECK(NPC_SON == 301491u && NPC_POOL == 301492u);
    CHECK(kHardModeCreatureFirst == 301493u && kCreatureRange.Contains(kHardModeCreatureFirst));
    CHECK(kStockSonEntry == 11357u);
    CHECK(kLastText == TEXT_DEATH && TEXT_DRINK == 8);           // after the stock max (7), rule 35
    CHECK(TAG_KILL_SPOT >= kFirstTag && TAG_CORRUPTED <= kLastTag && TAG_POOLS == 396u);
    CHECK(TAG_KILL_SPOT != 408u && TAG_POOLS != 408u && TAG_CORRUPTED != 408u);   // HK9's (D10H) is taken

    // ---- the deck (NAVMESH 10) ----
    float const area = DeckArea();
    std::printf("  deck %.0f sq yd (outline %.0f, block %.0f; navmesh 6,690)\n", area, PolygonArea(kDeckOutline),
        PolygonArea(kDeckHole));
    CHECK(area > 6600.f && area < 6760.f);
    CHECK(Near(PolygonArea(kDeckHole), 307.f, 15.f));
    CHECK(OnDeck(kSpawn.x, kSpawn.y));
    CHECK(OnDeck(kBestDisc.x, kBestDisc.y));
    float const free = EdgeDistance(kSpawn.x, kSpawn.y);          // NM: a free disc of r 13.0 at his spawn
    CHECK(free > 11.f && free < 15.f);
    CHECK(EdgeDistance(kBestDisc.x, kBestDisc.y) > 25.f);        // NM: r 30.1
    // The block (NM's centre (-11789.6, -1621.7) falls in its open middle, the traced shape is a U): in the arena, no
    // floor; its middle is floor.
    CHECK(!OnDeck(-11790.f, -1614.f) && InOutline(-11790.f, -1614.f));
    CHECK(!OnDeck(-11781.f, -1620.f) && !OnDeck(-11796.f, -1634.f));
    CHECK(OnDeck(-11789.6f, -1621.7f));
    CHECK(!InOutline(-11700.f, -1650.f) && !InOutline(-11787.f, -1720.f));
    for (Vec2 const& st : kStairHeads)
        CHECK(InOutline(st.x, st.y));                            // section 7 #22 A: the stair heads are in
    CHECK(InDeckZ(50.1f) && InDeckZ(56.4f) && !InDeckZ(41.f) && !InDeckZ(21.f));
    Vec2 const edge = NearestOutlinePoint(-11760.f, -1650.f);    // a point 9 yd in from the east edge
    CHECK(std::hypot(edge.x - -11760.f, edge.y - -1650.f) < 10.f);

    // ---- the Sons' spots (section 7 #22 A) ----
    std::vector<Vec2> const& spots = SonSpots();
    std::printf("  son spots %zu\n", spots.size());
    CHECK(spots.size() >= 20);
    bool allOk = true;
    for (Vec2 const& s : spots)
    {
        bool ok = OnDeck(s.x, s.y) && EdgeDistance(s.x, s.y) >= Tune::kSonEdgeClearYd - 0.01f
            && PolygonEdgeDistance(kDeckOutline, s.x, s.y) <= Tune::kSonInsetYd + 0.5f;
        for (Vec2 const& st : kStairHeads)
            ok = ok && std::hypot(s.x - st.x, s.y - st.y) >= Tune::kSonStairClearYd;
        allOk = allOk && ok;
    }
    CHECK(allOk);
    for (bool heroic : { false, true })
    {
        Seq rand;
        std::vector<Circle> pools;
        for (int wave = 0; wave < 10; ++wave)
        {
            std::uint32_t const n = SonsPerWave(heroic);
            std::vector<std::size_t> const picks = PickSonSpots(spots, n, pools, rand);
            CHECK(picks.size() == n);
            for (std::size_t i = 0; i < picks.size(); ++i)
                for (std::size_t j = i + 1; j < picks.size(); ++j)
                    CHECK(picks[i] != picks[j]);
            // Each Son leaves a pool where it stood (the worst case for the next wave's spots).
            for (std::size_t i : picks)
                pools.push_back({ spots[i].x, spots[i].y, Tune::kPoolRadiusYd });
        }
    }
    {
        Seq rand;
        std::vector<Circle> none;
        std::vector<std::size_t> const picks = PickSonSpots(spots, 3, none, rand);
        CHECK(picks.size() == 3);
        for (std::size_t i = 0; i < picks.size(); ++i)
            for (std::size_t j = i + 1; j < picks.size(); ++j)
                CHECK(std::hypot(spots[picks[i]].x - spots[picks[j]].x, spots[picks[i]].y - spots[picks[j]].y)
                    >= Tune::kSonApartYd);
        // A deck under one huge pool still gets its Sons (the fallback pass).
        std::vector<Circle> full = { { kSpawn.x, kSpawn.y, 200.f } };
        CHECK(PickSonSpots(spots, 3, full, rand).size() == 3);
        std::vector<Vec2> empty;
        CHECK(PickSonSpots(empty, 3, none, rand).empty());
    }

    // ---- the cycle ----
    std::vector<BeatAt> const normal = CycleBeats(false);
    std::vector<BeatAt> const heroic = CycleBeats(true);
    CHECK(normal.size() == 5 && heroic.size() == 6);
    CHECK(BeatOffset(normal, Beat::Drink) == 0 && BeatOffset(normal, Beat::CorruptFirst) == 20000);
    CHECK(BeatOffset(normal, Beat::Sons) == 25000 && BeatOffset(normal, Beat::CorruptSecond) == 45000);
    CHECK(BeatOffset(normal, Beat::Pledge) == 52000 && BeatOffset(normal, Beat::Dread) == 0xFFFFFFFFu);
    CHECK(BeatOffset(heroic, Beat::CorruptSecond) == 43000 && BeatOffset(heroic, Beat::Dread) == 47000);
    for (std::size_t i = 1; i < heroic.size(); ++i)
        CHECK(heroic[i - 1].offsetMs <= heroic[i].offsetMs);
    CHECK(!BeatInCycle(Beat::Drink, 0) && BeatInCycle(Beat::Drink, 1) && BeatInCycle(Beat::Sons, 0));
    CHECK(CycleOf(59999) == 0 && CycleOf(60000) == 1 && OffsetIn(125000) == 5000);
    CHECK(DrinkAtMs(1) == 60000 && DrinkAtMs(10) == 600000);
    CHECK(!IsTenthDrink(9) && IsTenthDrink(10));
    CHECK(SoakFromMs(1) == 52000);
    // Five drinks land before a 6:00 kill (SPEC "Tuning starting points"); the eighth before 8:30 (Heroic).
    std::uint32_t before6 = 0, before830 = 0;
    for (std::uint32_t n = 1; n <= 10; ++n)
    {
        before6 += DrinkAtMs(n) < 360000 ? 1 : 0;
        before830 += DrinkAtMs(n) < 510000 ? 1 : 0;
    }
    CHECK(before6 == 5 && before830 == 8);

    // ---- counts at 10 / 20 / 30 / 40 (rule 11) ----
    std::uint32_t const sizes[] = { 10, 20, 30, 40 };
    std::uint32_t const per5[] = { 2, 4, 6, 8 };
    for (std::size_t i = 0; i < 4; ++i)
    {
        CHECK(PerK(sizes[i], Tune::kCorruptPerK) == per5[i]);
        CHECK(PerK(sizes[i], Tune::kPledgePerK) == per5[i]);
    }
    CHECK(SonsPerWave(false) == 2 && SonsPerWave(true) == 3);                 // flat: ruling 130
    CHECK(SonHealth(SonHealthPerPlayer(false), 20) == 90000u);               // SPEC: "two Sons at 90,000"
    CHECK(SonHealth(SonHealthPerPlayer(true), 20) == 100000u);
    CHECK(SonHealth(SonHealthPerPlayer(true), 40) == 200000u);
    CHECK(SonHealth(0xFFFFFFFFu, 40) == 0xFFFFFFFFu);                         // saturates
    CHECK(Tune::kHealthPerPlayer * 20u == 10300000u);
    CHECK(std::uint64_t(Tune::kHeroicHealthPerPlayer) * 40u == 42200000u);   // fits uint32 (the frame saturates)

    // ---- the cup (HK1) ----
    std::uint32_t const hp20 = 10300000;
    CHECK(CupHealth(hp20) == 515000u);
    CHECK(ShareTick(hp20, 20) == 515000u / 20u / 8u);
    CHECK(ShareTick(hp20, 0) == 0 && ShareTick(1, 40) == 1);
    CupTick const allPoisoned = CupOf(0, 20, hp20, 20, false, false);
    CHECK(allPoisoned.heal == 0 && allPoisoned.harm == std::uint64_t(ShareTick(hp20, 20)) * 20);
    CupTick const tenth = CupOf(0, 20, hp20, 20, false, true);
    CHECK(tenth.harm == 0);                                                   // HK8: poison no longer harms him
    CupTick const feast = CupOf(20, 0, hp20, 20, true, false);
    CHECK(feast.heal == std::uint64_t(ShareTick(hp20, 20)) * 20 * 3);         // heroic: three times
    CHECK(Near(DrinkNetPct(0, 20, false), -5.f, 0.001f));
    CHECK(Near(DrinkNetPct(20, 0, false), 5.f, 0.001f));
    CHECK(Near(DrinkNetPct(20, 0, true), 15.f, 0.001f));
    // His tank stays out of the soak (the ledger's Eligible): 19 of 20 poisoned, -4.5% a drink (the spec's 4.75% is
    // the harm alone; the tank's clean share heals 0.25%); heroic: the clean tank's share is worth three.
    CHECK(Near(DrinkNetPct(1, 19, false), -4.5f, 0.001f));
    CHECK(Near(DrinkNetPct(1, 19, true), -4.0f, 0.001f));
    // A raid that never takes poison heals him every drink and cannot win (SPEC "Failing path check").
    CHECK(DrinkNetPct(20, 0, false) > 0.f);
    CHECK(PctOf(hp20, Tune::kDrunkDryHealPct) == 515000u && PctOf(90000, Tune::kSonHealPctPerSecond) == 9000u);
    std::printf("  cup at 20 normal: %u a drink, %u a share a second; net -4.5%% with the tank clean\n",
        std::uint32_t(CupHealth(hp20)), ShareTick(hp20, 20));

    // ---- HK4 Corrupted Blood ----
    CHECK(Near(CorruptJumpYd(false), 5.f, 0.01f) && Near(CorruptJumpYd(true), 8.f, 0.01f));
    CHECK(CaughtDurationMs(false, 7000) == 7000 && CaughtDurationMs(false, 20000) == 12000);
    CHECK(CaughtDurationMs(true, 3000) == 12000);
    CHECK(!CarrierRestarts(false) && CarrierRestarts(true));
    CHECK(Tune::kCorruptMs / Tune::kCorruptTickMs == 6);                     // 6 ticks of 5%: 30% a carrier

    // ---- HK5, HK6: caps and the bots' counts (rule 26) ----
    CHECK(Tune::kFrenzyMaxStacks == 255);                                    // "no cap": the client's counter
    CHECK(BotFrenzyStacks(false) > BotFrenzyStacks(true) && BotFrenzyStacks(true) >= 1);
    CHECK(Tune::kSoulFlayMaxStacks == 12 && Tune::kSoulFlayMaxStacks * Tune::kSoulFlayEveryMs == 2 * Tune::kCycleMs);
    CHECK(Tune::kCycleMs / Tune::kSoulFlayEveryMs == 6);                      // 6 stacks at the swap: +60%

    // ---- rule 30: when do these beats meet ----
    // Corrupted Blood's second cast runs into the soak window on both difficulties (normal to 57 s: the corrupted take
    // a pool of their own; heroic to 55 s: they wait 3 s on clean floor, then dip), never into the drink.
    CHECK(CorruptRunsIntoWindow(Tune::kCorruptSecondMs) && CorruptRunsIntoWindow(Tune::kHeroicCorruptSecondMs));
    CHECK(!CorruptRunsIntoDrink(Tune::kCorruptSecondMs) && !CorruptRunsIntoDrink(Tune::kHeroicCorruptSecondMs));
    CHECK(!CorruptRunsIntoWindow(Tune::kCorruptFirstMs));
    CHECK(Tune::kCycleMs - (Tune::kHeroicCorruptSecondMs + Tune::kCorruptMs) == 5000);   // SPEC: "5 sec before"
    // The pledge's Favor reaches the drink (the bargain) and opens with the soak window.
    CHECK(FavorReachesDrink() && Tune::kPledgeAtMs == SoakFromMs(1) % Tune::kCycleMs);
    // The Sons come 5 s after the first Corrupted Blood and are due dead by about 40 s (SPEC), 12 s before the window.
    CHECK(Tune::kSonsAtMs - Tune::kCorruptFirstMs == 5000);
    CHECK(Tune::kSonsAtMs + Tune::kKillSpotLifeMs <= Tune::kCycleMs - Tune::kSoakLeadMs + 3000);
    // Dread (H 47 s) lands while the second Corrupted Blood runs (43-55): by design (SPEC Heroic).
    CHECK(Tune::kDreadAtMs > Tune::kHeroicCorruptSecondMs
        && Tune::kDreadAtMs + Tune::kDreadMs < Tune::kHeroicCorruptSecondMs + Tune::kCorruptMs);
    // The drink (0-8 s) ends before the first Corrupted Blood (20 s): the swap at 8 s has 12 s to settle.
    CHECK(Tune::kDrinkMs < Tune::kCorruptFirstMs);
    std::printf("  beats: drink 0-8 (swap 8), CB 20, Sons 25 (kill spots to 55), CB 45 (H 43, to 57 / 55), "
        "Dread H 47-49, pledge 52 (Favor to 62), window 52-60\n");

    return Report("zg_hakkar_test");
}
