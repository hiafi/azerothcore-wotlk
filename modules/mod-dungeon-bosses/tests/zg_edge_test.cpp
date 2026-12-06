// Host tests for EdgeOfMadnessLogic.h (Zul'Gurub D8, The Edge of Madness): the ids against ZulGurubRework.h, the
// form order and clock, each form's beat table and where its beats meet (rule 30), the counts at 10 / 20 / 30 / 40
// against the kit's RaidCount::Targets (rule 11), what a heroic death leaves, the damage multiplier, the terrace's
// spots (section 7 #17 A, rule 18) and the throw.
#include "../src/ZulGurub/EdgeOfMadnessLogic.h"
#include "DungeonKitRaidCount.h"
#include "check.h"
#include <cmath>
#include <cstring>
#include <set>

using namespace ZulGurubRework;
using namespace ZgEdge;

namespace
{
    bool Near(float a, float b, float eps = 0.001f)
    {
        return std::fabs(a - b) <= eps;
    }

    float D(Point3 const& a, Point3 const& b)
    {
        return Dist2d(a.x, a.y, b.x, b.y);
    }

    // [from, to) of two windows overlap.
    bool Overlap(std::uint32_t a0, std::uint32_t a1, std::uint32_t b0, std::uint32_t b1)
    {
        return a0 < b1 && b0 < a1;
    }
}

int main()
{
    // ---- ids ----
    CHECK(kSlot == DATA_EDGE_OF_MADNESS);
    CHECK(kEntry == 15082u);
    CHECK(std::strcmp(kKey, kBossKeys[kSlot]) == 0);
    CHECK(kWave == kSlotWave[kSlot]);
    CHECK(kSpellSlice.first == 216040u && kSpellSlice.last == 216119u);
    CHECK(SPELL_CREDIT == ZulGurubRework::SPELL_EDGE_CREDIT);
    CHECK(SPELL_CREDIT == kSpellSlice.first);
    CHECK(kSpellSlice.Contains(kSpellSlice.first + kSpellCount - 1));
    CHECK(SPELL_AMBUSH_STRIKE == kSpellSlice.first + kSpellCount - 1);
    CHECK(kCreatureRange.first == 301473u && kCreatureRange.last == 301480u);
    CHECK(NPC_HAZZARAH_H == kCreatureRange.first);
    CHECK(kCreatureRange.Contains(NPC_CLOUD));
    CHECK(NPC_CLOUD == kCreatureRange.first + kCreatureCount - 1);
    CHECK(!kCreaturesFramework.Contains(kCreatureRange.first));
    CHECK(kStockEarthShock == 24685u);

    // the champions by entry, stock and heroic bodies
    for (std::size_t i = 0; i < kChampions; ++i)
    {
        CHECK(ChampionOfEntry(kStockEntry[i]) == static_cast<Champion>(i));
        CHECK(ChampionOfEntry(kHeroicEntry[i]) == static_cast<Champion>(i));
        CHECK(IsEdgeEntry(kStockEntry[i]));
    }
    CHECK(kHeroicEntry[0] == NPC_GRILEK);       // the frame's body stays the summoned entry on heroic
    CHECK(!IsEdgeEntry(NPC_HAZZARAH_H));        // the heroic bodies never write the slot's ObjectData
    CHECK(!ChampionOfEntry(NPC_ILLUSION));
    CHECK(kEdgeSummonEntry == NPC_GRILEK);

    // tags in the Edge's block, unique
    std::set<std::uint32_t> tags = { TAG_AVATAR, TAG_TREMOR, TAG_LUCID, TAG_BLADES, TAG_AMBUSH, TAG_CLOUD, TAG_FORKED,
        TAG_PREY_RUN, TAG_PARK };
    CHECK(tags.size() == 9u);
    for (std::uint32_t t : tags)
        CHECK(t >= kFirstTag && t <= kLastTag);
    CHECK(kFirstTag == 350u && kLastTag == 369u);
    CHECK(TAG_TREMOR == 349u + 4u && TAG_LUCID == 349u + 6u && TAG_BLADES == 349u + 9u && TAG_CLOUD == 349u + 12u);

    // ---- health (Build spec; HANDOFF 3.6) ----
    CHECK(Tune::kHealthPerPlayer == 310000u);
    CHECK(Tune::kHeroicHealthPerPlayer == 89000u);
    CHECK(DungeonKit::RaidCount::HealthFor(20, Tune::kHealthPerPlayer) == 6200000u);
    CHECK(DungeonKit::RaidCount::HealthFor(20, Tune::kHeroicHealthPerPlayer) * 4 == 7120000u);
    CHECK(DungeonKit::RaidCount::HealthFor(40, Tune::kHealthPerPlayer) == 12400000u);
    CHECK(Tune::kIllusionHealth == 5000u);

    // ---- EM1 the forms: Gri'lek, Hazza'rah, Renataki, Wushoolay, and round again; six in a 4:30 kill ----
    CHECK(FormAt(0) == Champion::Grilek);
    CHECK(FormAt(44999) == Champion::Grilek);
    CHECK(FormAt(45000) == Champion::Hazzarah);
    CHECK(FormAt(90000) == Champion::Renataki);
    CHECK(FormAt(135000) == Champion::Wushoolay);
    CHECK(FormAt(180000) == Champion::Grilek);
    CHECK(FormIndexAt(270000 - 1) + 1 == 6u);
    CHECK(FormStartMs(9) == Tune::kEnrageMs);   // the enrage closes the ninth form (6:45)
    CHECK(Tune::kEnrageMs == 405000u);

    // ---- each form's beats (rule 30): none before the 3 s pause ends, none resolving past the form's end ----
    using namespace NormalBeats;
    CHECK(BeatsInForm(kChase) == 3u);                                   // 3, 18, 33 (the last clipped to 12 s)
    CHECK(BeatsInForm(kTremor, Tune::kTremorWarnMs) == 4u);             // 5, 17, 29, 41
    CHECK(BeatsInForm(kEarthShock) == 6u);                              // 4 .. 44
    CHECK(BeatsInForm(kChainBurn, Tune::kChainBurnCastMs) == 3u);       // 6, 21, 36
    CHECK(BeatsInForm(kLucid, Tune::kSleepWarnMs + Tune::kSleepMs) == 2u);  // 10 (sleep 13-23), 30 (33-43)
    CHECK(BeatsInForm(kBlades, Tune::kBladesWarnMs) == 3u);             // 5, 20, 35
    CHECK(BeatsInForm(kAmbush, Tune::kAmbushWarnMs) == 2u);             // 12, 32
    CHECK(BeatsInForm(kCloud) == 3u);                                   // 4, 19, 34
    CHECK(BeatsInForm(kForked, Tune::kForkedWarnMs) == 3u);             // 8, 20, 32
    CHECK(BeatsInForm(kChain) == 4u);                                   // 10, 20, 30, 40
    for (Beat const& b : { kChase, kTremor, kEarthShock, kChainBurn, kLucid, kBlades, kAmbush, kCloud, kForked,
        kChain })
        CHECK(b.firstMs >= Tune::kPauseMs);
    CHECK(BeatTime(kChase, 2) == 33000u);
    CHECK(!BeatTime(kChase, 3));
    CHECK(!BeatTime(kForked, 3, Tune::kForkedWarnMs));                  // 44 + 2 would outlast the form

    // where the beats meet (rule 30; the report's table): Hazza'rah's second bar runs into the first Sleep's end
    // (21-23.5 against 13-23) and his third inside the second Sleep (36-38.5 against 33-43): the Lucid kick it
    CHECK(Overlap(21000, 23500, 13000, 23000));
    CHECK(Overlap(36000, 38500, 33000, 43000));
    CHECK(!Overlap(6000, 8500, 13000, 23000));
    // Renataki: the first Ambush (12-15) falls between the blades (5-7, 20-22); the second (32-35) ends as the third
    // blades' warning (35-37) starts
    CHECK(!Overlap(12000, 15000, 5000, 7000) && !Overlap(12000, 15000, 20000, 22000));
    CHECK(!Overlap(32000, 35000, 35000, 37000));
    // Wushoolay: the second cloud lands (21) inside the second cone's warning (20-22)
    CHECK(Overlap(20000, 22000, 21000, 21001));
    // Gri'lek: a Tremor's warning falls inside the chases (5-7 and 17-19 in the first, 3-18)
    CHECK(Overlap(5000, 7000, 3000, 18000) && Overlap(17000, 19000, 3000, 18000));

    // the heroic clocks (SPEC "Heroic")
    CHECK(NextOf(Tune::kHeroicSleepFirstMs, Tune::kHeroicSleepEveryMs, 0) == 20000u);
    CHECK(NextOf(Tune::kHeroicSleepFirstMs, Tune::kHeroicSleepEveryMs, 21000) == 65000u);
    CHECK(NextOf(Tune::kHeroicCloudFirstMs, Tune::kCloudEveryMs, 5000) == 5000u);
    CHECK(NextOf(Tune::kHeroicTremorFirstMs, Tune::kTremorEveryMs, 15000) == 26000u);
    CHECK(Tune::kHeroicAmbushFirstMs == 12000u && Tune::kAmbushEveryMs == 20000u);
    CHECK(Tune::kHeroicForkedFirstMs == 8000u && Tune::kHeroicBladesFirstMs == 10000u);

    // ---- counts (rule 11): the same as the kit's Targets, at every raid size ----
    for (std::uint32_t held = 1; held <= 45; ++held)
        for (std::uint32_t k : { 3u, 5u })
            CHECK(PerK(held, k) == DungeonKit::RaidCount::Targets(held, k));
    CHECK(PerK(10, Tune::kLucidPerK) == 2u && PerK(20, Tune::kLucidPerK) == 4u);
    CHECK(PerK(30, Tune::kLucidPerK) == 6u && PerK(40, Tune::kLucidPerK) == 8u);
    CHECK(PerK(10, Tune::kBladesPerK) == 3u && PerK(20, Tune::kBladesPerK) == 7u);
    CHECK(PerK(30, Tune::kBladesPerK) == 10u && PerK(40, Tune::kBladesPerK) == 13u);
    // illusions (1 per 5) never need more ring points than the ring has, at 40 even across two Sleeps
    CHECK(PerK(40, Tune::kIllusionPerK) * 2 <= kRingPoints);

    // ---- heroic: what a death leaves (EM16) ----
    std::uint32_t const all = kAllAlive;
    CHECK(all == 0xFu);
    std::uint32_t const noGrilek = all & ~1u;
    CHECK(!KitRuns(Kit::Chase, noGrilek));
    CHECK(KitRuns(Kit::Tremor, noGrilek));                 // every survivor casts it
    std::uint32_t const noHazzarah = all & ~2u;
    CHECK(KitRuns(Kit::Sleep, noHazzarah) && !KitRuns(Kit::ChainBurn, noHazzarah));
    std::uint32_t const noRenataki = all & ~4u;
    CHECK(KitRuns(Kit::Blades, noRenataki) && !KitRuns(Kit::Ambush, noRenataki));
    std::uint32_t const noWushoolay = all & ~8u;
    CHECK(KitRuns(Kit::Clouds, noWushoolay) && !KitRuns(Kit::Storm, noWushoolay));
    // the last one standing carries all four signatures and its own kit
    std::uint32_t const onlyRenataki = 4u;
    for (Kit k : { Kit::Tremor, Kit::Sleep, Kit::Blades, Kit::Clouds, Kit::Ambush })
        CHECK(KitRuns(k, onlyRenataki));
    CHECK(!KitRuns(Kit::Storm, onlyRenataki) && !KitRuns(Kit::Chase, onlyRenataki));
    CHECK(!KitRuns(Kit::Clouds, 0));
    CHECK(MadnessStacks(all) == 0u && MadnessStacks(noGrilek) == 1u && MadnessStacks(onlyRenataki) == 3u);
    CHECK(MadnessStacks(0) == Tune::kMadnessMaxStacks);    // the ceiling (rule 26)

    // ---- the multiplier (EM15-EM17; the percent hits ignore caster modifiers, rule 2) ----
    CHECK(Near(DamageMultiplier(0, false, false), 1.f));
    CHECK(Near(DamageMultiplier(1, false, false), 1.2f));
    CHECK(Near(DamageMultiplier(0, true, false), 1.5f));
    CHECK(Near(DamageMultiplier(0, false, true), 4.f));
    CHECK(Near(DamageMultiplier(3, true, true), 1.6f * 1.5f * 4.f));
    CHECK(Near(BladesPct(true), 40.f) && Near(AmbushPct(true), 70.f) && Near(CloudPct(true), 30.f));
    CHECK(Near(ForkedPct(true), 70.f) && Near(ChainPct(true), 20.f) && Near(ChainPct(false), 15.f));
    CHECK(CatchPct(true) >= 1000.f && Near(CatchPct(false), 90.f));

    // ---- the terrace (NM 8; section 7 #17 A) ----
    for (std::size_t i = 0; i < kRingPoints; ++i)
    {
        float const d = D(kIllusionRing[i], kBrazier);
        CHECK(d >= 34.5f && d <= 40.5f);
        CHECK(kIllusionRing[i].z >= kTerraceZMin && kIllusionRing[i].z <= kTerraceZMax);
    }
    // the nearest free ring point, then the next one once it is taken
    std::optional<std::size_t> const p0 = NearestRingPoint(-11850.f, -1890.f, 0);
    CHECK(p0 && *p0 == 0u);
    std::optional<std::size_t> const p1 = NearestRingPoint(-11850.f, -1890.f, 1u);
    CHECK(p1 && *p1 != 0u);
    CHECK(!NearestRingPoint(0.f, 0.f, (1u << kRingPoints) - 1));
    // heroic spots: the two tanked champions and Wushoolay past Shared madness's 15 yd; the healers by the brazier
    // reach every tank (rule 18: 36.5 yd)
    CHECK(D(kHazzarahSpot, kRenatakiSpot) > Tune::kSharedRadiusYd + 2 * kParkRadiusYd);
    CHECK(D(kHazzarahSpot, kWushoolaySpot) > Tune::kSharedRadiusYd);
    CHECK(D(kRenatakiSpot, kWushoolaySpot) > Tune::kSharedRadiusYd);
    for (Point3 const& p : { kHazzarahSpot, kRenatakiSpot, kWushoolaySpot, kNormalTankSpot })
    {
        CHECK(D(p, kBrazier) <= 36.5f - kParkRadiusYd);
        CHECK(D(p, kCentroid) <= kTerraceRadiusYd);
    }
    CHECK(D(kNormalTankSpot, kBrazier) <= 8.f);

    // ---- EM2 the throw: toward the brazier (onto the terrace), away from Gri'lek next to it ----
    {
        float const px = kBrazier.x + 20.f;
        float const py = kBrazier.y;
        Push const o = ThrowOrigin(px, py, 0.f, 0.f);
        // the knock runs from o through p: its direction must point at the brazier
        float const dx = px - o.x;
        float const dy = py - o.y;
        CHECK(dx < 0.f && Near(dy, 0.f));
        Push const close = ThrowOrigin(kBrazier.x + 1.f, kBrazier.y, 5.f, 6.f);
        CHECK(Near(close.x, 5.f) && Near(close.y, 6.f));
    }

    // ---- visible percents are round (multiples of 5) ----
    for (float pct : { Tune::kCatchPct, Tune::kTremorPct, Tune::kIllusionPct, Tune::kBladesPct, Tune::kAmbushPct,
        Tune::kCloudPct, Tune::kForkedPct, Tune::kChainPct, Tune::kSharedPct, Tune::kMadnessPct, Tune::kIronBloodPct,
        Tune::kEnragePct })
        CHECK(std::fmod(pct, 5.f) == 0.f);

    CHECK(kIllusionDisplays.size() == 4u);

    // ---- R-W2-A M1: a heroic sleeper's Stack lives one round and is renewed at the next Lucid ----
    CHECK(SleeperStackMs(false) == Tune::kSleepMs);
    CHECK(SleeperStackMs(true) == Tune::kHeroicSleepEveryMs);
    CHECK(SleeperStackMs(true) == Tune::kHeroicLucidMs);       // the Lucid it names stay Lucid as long as it lives

    return Report("zg_edge_test");
}
