// Host tests for MandokirLogic.h (Zul'Gurub D6, Bloodlord Mandokir): the ids against ZulGurubRework.h, the spec's
// numbers, the experience bar and the levels (time, hits, deaths, Gazes, Tributes; the Tuning starting points' 4:00,
// 4:30 and 7:00), what each level teaches, the growth of his percents, the counts at 10 / 20 / 30 / 40, the beat grid
// (rule 30), the spirits', evil spirits' and Tributes' spots on the plaza, the picks and the growth caps (rule 26).
#include "../src/ZulGurub/MandokirLogic.h"
#include "check.h"
#include <cmath>
#include <cstring>
#include <set>

using namespace ZulGurubRework;
using namespace ZgMandokir;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    float Dist2d(Point3 const& a, Point3 const& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    void TestIds()
    {
        CHECK(kSlot == DATA_MANDOKIR);
        CHECK(kEntry == 11382u);
        CHECK(std::strcmp(kKey, kBossKeys[kSlot]) == 0);
        CHECK(kWave == kSlotWave[kSlot]);
        CHECK(kSpellSlice.first == 215900u && kSpellSlice.last == 215969u);
        CHECK(SPELL_LEVEL == kSpellSlice.first);
        CHECK(SPELL_EVIL_SPIRIT_LOOK == kSpellSlice.first + kSpellCount - 1);
        CHECK(kSpellSlice.Contains(SPELL_EVIL_SPIRIT_LOOK));
        CHECK(kCreatureRange.first == 301457u && kCreatureRange.last == 301466u);
        CHECK(NPC_EVIL_SPIRIT == kCreatureRange.first);
        CHECK(NPC_TRIBUTE == kCreatureRange.first + kCreatureCount - 1);
        CHECK(kCreatureRange.Contains(NPC_TRIBUTE));
        CHECK(!kCreaturesFramework.Contains(kCreatureRange.first));
        CHECK(kEntryOhgan == 14988u && kEntryChainedSpirit == 15117u && kEntrySpeaker == 11391u);
        CHECK(kEntryJindo == 11380u);
        // KT-R: the ghost look is the Spirit of Redemption model by display (never form 32).
        CHECK(kGhostDisplay == 16031u);
        // Texts after the stock max (4), tags in the boss's block (310-329), BM's Gaze tag.
        CHECK(YELL_PULL == 5 && kLastText == 20);
        CHECK(TAG_GAZE == 314u);
        for (std::uint32_t tag : { TAG_GAZE, TAG_WHIRLWIND, TAG_CHARGE, TAG_LEAP, TAG_SPIRIT_RUN, TAG_EVIL_SPIRIT,
                 TAG_LANDING_SPIN })
            CHECK(tag >= kFirstTag && tag <= kLastTag);
        CHECK(TAG_WHIRLWIND == kFirstTag + 6 - 1 && TAG_CHARGE == kFirstTag + 7 - 1 && TAG_LEAP == kFirstTag + 12 - 1);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealthPerPlayer == 300000u);
        CHECK(Tune::kHeroicHealthPerPlayer == 335000u);
        CHECK(Tune::kHealthPerPlayer * 20u == 6000000u);
        CHECK(Tune::kHeroicHealthPerPlayer * 20u == 6700000u);
        CHECK(Tune::kOhganHealthPerPlayer * 20u == 600000u);
        CHECK(Tune::kTributeHealth == 25000u);
        // A clean kill at 4:00 on 24,800 effective at 20 (Tuning starting points): about 6.0 million.
        CHECK(std::uint32_t(240 * 24800) / 1000 == 5952);
    }

    void TestExperience()
    {
        // Time: 100 a minute (H every 45 s).
        CHECK(TimeXpMilli(60000, false) == 100000u);
        CHECK(TimeXpMilli(45000, true) == 100000u);
        CHECK(TimeXpMilli(30000, false) == 50000u);
        // A hit: 40 / the raid size (H 80): 2 at 20.
        CHECK(HitXpMilli(20, false) == 2000u);
        CHECK(HitXpMilli(20, true) == 4000u);
        CHECK(HitXpMilli(10, false) == 4000u);
        CHECK(HitXpMilli(40, false) == 1000u);
        CHECK(HitXpMilli(30, false) == 1333u);
        // A death 25 (H 50; with the bleed 100); a broken Gaze 5 (H 25); a Tribute 20.
        CHECK(DeathXpMilli(false, false) == 25000u);
        CHECK(DeathXpMilli(false, true) == 25000u);
        CHECK(DeathXpMilli(true, false) == 50000u);
        CHECK(DeathXpMilli(true, true) == 100000u);
        CHECK(GazeXpMilli(false) == 5000u && GazeXpMilli(true) == 25000u);
        CHECK(TributeXpMilli() == 20000u);
        // Levels: 100 a level from level 1; normal stops at 8.
        CHECK(LevelFor(0, false) == 1);
        CHECK(LevelFor(99999, false) == 1);
        CHECK(LevelFor(100000, false) == 2);
        CHECK(LevelFor(700000, false) == 8);
        CHECK(LevelFor(950000, false) == 8);
        CHECK(LevelFor(950000, true) == 10);
        CHECK(MeterFor(150000, false) == 50);
        CHECK(MeterFor(700000, false) == 100);
        CHECK(MeterFor(750000, true) == 50);
        // The Tuning starting points: a clean kill reaches level 5 at 4:00; level 8 by time alone at 7:00; heroic
        // level 6 at 3:45.
        CHECK(TimeOnlyMsToLevel(5, false) == 240000u);
        CHECK(LevelFor(TimeXpMilli(240000, false), false) == 5);
        CHECK(LevelFor(TimeXpMilli(239999, false), false) == 4);
        CHECK(TimeOnlyMsToLevel(8, false) == 420000u);
        CHECK(TimeOnlyMsToLevel(6, true) == 225000u);
        CHECK(LevelFor(TimeXpMilli(225000, true), true) == 6);
        // The enrage: 7:00 clean; ten deaths (every spirit) 4:30; 50 hits or 4 deaths a minute closer at 20.
        CHECK(EnrageMs(0, 0, 20) == 420000u);
        CHECK(EnrageMs(10, 0, 20) == 270000u);
        CHECK(EnrageMs(0, 50, 20) == 360000u);
        CHECK(EnrageMs(4, 0, 20) == 360000u);
        CHECK(EnrageMs(28, 0, 20) == 0u);
    }

    void TestGrowth()
    {
        // MK9: 15% at level 1, 16.5% at 2, 21% at 5; heroic 20%, 32% at 5, 35% at 6.
        CHECK(Near(ShoutPct(1, false), 15.f));
        CHECK(Near(ShoutPct(2, false), 16.5f));
        CHECK(Near(ShoutPct(5, false), 21.f));
        CHECK(Near(ShoutPct(1, true), 20.f));
        CHECK(Near(ShoutPct(5, true), 32.f));
        CHECK(Near(ShoutPct(6, true), 35.f));
        // MK2 and the other percents grow the same way; normal's level 8 enrage multiplies them by 4.
        CHECK(Near(DingPct(1, false), 20.f));
        CHECK(Near(DingPct(8, false), 34.f));
        CHECK(Near(GrownPct(Tune::kGuillotinePct, 3, false), 96.f));
        CHECK(Near(GrownPct(Tune::kWhirlwindPct, 2, false), 33.f));
        CHECK(Near(GrownPct(Tune::kChargePct, 3, false), 60.f));
        CHECK(Near(GrownPct(Tune::kLeapPct, 1, true), 40.f));
        CHECK(Near(Growth(8, false, true), 6.8f));
        CHECK(Near(Growth(1, true), 1.f));
        // The auras: one level stack a level gained; the size capped at 10 (rule 26), the damage at 255.
        CHECK(LevelStacks(1) == 0 && LevelStacks(2) == 1 && LevelStacks(8) == 7);
        CHECK(SizeStacks(8) == 7 && SizeStacks(12) == 10 && SizeStacks(200) == 10);
        CHECK(LevelStacks(300) == 255);
        // Rule 26 break-even: heroic levels by time alone stay far under the 255 ceiling for an hour.
        CHECK(LevelFor(TimeXpMilli(600000, true), true) == 14);
        CHECK(LevelFor(TimeXpMilli(3600000, true), true) == 81);
    }

    void TestLessons()
    {
        CHECK(LessonAt(1, false) == Lesson::None);
        CHECK(LessonAt(2, false) == Lesson::Whirlwind);
        CHECK(LessonAt(3, false) == Lesson::Charge);
        CHECK(LessonAt(4, false) == Lesson::Execute);
        CHECK(LessonAt(5, false) == Lesson::ChargeSpin);
        CHECK(LessonAt(6, false) == Lesson::None);
        CHECK(LessonAt(8, false) == Lesson::FullStrength);
        CHECK(LessonAt(6, true) == Lesson::GazeMore);
        CHECK(LessonAt(7, true) == Lesson::TwoCharges);
        CHECK(LessonAt(8, true) == Lesson::ExecuteMore);
        CHECK(LessonAt(9, true) == Lesson::None);
        CHECK(LessonText(Lesson::Whirlwind) == EMOTE_LEARN_WHIRLWIND);
        CHECK(LessonText(Lesson::FullStrength) == EMOTE_FULL_STRENGTH);
        CHECK(LessonText(Lesson::ExecuteMore) == EMOTE_LEARN_EXECUTE_MORE);
        CHECK(LessonText(Lesson::None) == 0);

        Kit const k1 = KitAt(1, false);
        CHECK(!k1.whirlwind && !k1.charge && !k1.execute && !k1.chargeSpin && k1.charges == 1);
        Kit const k5 = KitAt(5, false);
        CHECK(k5.whirlwind && k5.charge && k5.execute && k5.chargeSpin);
        CHECK(KitAt(8, false).gazePer == 10 && KitAt(8, false).charges == 1 && KitAt(8, false).executePer == 0);
        CHECK(KitAt(6, true).gazePer == 5 && KitAt(6, true).charges == 1);
        CHECK(KitAt(7, true).charges == 2 && KitAt(7, true).executePer == 0);
        CHECK(KitAt(8, true).executePer == 10);
    }

    void TestCounts()
    {
        // Gaze 1 per 10 (H 1 per 5 from level 6), at 10 / 20 / 30 / 40.
        std::uint32_t const sizes[4] = { 10, 20, 30, 40 };
        std::uint32_t const gaze[4] = { 1, 2, 3, 4 };
        std::uint32_t const gazeMore[4] = { 2, 4, 6, 8 };
        std::uint32_t const tributes[4] = { 2, 4, 6, 8 };
        std::uint32_t const executeMore[4] = { 1, 2, 3, 4 };
        for (int i = 0; i < 4; ++i)
        {
            CHECK(GazeTargets(sizes[i], 1, false) == gaze[i]);
            CHECK(GazeTargets(sizes[i], 6, false) == gaze[i]);
            CHECK(GazeTargets(sizes[i], 5, true) == gaze[i]);
            CHECK(GazeTargets(sizes[i], 6, true) == gazeMore[i]);
            CHECK(TributeCount(sizes[i]) == tributes[i]);
            CHECK(ExecuteMarks(sizes[i], 7, true) == 1);
            CHECK(ExecuteMarks(sizes[i], 8, true) == executeMore[i]);
            CHECK(ExecuteMarks(sizes[i], 8, false) == 1);
        }
        CHECK(PerK(10, 20) == 1);
        CHECK(PerK(15, 10) == 2);       // round half up
        CHECK(Tune::kSpirits == kSpiritCount);
        CHECK(kEvilSpiritCount == 8);
        CHECK(ExecuteKills(49.9f) && !ExecuteKills(50.f));
    }

    bool Has(std::vector<std::pair<std::uint32_t, Beat>> const& table, std::uint32_t at, Beat b)
    {
        for (auto const& entry : table)
            if (entry.first == at && entry.second == b)
                return true;
        return false;
    }

    int Count(std::vector<std::pair<std::uint32_t, Beat>> const& table, Beat b)
    {
        int n = 0;
        for (auto const& entry : table)
            n += entry.second == b ? 1 : 0;
        return n;
    }

    void TestGrid()
    {
        CHECK(NextOnGrid(1, 20000, 0) == 20000u);
        CHECK(NextOnGrid(20000, 20000, 0) == 20000u);
        CHECK(NextOnGrid(20001, 20000, 0) == 40000u);
        CHECK(NextOnGrid(1, 20000, 12000) == 12000u);
        CHECK(NextOnGrid(12001, 20000, 12000) == 32000u);
        CHECK(NextOnGrid(1, 30000, 15000) == 15000u);
        CHECK(NextOnGrid(60001, 25000, 0) == 75000u);

        // Rule 30: the beat table by time alone.
        auto const normal = BeatTable(420000, false);
        auto const heroic = BeatTable(420000, true);
        // Every Shout lands 3 s after a watch ends (the spec's "after each watch ends").
        int watchEnds = 0;
        for (auto const& entry : normal)
            if (entry.second == Beat::GazeWindowEnd)
            {
                ++watchEnds;
                CHECK(Has(normal, entry.first + 3000, Beat::Shout) || entry.first + 3000 > 420000);
            }
        CHECK(watchEnds == 20);
        // The first Whirlwind on the grid once level 2 (1:00): 75 s; the first Charge at level 3 (2:00): 120 s; the
        // first Execute mark at level 4 (3:00): 195 s (offset 15).
        CHECK(!Has(normal, 50000, Beat::Whirlwind) && Has(normal, 75000, Beat::Whirlwind));
        CHECK(!Has(normal, 90000, Beat::Charge) && Has(normal, 120000, Beat::Charge));
        CHECK(!Has(normal, 165000, Beat::ExecuteMark) && Has(normal, 195000, Beat::ExecuteMark));
        CHECK(Has(normal, 199000, Beat::ExecuteHit));
        // The spec says the Shout lands 3 s before each Execute mark: on this grid that holds for every other mark
        // (the 60 s beats); the rest have no Shout 3 s before (STAGE-D6 designer question).
        int shoutBefore = 0;
        for (auto const& entry : normal)
            if (entry.second == Beat::ExecuteMark)
                shoutBefore += Has(normal, entry.first - 3000, Beat::Shout) ? 1 : 0;
        CHECK(Count(normal, Beat::ExecuteMark) == 8 && shoutBefore == 4);
        // The Leap (offset 10), the Shout (offset 12) and the Gaze (offset 0) never share a moment.
        for (auto const& entry : normal)
            if (entry.second == Beat::Leap)
                CHECK(!Has(normal, entry.first, Beat::Shout) && !Has(normal, entry.first, Beat::Gaze));
        // Every 150 s the Whirlwind and the Charge are both due: the jobs run one after the other (the Charge first).
        CHECK(Has(normal, 150000, Beat::Whirlwind) && Has(normal, 150000, Beat::Charge));
        // Levels by time: seven level-ups on normal by 7:00 (2..8), nine on heroic (every 45 s).
        CHECK(Count(normal, Beat::LevelUp) == 7 && Count(heroic, Beat::LevelUp) == 9);
        // Heroic Tributes every 45 s.
        CHECK(Has(heroic, 45000, Beat::Tribute) && Has(heroic, 90000, Beat::Tribute));
        CHECK(Count(normal, Beat::Tribute) == 0);
        // Sorted.
        for (std::size_t i = 1; i < normal.size(); ++i)
            CHECK(normal[i - 1].first <= normal[i].first);
    }

    void TestRoom()
    {
        // The ride: along the ledge to its edge, a jump down to the plaza 18 yd from the fight spot.
        CHECK(kRideEdge.z > kLedgeZ && kLedge.z > kLedgeZ);
        CHECK(kRideLanding.z < kLedgeZ && kFightSpot.z < kLedgeZ);
        CHECK(Dist2d(kLedge, kRideEdge) < 13.f);
        CHECK(Dist2d(kRideLanding, kFightSpot) < 20.f);
        CHECK(OnPlaza(kRideLanding.x, kRideLanding.y, kRideLanding.z));
        CHECK(OnPlaza(kFightSpot.x, kFightSpot.y, kFightSpot.z));
        CHECK(!OnPlaza(kLedge.x, kLedge.y, kLedge.z));
        // Section 7 #19 A: the ten spirits 33-89 yd from the fight spot, walks 96-180 yd in rank order, on the plaza.
        std::set<std::pair<int, int>> seen;
        for (std::size_t i = 0; i < kSpiritCount; ++i)
        {
            float const d = Dist2d(kSpiritSpots[i], kFightSpot);
            CHECK(d >= 33.f && d <= 90.f);
            CHECK(OnPlaza(kSpiritSpots[i].x, kSpiritSpots[i].y, kSpiritSpots[i].z));
            if (i > 0)
                CHECK(kSpiritWalkYd[i] >= kSpiritWalkYd[i - 1]);
            CHECK(seen.insert({ int(kSpiritSpots[i].x), int(kSpiritSpots[i].y) }).second);
        }
        CHECK(kSpiritWalkYd[0] == 96.f && kSpiritWalkYd[kSpiritCount - 1] == 180.f);
        // The evil spirits: on the plaza or its entry lane, each at least 11 yd from every chained spirit.
        for (std::size_t e = 0; e < kEvilSpiritCount; ++e)
        {
            CHECK(Dist2d(kEvilSpiritSpots[e], kFightSpot) <= 135.f);
            for (std::size_t s = 0; s < kSpiritCount; ++s)
                CHECK(Dist2d(kEvilSpiritSpots[e], kSpiritSpots[s]) >= 11.f);
        }
        // The room's entry is 177 yd of walking from the fight spot (NM 6), off the leash circle.
        CHECK(Dist2d(kRoomEntry, kFightSpot) > kPlazaRadiusYd);
        // The Tributes: on the plaza, 44-48 yd out.
        for (std::size_t t = 0; t < kTributeSpotCount; ++t)
        {
            float const d = Dist2d(kTributeSpots[t], kFightSpot);
            CHECK(d >= 44.f && d <= 48.f);
            CHECK(OnPlaza(kTributeSpots[t].x, kTributeSpots[t].y, kTributeSpots[t].z));
        }
    }

    void TestPicks()
    {
        std::array<bool, kSpiritCount> spent{};
        CHECK(FirstUnspent(spent) == std::optional<std::size_t>(0));
        spent[0] = spent[1] = true;
        CHECK(FirstUnspent(spent) == std::optional<std::size_t>(2));
        // Of the ten, #03 (40 yd, index 9) is the nearest to the fight spot.
        std::array<bool, kSpiritCount> none{};
        CHECK(NearestUnspent(none, kFightSpot.x, kFightSpot.y) == std::optional<std::size_t>(9));
        CHECK(NearestUnspent(none, kSpiritSpots[4].x, kSpiritSpots[4].y) == std::optional<std::size_t>(4));
        std::array<bool, kSpiritCount> all{};
        all.fill(true);
        CHECK(!FirstUnspent(all) && !NearestUnspent(all, 0.f, 0.f));

        std::vector<float> const d = { 10.f, 40.f, 25.f, 40.f, 5.f };
        std::vector<std::size_t> const two = Farthest(d, 2);
        CHECK(two.size() == 2 && two[0] == 1 && two[1] == 3);
        CHECK(Farthest(d, 9).size() == 5);
        std::vector<float> const hp = { 90.f, 30.f, 30.f, 60.f };
        std::vector<std::size_t> const weak = Weakest(hp, 1);
        CHECK(weak.size() == 1 && weak[0] == 1);
        CHECK(Weakest(hp, 3)[2] == 3);
    }

    // R-FW M1: Ohgan back to the other tank after a Gaze's swap; R-W2-A m1: the Speaker found dead on the ledge.
    void TestFixes()
    {
        CHECK(OhganHandBackDue(false, true, 0, 0));
        CHECK(!OhganHandBackDue(true, true, 50000, 0));         // a watch open: the watched tank may not act
        CHECK(!OhganHandBackDue(false, false, 50000, 0));       // two tanks, one each: nothing to hand back
        CHECK(!OhganHandBackDue(false, true, 9999, 10000));     // the last hand back is too fresh
        CHECK(OhganHandBackDue(false, true, 10000, 10000));
        // The hand back waits out a whole watch: the Gaze's eyes are shorter than the grid, so one opens between.
        CHECK(Tune::kGazeAuraMs < Tune::kGazeEveryMs && Tune::kHandBackEveryMs >= 5000);

        CHECK(SpeakerRespawnDue(true, false, true));
        CHECK(!SpeakerRespawnDue(false, false, true));          // riding, or down at the fight spot
        CHECK(!SpeakerRespawnDue(true, true, true));            // SPECIAL (the ride is due) or DONE
        CHECK(!SpeakerRespawnDue(true, false, false));          // alive, or not loaded yet
    }
}

int main()
{
    TestIds();
    TestHealth();
    TestExperience();
    TestGrowth();
    TestLessons();
    TestCounts();
    TestGrid();
    TestRoom();
    TestPicks();
    TestFixes();
    return Report("zg_mandokir_test");
}
