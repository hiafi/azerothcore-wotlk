// Host tests for Dire Maul D4, Alzzin the Wildshaper (AlzzinLogic.h): the tier and its N / H / HM numbers against the
// Build spec, the ids inside their slices, the warning floor, the cavern (his spawn, the Vine and the columns), the
// tendril lanes (s7 #24 A: a clear first 15 yd, clipped at the first column or wall, at most 40 yd), forks, seeds,
// the wolf's lanes, cuts across tendrils, plant spots, PickClearSpot, the clocks and the latch; plus source checks
// on boss_alzzin_rework.cpp (NoAssist before UpdateVictim, the hard mode's arming order, the registry functions, the
// East word at the Breach, no loot or credit writes, no cooldown API) and the hooks header (AlzzinFight.h).
#include "AlzzinLogic.h"
#include "DireMaulRework.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulAlzzin;
using DungeonKit::Vec2;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    std::filesystem::path DireMaulSrc()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "DireMaul";
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    // A seeded uniform [0, 1) source (the engine's Rand01 shape).
    struct Rng
    {
        std::mt19937 gen;
        explicit Rng(unsigned seed) : gen(seed) { }
        float operator()() { return std::uniform_real_distribution<float>(0.f, 1.f)(gen) * 0.999999f; }
    };

    // ---- the tier and the numbers ----------------------------------------------------------------------------------

    void TestTier()
    {
        CHECK(TierFor(false, false) == Tier::Normal);
        CHECK(TierFor(false, true) == Tier::Normal);    // the hard mode is heroic only
        CHECK(TierFor(true, false) == Tier::Heroic);
        CHECK(TierFor(true, true) == Tier::HardMode);
        CHECK(std::string(TierName(Tier::HardMode)) == "hardmode");
        CHECK(std::string(FormName(Form::Heir)) == "heir");
        CHECK(std::string(SourceName(TendrilSource::Seed)) == "seed");
    }

    void TestNumbers()
    {
        using namespace Tune;
        // Health (s3.6, Build spec "Encounter")
        CHECK(kBossHealth(Tier::Normal) == 220000 && kBossHealth(Tier::Heroic) == 400000
            && kBossHealth(Tier::HardMode) == 650000);
        CHECK(kNodeHealth(Tier::Normal) == 8000 && kNodeHealth(Tier::Heroic) == 14000
            && kNodeHealth(Tier::HardMode) == 16000);
        CHECK(kMinionHealth(Tier::Normal) == 900 && kMinionHealth(Tier::Heroic) == 1000
            && kMinionHealth(Tier::HardMode) == 1000);
        // AZ1, AZ2
        CHECK(kFormMs == 20000);
        CHECK(kTendrilWidthYd == 3.f && kTendrilMinYd == 15.f);
        // R24: lanes top out at 25 / 25 / 35 yd (the hard mode reaches further than heroic); seeds keep 40.
        CHECK(kTendrilMaxYd(Tier::Normal) == 25.f && kTendrilMaxYd(Tier::Heroic) == 25.f
            && kTendrilMaxYd(Tier::HardMode) == 35.f);
        CHECK(kTendrilMaxYd(Tier::HardMode) >= kTendrilMaxYd(Tier::Heroic) && kSeedTendrilMaxYd == 40.f);
        CHECK(kGrowMs == 2000 && kTendrilTickMs == 1000);
        CHECK(kTendrilPct(Tier::Normal) == 5.f && kTendrilPct(Tier::Heroic) == 25.f
            && kTendrilPct(Tier::HardMode) == 30.f);
        CHECK(kRegrowMs(Tier::Normal) == 0 && kRegrowMs(Tier::Heroic) == 60000 && kRegrowMs(Tier::HardMode) == 25000);
        CHECK(!kForks(Tier::Normal) && kForks(Tier::Heroic) && kForks(Tier::HardMode));
        // AZ3
        CHECK(kShardPct(Tier::Normal) == 10.f && kShardPct(Tier::Heroic) == 10.f && kShardPct(Tier::HardMode) == 25.f);
        CHECK(kShardSpell(Tier::Normal) == SPELL_FELVINE_SHARD);
        CHECK(kShardSpell(Tier::HardMode) == SPELL_FELVINE_SHARD_HM);
        CHECK(kShardBuffMs == 20000);
        // AZ4
        CHECK(kWitherFirstMs == 5000 && kWitherSecondMs == 13000 && kWitherBarMs == 2000);
        CHECK(kWitherPct(Tier::Normal) == 50.f && kWitherPct(Tier::Heroic) == 70.f);
        CHECK(kWitherPct(Tier::HardMode) == 80.f);
        CHECK(kWitherDotHundredths(Tier::Normal) == 500 && kWitherDotHundredths(Tier::Heroic) == 800
            && kWitherDotHundredths(Tier::HardMode) == 800);
        CHECK(kWitherDotTickMs == 3000 && kWitherDotMs == 21000);
        CHECK(kHeirWitherEveryMs == 10000);
        // AZ5
        CHECK(kEnervateAtMs == 9000 && kEnervateCastMs == 2000 && kEnervateDrainMs == 10000);
        CHECK(kEnervateDrainPct(Tier::Normal) == 4.f && kEnervateDrainPct(Tier::Heroic) == 6.f);
        CHECK(kEnervateRangeYd == 30.f);
        // AZ6, AZ7
        CHECK(kRunStartMs == 2000 && kRunLaneWarnMs == 1500);
        CHECK(kRunOverrunYd(Tier::Normal) == 0.f && kRunOverrunYd(Tier::Heroic) == 10.f);
        CHECK(kRunPct(Tier::Normal) == 60.f && kRunPct(Tier::Heroic) == 80.f && kRunPct(Tier::HardMode) == 90.f);
        CHECK(kMangleHundredths(Tier::Normal) == 400 && kMangleHundredths(Tier::Heroic) == 600);
        CHECK(kMangleTickMs == 2000 && kMangleMs == 20000 && kMangleSlowPct == 50.f);
        // AZ8
        CHECK(kRootAtMs == 3000 && kRootHealPct == 2.f);
        // R22 B: heroic roots only tendrils grown before the tree form began; normal and the hard mode root any.
        CHECK(MayRoot(Tier::Heroic, 39999, 40000) && !MayRoot(Tier::Heroic, 40000, 40000));
        CHECK(!MayRoot(Tier::Heroic, 41500, 40000));
        CHECK(MayRoot(Tier::Normal, 41500, 40000) && MayRoot(Tier::HardMode, 41500, 40000));
        CHECK(kRootRadiusYd(Tier::Normal) == 0.f && kRootRadiusYd(Tier::Heroic) == 30.f);
        // R24 B: normal roots one, heroic at most 3 (6%/s), the hard mode uncapped (0).
        CHECK(kRootCap(Tier::Normal) == 1 && kRootCap(Tier::Heroic) == 3 && kRootCap(Tier::HardMode) == 0);
        CHECK(RootHealPerTick(100, kRootCap(Tier::Heroic)) == 6);
        // AZ9
        CHECK(kBreachPct(Tier::Normal) == 50.f && kBreachPct(Tier::Heroic) == 50.f);
        CHECK(kBreachPct(Tier::HardMode) == 65.f);
        CHECK(kBreachFirstWave == 6);
        CHECK(kWaveSize(Tier::Normal) == 2 && kWaveSize(Tier::Heroic) == 3 && kWaveSize(Tier::HardMode) == 3);
        CHECK(kWaveEveryMs == 15000);
        CHECK(kPlantMs(Tier::Normal) == 6000 && kPlantMs(Tier::Heroic) == 5000 && kPlantMs(Tier::HardMode) == 5000);
        // Rule 18 (R1 B): bots (about 700 add DPS per three DPS) kill the first wave's six imps inside the walk from
        // the wall (about 5.5 s) plus the plant clock, with at least 15% to spare on every tier.
        for (Tier t : { Tier::Normal, Tier::Heroic, Tier::HardMode })
        {
            float const killS = float(kBreachFirstWave * kMinionHealth(t)) / 700.f;
            float const windowS = 5.5f + float(kPlantMs(t)) / 1000.f;
            CHECK(killS * 1.15f <= windowS);
        }
        CHECK(kMinionHealth(Tier::Heroic) > kMinionHealth(Tier::Normal));
        CHECK(kPlantMs(Tier::Heroic) < kPlantMs(Tier::Normal));
        CHECK(kPlantMs(Tier::HardMode) <= kPlantMs(Tier::Heroic));
        CHECK(kPlantMinFromVineYd == 15.f);
        // AZ10
        CHECK(kPulseEveryMs == 5000);
        CHECK(kPulsePct(Tier::Normal) == 0.f && kPulsePct(Tier::Heroic) == 3.f && kPulsePct(Tier::HardMode) == 4.f);
        // The hard mode is at least heroic everywhere (feedback: hard mode at least heroic).
        CHECK(kTendrilPct(Tier::HardMode) >= kTendrilPct(Tier::Heroic));
        CHECK(kWitherPct(Tier::HardMode) >= kWitherPct(Tier::Heroic));
        CHECK(kRunPct(Tier::HardMode) >= kRunPct(Tier::Heroic));
        CHECK(kPulsePct(Tier::HardMode) >= kPulsePct(Tier::Heroic));
        CHECK(kRegrowMs(Tier::HardMode) <= kRegrowMs(Tier::Heroic));
        CHECK(kBreachPct(Tier::HardMode) >= kBreachPct(Tier::Heroic));
        CHECK(kNodeHealth(Tier::HardMode) >= kNodeHealth(Tier::Heroic));
        CHECK(kMinionHealth(Tier::HardMode) >= kMinionHealth(Tier::Heroic));
        // Rule 24: the warning floor.
        CHECK(kGrowMs >= DireMaulRework::kWarningFloorMs);
        CHECK(kWitherBarMs >= DireMaulRework::kWarningFloorMs);
        CHECK(kEnervateCastMs >= DireMaulRework::kWarningFloorMs);
        CHECK(kRunLaneWarnMs >= DireMaulRework::kWarningFloorMs);
    }

    // ---- the ids ---------------------------------------------------------------------------------------------------

    void TestIds()
    {
        std::vector<std::uint32_t> const spells{ SPELL_SHIFT_LOOK, SPELL_DIRE_WOLF_FORM, SPELL_TREE_FORM,
            SPELL_CREEPING_FELVINE, SPELL_TENDRIL_BEAM, SPELL_WITHER_BAR, SPELL_WITHER_PULSE, SPELL_WITHER_DOT,
            SPELL_ENERVATE, SPELL_RUN_THE_VINE, SPELL_MANGLE, SPELL_TAKE_ROOT, SPELL_WILD_REGENERATION,
            SPELL_FELVINE_SHARD, SPELL_FELVINE_SHARD_HM, SPELL_FELVINE_PULSE, SPELL_PLANT_SEED, SPELL_HEIR_BAR,
            SPELL_SEED_LOOK, SPELL_RUN_LOOK, SPELL_ROOT_LOOK, SPELL_ENERVATE_DRAIN_LOOK, SPELL_FELVINE_CONTACT,
            SPELL_WITHERED };
        CHECK(spells.size() == kSpellsUsed);
        std::set<std::uint32_t> const unique(spells.begin(), spells.end());
        CHECK(unique.size() == spells.size());
        for (std::uint32_t id : spells)
            CHECK(DireMaulRework::kSpellsAlzzin.Contains(id));
        CHECK(*unique.begin() == 217430 && *unique.rbegin() == 217430 + kSpellsUsed - 1);   // contiguous
        for (std::uint32_t id : { std::uint32_t(NPC_FELVINE_NODE), std::uint32_t(NPC_TENDRIL_STALKER),
                 std::uint32_t(NPC_SEED_STALKER) })
            CHECK(kCreaturesAlzzin.Contains(id) && !kCreaturesNightmareGrove.Contains(id));
        CHECK(kCreaturesAlzzin.last + 1 == kCreaturesNightmareGrove.first);
        CHECK(DireMaulRework::GO_FELVINE_SHARD == 301500);
        // G1-E's tag table: 498 Tendril, 499 RunVine (drilled); 506 and 507 D4's live-only ones; 500-505 D4H's.
        CHECK(TAG_TENDRIL == 498 && TAG_RUN_VINE == 499 && TAG_WITHER == 506 && TAG_SHARD == 507);
        // Text groups (E 1012-1025)
        CHECK(kSayAggro == 0 && kEmoteSatyr == 1 && kEmoteWolf == 2 && kEmoteTree == 3 && kSayTakeRoot == 4);
        CHECK(kSayBreach == 5 && kSayHardModePull == 6 && kSayTurned == 7 && kSayHeir == 8 && kSayDeath == 9);
        CHECK(DireMaulRework::BOSS_ALZZIN == 3);
        CHECK(kPhaseVine == 1 && kPhaseBreach == 2 && kPhaseHeir == 3);
    }

    // ---- the cavern ------------------------------------------------------------------------------------------------

    void TestCavern()
    {
        CHECK(InCavern(kSpawn));
        CHECK(InCavern(kVine));
        CHECK(!InCavern(kWall));        // the wall's corridor is cut at its mouth
        CHECK(InCavern(kSpawn, kSpawnZ));
        CHECK(!InCavern(kSpawn, kCavernZMax + 1.f));
        CHECK(Near(DungeonKit::Distance(kSpawn, kWall), 31.7f, 1.0f));     // the handoff's 31.7 yd
        for (Column const& c : kColumns)
        {
            CHECK(InCavern(c.center));
            CHECK(OnColumn(c.center));
            CHECK(!FloorClear(c.center, 0.1f));
        }
        CHECK(!OnColumn(kVine));
        CHECK(FloorClear(kSpawn, 1.f));
        CHECK(EdgeDistance(Vec2{ 0.f, 0.f }) == 0.f);
        CHECK(EdgeDistance(Vec2{ 262.f, -470.f }) > 10.f);    // the cavern's middle
        DungeonKit::Arena const arena = AlzzinArena();
        CHECK(arena.regions.size() == 1);
    }

    // ---- the tendrils (s7 #24 A) -----------------------------------------------------------------------------------

    // At each tier's top (R24: 25 / 25 / 35 yd), every bearing in 5 degree steps gives a lane: from the Vine, at
    // least 15 yd, at most the top, its band on the floor and off every column along its whole length.
    void TestVineLanes()
    {
        for (Tier tier : { Tier::Normal, Tier::Heroic, Tier::HardMode })
        {
            float const maxYd = Tune::kTendrilMaxYd(tier);
            int lanes = 0;
            int clipped = 0;
            int full = 0;
            for (int deg = 0; deg < 360; deg += 5)
            {
                std::optional<Lane> lane = VineLane(DegToRad(float(deg)), maxYd);
                CHECK(lane.has_value());
                if (!lane)
                    continue;
                ++lanes;
                CHECK(lane->from.x == kVine.x && lane->from.y == kVine.y);
                CHECK(lane->length + 1e-3f >= Tune::kTendrilMinYd);
                CHECK(lane->length <= maxYd + 1e-3f);
                CHECK(InCavern(lane->to));
                CHECK(Near(DungeonKit::Distance(lane->from, lane->to), lane->length, 0.05f));
                if (lane->length < maxYd - 0.01f)
                    ++clipped;
                else
                    ++full;
                for (float s = Tune::kClipStepYd; s <= lane->length; s += Tune::kClipStepYd)
                    CHECK(FloorClear(DungeonKit::Advance(lane->from, lane->bearing, s), Tune::kTendrilHalfYd));
            }
            CHECK(lanes == 72);
            CHECK(clipped > 0);     // the Vine sits in a corner: some bearings meet a wall or a column first
            CHECK(full > 0);        // and the open ones run the tier's whole top
        }
        // The CLEAR4 edge lanes (bearing 294 to (293.8, -459.8), the west ones near x 241-247) end nearer the Vine.
        std::optional<Lane> const edge = VineLane(DegToRad(294.f), Tune::kTendrilMaxYd(Tier::Heroic));
        CHECK(edge && DungeonKit::Distance(edge->to, kVine) <= 25.f + 1e-3f);
    }

    // Toward the cavern's middle the aim is kept; toward the north wall it turns to the nearest clear bearing.
    void TestVineLaneAim()
    {
        float const middle = DungeonKit::BearingTo(kVine, Vec2{ 262.f, -470.f });
        float const maxYd = Tune::kTendrilMaxYd(Tier::Heroic);
        std::optional<Lane> const kept = VineLane(middle, maxYd);
        CHECK(kept && Near(kept->bearing, NormalizeBearing(middle), 1e-3f));
        float const north = DungeonKit::BearingTo(kVine, Vec2{ 277.7f, -400.f });   // into the north wall
        std::optional<Lane> const turned = VineLane(north, maxYd);
        CHECK(turned.has_value());
        if (turned)
            CHECK(!Near(turned->bearing, NormalizeBearing(north), 1e-3f));
    }

    void TestForks()
    {
        float const maxYd = Tune::kTendrilMaxYd(Tier::Heroic);
        std::optional<Lane> const parent = VineLane(DungeonKit::BearingTo(kVine, Vec2{ 262.f, -470.f }), maxYd);
        CHECK(parent.has_value());
        if (!parent)
            return;
        std::vector<float> taken{ parent->bearing };
        std::optional<Lane> const fork = ForkLane(parent->bearing, 1, taken, maxYd);
        CHECK(fork.has_value());
        if (!fork)
            return;
        float d = std::fabs(NormalizeBearing(fork->bearing - parent->bearing));
        d = std::min(d, DungeonKit::kTwoPi - d);
        CHECK(RadToDeg(d) >= Tune::kBearingStepDeg - 0.01f);
        CHECK(fork->length + 1e-3f >= Tune::kTendrilMinYd);
        CHECK(fork->length <= maxYd + 1e-3f);
        // A side taken already: the other side.
        taken.push_back(fork->bearing);
        std::optional<Lane> const other = ForkLane(parent->bearing, 1, taken, maxYd);
        CHECK(other.has_value());
        if (other)
            CHECK(!Near(other->bearing, fork->bearing, 1e-3f));
        // CLEAR4: both sides taken: no fork (it never falls back onto a taken bearing).
        if (other)
            taken.push_back(other->bearing);
        CHECK(!ForkLane(parent->bearing, 1, taken, maxYd).has_value());
        CHECK(!ForkLane(parent->bearing, -1, taken, maxYd).has_value());
        // Every bearing taken: no fork from any parent.
        std::vector<float> all;
        for (int deg = 0; deg < 360; deg += 5)
            all.push_back(DegToRad(float(deg)));
        for (int deg = 0; deg < 360; deg += 5)
            CHECK(!ForkLane(DegToRad(float(deg)), 1, all, maxYd).has_value());
    }

    // CLEAR4: a family forking at every beat (the CLEAR4 294 edge tendril's) never puts two Nodes on one bearing; once
    // its side is full the forks stop instead of stacking.
    void TestForksNeverStack()
    {
        for (Tier tier : { Tier::Heroic, Tier::HardMode })
        {
            float const maxYd = Tune::kTendrilMaxYd(tier);
            for (float start : { 294.f, 200.f, 250.f })
            {
                std::optional<Lane> const first = VineLane(DegToRad(start), maxYd);
                CHECK(first.has_value());
                if (!first)
                    continue;
                std::vector<Lane> live{ *first };
                int skipped = 0;
                for (int beat = 0; beat < 6; ++beat)
                {
                    std::vector<Lane> const parents = live;
                    for (std::size_t i = 0; i < parents.size(); ++i)
                    {
                        std::vector<float> taken;
                        for (Lane const& l : live)
                            taken.push_back(l.bearing);
                        std::optional<Lane> const fork = ForkLane(parents[i].bearing, (i % 2) ? -1 : 1, taken, maxYd);
                        if (!fork)
                        {
                            ++skipped;
                            continue;
                        }
                        CHECK(fork->length <= maxYd + 1e-3f);
                        live.push_back(*fork);
                    }
                }
                CHECK(skipped > 0);     // 6 doublings outrun the 72 bearings: the skip path runs
                for (std::size_t i = 0; i < live.size(); ++i)
                    for (std::size_t j = i + 1; j < live.size(); ++j)
                    {
                        float d = std::fabs(NormalizeBearing(live[i].bearing - live[j].bearing));
                        d = std::min(d, DungeonKit::kTwoPi - d);
                        CHECK(RadToDeg(d) >= Tune::kBearingStepDeg - 0.01f);
                        CHECK(DungeonKit::Distance(live[i].to, live[j].to) > 0.5f);
                    }
            }
        }
    }

    // R24 B: the Tree roots the Node he walked to, then the nearest, up to the tier's cap.
    void TestRootCap()
    {
        std::vector<RootCandidate> const c{ { 7, -1.f }, { 3, 20.f }, { 9, 2.f }, { 4, 12.f }, { 5, 2.f },
            { 6, 29.f } };
        std::vector<std::uint32_t> const heroic = CapRooted(Tier::Heroic, c);
        CHECK(heroic.size() == 3 && heroic[0] == 7 && heroic[1] == 5 && heroic[2] == 9);   // ties: the lower id
        CHECK(CapRooted(Tier::HardMode, c).size() == c.size());
        std::vector<std::uint32_t> const normal = CapRooted(Tier::Normal, c);
        CHECK(normal.size() == 1 && normal[0] == 7);
        std::vector<std::uint32_t> const few = CapRooted(Tier::Heroic, { { 7, -1.f }, { 2, 5.f } });
        CHECK(few.size() == 2 && few[0] == 7 && few[1] == 2);
        CHECK(RootHealPerTick(400000, uint32_t(heroic.size())) == 24000);     // 6%/s at most

        // CLEAR4: the heroic kill order ranks the Nodes grown before the form began, never while he is rooted.
        CHECK(RankNodeAsRootable(Tier::Heroic, 39999, 40000, false));
        CHECK(!RankNodeAsRootable(Tier::Heroic, 40000, 40000, false));
        CHECK(!RankNodeAsRootable(Tier::Heroic, 39999, 40000, true));
        CHECK(!RankNodeAsRootable(Tier::Normal, 1000, 40000, false));
        CHECK(!RankNodeAsRootable(Tier::HardMode, 1000, 40000, false));
    }

    void TestSeedLanes()
    {
        Vec2 const seed{ 262.f, -470.f };
        CHECK(PlantSpotOk(seed));
        Lane const lane = SeedLane(seed);
        CHECK(lane.to.x == seed.x && lane.to.y == seed.y);     // the Node at the seed
        CHECK(lane.length <= Tune::kSeedTendrilMaxYd + 1e-3f);
        CHECK(lane.length + 1e-3f >= Tune::kSeedTendrilMinYd);
        // Its Vine end lies toward the Vine.
        CHECK(DungeonKit::Distance(lane.from, kVine) < DungeonKit::Distance(seed, kVine));
        // Too close to the Vine: never a plant spot.
        CHECK(!PlantSpotOk(Vec2{ kVine.x - 5.f, kVine.y - 5.f }));
        CHECK(!PlantSpotOk(kColumns[1].center));
        Rng rng(7);
        int found = 0;
        for (int i = 0; i < 200; ++i)
        {
            std::optional<Vec2> const spot = PickPlantSpot(rng);
            if (!spot)
                continue;
            ++found;
            CHECK(PlantSpotOk(*spot));
            CHECK(DungeonKit::Distance(*spot, kVine) >= Tune::kPlantMinFromVineYd);
        }
        CHECK(found >= 190);
    }

    void TestRunLanes()
    {
        Vec2 const from = kVine;
        std::optional<Lane> const t = VineLane(DungeonKit::BearingTo(kVine, Vec2{ 262.f, -470.f }), 20.f);
        CHECK(t.has_value());
        if (!t)
            return;
        Lane const normal = RunLane(from, t->to, 0.f);
        CHECK(Near(normal.length, t->length, 0.05f));
        Lane const heroic = RunLane(from, t->to, Tune::kRunOverrunYd(Tier::Heroic));
        CHECK(heroic.length > normal.length);
        CHECK(heroic.length <= normal.length + Tune::kRunOverrunYd(Tier::Heroic) + 1e-3f);
        CHECK(OnLane(heroic, DungeonKit::Advance(from, heroic.bearing, heroic.length - 0.5f)));
        CHECK(!OnLane(normal, DungeonKit::Advance(from, heroic.bearing, heroic.length - 0.1f), Tune::kTendrilHalfYd)
            || heroic.length - normal.length < 1.6f);
        CHECK(RunLanes(3) == 3 && RunLanes(30) == Tune::kRunLaneCeiling);
        CHECK(RunLaneResolveMs(0) == 1500 && RunLaneResolveMs(10) == 16500);
        // R-1-E MINOR-8: the last dash at 40 yd/s, capped at one lane's mark; the ceiling run still ends in form.
        CHECK(RunDashMs(0.f) == 0 && RunDashMs(20.f) == 500 && RunDashMs(30.5f) == 763 && RunDashMs(200.f) == 1500);
        CHECK(Tune::kRunStartMs + RunLaneResolveMs(Tune::kRunLaneCeiling - 1) + RunDashMs(1000.f) <= Tune::kFormMs);
        CHECK(Tune::kRunStartMs + RunLaneResolveMs(Tune::kRunLaneCeiling - 1) < Tune::kFormMs);
    }

    void TestCuts()
    {
        Lane const tendril{ Vec2{ 0.f, 0.f }, Vec2{ 20.f, 0.f }, 0.f, 20.f };
        CHECK(SegmentGap(Vec2{ 10.f, -5.f }, Vec2{ 10.f, 5.f }, tendril.from, tendril.to) == 0.f);   // crossing
        CHECK(CutCrosses(tendril, Vec2{ 10.f, -5.f }, Vec2{ 10.f, 5.f }, 1.5f));
        CHECK(CutCrosses(tendril, Vec2{ 0.f, 2.5f }, Vec2{ 20.f, 2.5f }, 1.5f));     // parallel, bands touch
        CHECK(!CutCrosses(tendril, Vec2{ 0.f, 5.f }, Vec2{ 20.f, 5.f }, 1.5f));
        CHECK(!CutCrosses(tendril, Vec2{ 25.f, -5.f }, Vec2{ 25.f, 5.f }, 1.5f));    // past its tip
        CHECK(OnLane(tendril, Vec2{ 10.f, 1.4f }));
        CHECK(!OnLane(tendril, Vec2{ 10.f, 1.6f }));
        CHECK(OnLane(tendril, Vec2{ 10.f, 1.6f }, Tune::kTendrilHalfYd, 0.5f));
    }

    void TestClearSpot()
    {
        std::vector<Lane> tendrils;
        for (float deg : { 200.f, 240.f, 280.f })
            if (std::optional<Lane> l = VineLane(DegToRad(deg), Tune::kTendrilMaxYd(Tier::Heroic)))
                tendrils.push_back(*l);
        Rng rng(11);
        Vec2 const center = kSpawn;
        for (int i = 0; i < 50; ++i)
        {
            std::optional<Vec2> const spot = PickClearSpot(center, 0.f, 30.f, 6.f, 1.f, tendrils, rng);
            CHECK(spot.has_value());
            if (!spot)
                continue;
            CHECK(ClearSpotOk(*spot, center, 0.f, 30.f, 6.f, 1.f, tendrils));
            for (Lane const& l : tendrils)
                CHECK(DungeonKit::SegmentDistance(l.from, l.to, *spot) >= Tune::kTendrilHalfYd + 6.f + 1.f - 1e-3f);
        }
        // Nowhere: a ring wholly outside the cavern.
        CHECK(!PickClearSpot(Vec2{ 0.f, 0.f }, 0.f, 10.f, 1.f, 0.f, tendrils, rng).has_value());
    }

    // ---- the clocks ------------------------------------------------------------------------------------------------

    void TestClocks()
    {
        CHECK(NextForm(Form::Satyr) == Form::Wolf);
        CHECK(NextForm(Form::Wolf) == Form::Tree);
        CHECK(NextForm(Form::Tree) == Form::Satyr);
        CHECK(NextForm(Form::Heir) == Form::Heir);
        CHECK(NextDue(20000, 20000, 20000) == 40000);
        CHECK(NextDue(20000, 20000, 50000) == 60000);      // RB-17: never due again at once
        CHECK(WaveCount(6, 0) == 6);
        CHECK(WaveCount(3, Tune::kMinionCeiling - 1) == 1);
        CHECK(WaveCount(3, Tune::kMinionCeiling) == 0);
        CHECK(PulsePct(Tier::Normal, 5) == 0.f);
        CHECK(PulsePct(Tier::Heroic, 4) == 12.f);
        CHECK(PulsePct(Tier::HardMode, 8) == 32.f);        // no cap: the count is the enrage
        CHECK(RootHealPerTick(220000, 1) == 4400);
        CHECK(RootHealPerTick(400000, 3) == 24000);
        CHECK(RootHealPerTick(400000, 0) == 0);
        CHECK(EnervateDrain(Tier::Normal, 10000) == 400);
        CHECK(EnervateDrain(Tier::Heroic, 10000) == 600);

        ThresholdLatch latch;
        latch.Arm({ 30.f, 65.f });
        CHECK(latch.Crossed(80.f).empty());
        std::vector<float> const both = latch.Crossed(20.f);
        CHECK(both.size() == 2 && both[0] == 65.f && both[1] == 30.f);   // highest first, once each
        CHECK(latch.Crossed(10.f).empty());
        CHECK(latch.Left() == 0);
    }

    // ---- source checks ---------------------------------------------------------------------------------------------

    void TestSources()
    {
        std::string const cpp = ReadFile(DireMaulSrc() / "boss_alzzin_rework.cpp");
        std::string const fight = ReadFile(DireMaulSrc() / "AlzzinFight.h");
        CHECK(!cpp.empty() && !fight.empty());

        // Rule 29: every boss struct calls NoAssist before UpdateVictim (dire_maul_test checks it too).
        std::size_t const update = cpp.find("void UpdateAI(uint32 diff) override");
        CHECK(update != std::string::npos);
        CHECK(cpp.find("DireMaulRework::NoAssist(me);", update) < cpp.find("UpdateVictim()", update));

        // RB-24 / s3.7: the tier read after BossAI's engage; the package made after the health and the encounter.
        std::size_t const engage = cpp.find("void JustEngagedWith(Unit* who) override");
        std::size_t const pull = cpp.find("IsHardModePull(instance, SECTION_EAST)", engage);
        std::size_t const health = cpp.find("SetCreatureHealth(me, Tune::kBossHealth(_tier))", engage);
        std::size_t const make = cpp.find("CreateAlzzinHardMode(*this)", engage);
        std::size_t const onEngage = cpp.find("_hm->OnEngage(*this)", engage);
        std::size_t const describe = cpp.find("Describe();", onEngage);
        std::size_t const yell = cpp.find("Talk(_hardMode ? kSayHardModePull : kSayAggro)", engage);
        std::size_t const line = cpp.find("OnBossPull(me, kKey, _hardMode)", engage);
        CHECK(cpp.find("BossAI::JustEngagedWith(who)", engage) < pull);
        CHECK(pull < health && health < make && make < onEngage && onEngage < describe && describe < yell
            && yell < line);
        CHECK(cpp.find("hardmode-missing") != std::string::npos);

        // OnEnd first in the cleanup, with the fight whole.
        std::size_t const cleanup = cpp.find("void Cleanup(bool won)");
        CHECK(cpp.find("_hm->OnEnd(*this, won)", cleanup) < cpp.find("summons.DespawnAll()", cleanup));

        // The registry functions and the hooks' header agree.
        for (char const* fn : { "DireMaulAlzzin::RegisterAlzzinHardMode(", "DireMaulAlzzin::CreateAlzzinHardMode(",
                 "DireMaulAlzzin::AlzzinHardModeRegistered(", "DireMaulAlzzin::FindAlzzinFight(",
                 "DireMaulAlzzin::AlzzinFloorBounds(" })
            CHECK(cpp.find(fn) != std::string::npos);
        CHECK(fight.find("class AlzzinHardMode") != std::string::npos);
        CHECK(cpp.find("kGuidBossBase + BOSS_ALZZIN") != std::string::npos);

        // R-1-E nit: a dead Node's corpse goes a few seconds after its death (manual despawn summons).
        CHECK(cpp.find("node->DespawnOrUnsummon(Ms(Tune::kNodeCorpseMs));") != std::string::npos);
        CHECK(Tune::kNodeCorpseMs >= 1000 && Tune::kNodeCorpseMs <= 10000);

        // R-1-E MINOR-8: the run ends after the last dash, not in the tick its charge starts.
        CHECK(cpp.find("if (_clockMs >= _run.dashUntil)     // the last dash plays out first") != std::string::npos);

        // AZ9: the East word 3 at the Breach (the stock wall opens itself); never the loot bit, credit or chests.
        CHECK(cpp.find("SetData(DATA_EAST_WING, kEastAlzzinHalf)") != std::string::npos);
        for (char const* never : { "SetHardModeLoot", "kEastAlzzinDead", "DoUpdateAchievementCriteria",
                 "UpdateEncounterState", "179559", "SummonGameObject(GO_HARD" })
            CHECK(cpp.find(never) == std::string::npos);

        // The orchestrator's note: no cooldown API (the upstream sync removes it).
        for (char const* api : { "HasSpellCooldown", "AddSpellCooldown", "RemoveSpellCooldown", "ModifySpellCooldown",
                 "GetSpellCooldownDelay", "_AddCreatureSpellCooldown", "RemoveAllSpellCooldown",
                 "ProhibitSpellSchool", "GetSpellCooldownMap" })
            CHECK(cpp.find(api) == std::string::npos);

        // The registrations and the test table.
        for (char const* reg : { "RegisterDungeonReworkCreatureAI(boss_alzzin_rework",
                 "RegisterDungeonReworkCreatureAI(npc_dm_felvine_node",
                 "RegisterDungeonReworkCreatureAI(npc_dm_alzzins_minion", "DireMaulTest::RegisterBoss(\"alzzin\"" })
            CHECK(cpp.find(reg) != std::string::npos);
        CHECK(cpp.find("void AddSC_boss_alzzin_rework()") != std::string::npos);

        // The file name is the one S0 listed (kBossFiles).
        bool listed = false;
        for (char const* file : DireMaulRework::kBossFiles)
            listed = listed || std::string(file) == "boss_alzzin_rework.cpp";
        CHECK(listed);
    }
}

int main()
{
    TestTier();
    TestNumbers();
    TestIds();
    TestCavern();
    TestVineLanes();
    TestVineLaneAim();
    TestForks();
    TestForksNeverStack();
    TestRootCap();
    TestSeedLanes();
    TestRunLanes();
    TestCuts();
    TestClearSpot();
    TestClocks();
    TestSources();
    return Report("dire_maul_alzzin_test");
}
