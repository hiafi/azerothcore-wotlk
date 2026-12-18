// Host tests for LandslideLogic.h and boss_landslide_rework.cpp (D7, Landslide; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the health
// against the HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the
// registration). D7's own: the lane frame against the user's `.gps` corners and his spawn, every boulder path inside
// its lane, the timing chain (cast + run + knockdown before Trample), the registry lane's life against each run, the
// open patterns, the debris closes and their split, the cells table, Knock Away's slides, the Debris split and caps,
// Compacted, the Trample choice, Knock Away's throw, G1's tags, and the engine's wiring (the three scripts, the
// charge's MovementInform and Stop, the texts).
#include "../src/Maraudon/LandslideLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace Landslide;
namespace R = MaraudonRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Maraudon";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Has(std::string const& text, std::string const& what)
    {
        return text.find(what) != std::string::npos;
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 222690 && kSpellSlice.last == 222759);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1320 && kTagBlock.last == 1339);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302076 && kCreatureSlice.last == 302083);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_LANDSLIDE && kSlot == 4);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 12203);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior48) * double(R::HealthModifier::kLandslide) - 1e-6);
        CHECK(built >= double(R::Health::kLandslide.normal));
        CHECK(built <= double(R::Health::kLandslide.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kLandslide.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kLandslide.heroic);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
        CHECK(Tune::kShardHealth.normal == 1000 && Tune::kShardHealth.heroic == 3000);
    }

    void TestIds()
    {
        CHECK(SPELL_AVALANCHE_BAR == 222690 && SPELL_BREAK == 222704);
        CHECK(kSpellsUsed == 15);
        CHECK(NPC_THERADRIM_SHARDLING == 302076 && NPC_AVALANCHE_BOULDER == 302077 && NPC_LANE_DUST == 302078);
        // G1's numbers (G1-TAGS-READY.txt, BM MechanicDrill.h kMaraTagLs*).
        CHECK(TAG_LANE == 1320 && TAG_CROSS == 1321 && TAG_SHARD == 1322 && TAG_TRAMPLE == 1323);
        CHECK(TAG_TRAMPLE_IN == 1324 && TAG_TREMOR == 1325);
    }

    // The frame against the user's `.gps` readings (GM-TASKS part b) and his spawn.
    void TestFrame()
    {
        CHECK(Near(Frame::kLaneWidthYd, 14.f) && Near(Frame::kRowWidthYd, 14.2f));
        CHECK(Near(Frame::kLengthNs, 71.f) && Near(Frame::kWidthWe, 70.f));
        float const gps[][2] = { { 362.28f, -177.37f }, { 363.04f, -207.56f }, { 306.55f, -173.14f },
            { 310.85f, -220.08f }, { 354.86f, -172.50f }, { 356.43f, -212.03f } };
        for (auto const& p : gps)
        {
            CHECK(IndexOf(Axis::Ns, p[0], p[1]) >= 0);
            CHECK(IndexOf(Axis::We, p[0], p[1]) >= 0);
        }
        // His spawn: lane 2 (index 1), row 2 (index 1).
        CHECK(IndexOf(Axis::Ns, R::kLandslideSpawn.x, R::kLandslideSpawn.y) == 1);
        CHECK(IndexOf(Axis::We, R::kLandslideSpawn.x, R::kLandslideSpawn.y) == 1);
        // The frame stays inside his arena (the leash and the floor filter).
        R::Arena const room = R::LandslideArena();
        CHECK(room.Contains(R::Vec2{ Frame::kNorthX - 0.5f, Frame::kWestY - 0.5f }, Frame::kFloorZ));
        CHECK(room.Contains(R::Vec2{ Frame::kSouthX + 0.5f, Frame::kEastY + 0.5f }, Frame::kFloorZ));
        CHECK(IndexOf(Axis::Ns, 372.f, -180.f) == -1 && IndexOf(Axis::Ns, 330.f, -235.f) == -1);
        CHECK(Near(Frame::kAngle, 3.14159265f, 1e-5f));
    }

    // Every path's points sit in its own lane (or row), the head at the north (west) end, rolling one way.
    void TestPaths()
    {
        for (std::uint32_t i = 0; i < Frame::kLanes; ++i)
        {
            for (Axis axis : { Axis::Ns, Axis::We })
            {
                Path const& path = PathOf(axis, i);
                CHECK(path.size() >= 2);
                CHECK(!path.front().bound);
                for (PathPoint const& p : path)
                    CHECK(IndexOf(axis, p.x, p.y) == int(i));
                if (axis == Axis::Ns)
                    CHECK(path.front().x > path.back().x + 20.f);
                else
                    CHECK(path.front().y > path.back().y + 20.f);
            }
        }
        // The bounds over the rock are rows 4 and 5 only (lanes 2 and 3 stop at the bay and the rock, #19 A).
        std::uint32_t bounds = 0;
        for (std::uint32_t i = 0; i < Frame::kLanes; ++i)
            for (Axis axis : { Axis::Ns, Axis::We })
                for (PathPoint const& p : PathOf(axis, i))
                    bounds += p.bound ? 1 : 0;
        CHECK(bounds == 2);
        CHECK(RowPath(3)[3].bound && RowPath(4)[1].bound);
    }

    // Chain to 100% (spec Checks): the cast, the longest run and its knockdown end before Trample's bar starts; the
    // registry lane outlives every run (with the leg slack), so a lane never finishes before its boulder breaks.
    void TestTiming()
    {
        for (std::uint32_t i = 0; i < Frame::kLanes; ++i)
        {
            for (Axis axis : { Axis::Ns, Axis::We })
            {
                std::uint32_t const run = RunMs(PathOf(axis, i));
                CHECK(run > 1000);
                CHECK(Tune::kAvalancheCastMs + run + Tune::kKnockdownMs <= Tune::kTrampleAfterMs);
                CHECK(LaneLifeMs(axis) >= run + Tune::kLegSlackMs);
            }
        }
        CHECK(Tune::kTrampleAfterMs + Tune::kTrampleCastMs < Tune::kAvalancheEveryMs);
        CHECK(Tune::kAvalancheFirstMs == 8000 && Tune::kAvalancheEveryMs == 15000);
        CHECK(Tune::kBoulderPct.normal + Tune::kTremorPct.normal + Tune::kTramplePct.normal < 100.f);
        CHECK(Tune::kRegistrySpeed < Tune::kBoulderSpeed);
    }

    void TestPatterns()
    {
        for (auto const& pair : OpenPatterns())
        {
            CHECK(pair.first < Frame::kLanes && pair.second < Frame::kLanes && pair.first != pair.second);
            CHECK(NextOneOver({ pair.first, pair.second }));
        }
        CHECK(OpenPatterns()[0].first == 0 && OpenPatterns()[0].second == 3);     // the design's 1+4
        CHECK(OpenPatterns()[1].first == 1 && OpenPatterns()[1].second == 3);     // 2+4
        CHECK(OpenPatterns()[2].first == 1 && OpenPatterns()[2].second == 4);     // 2+5
        CHECK(!NextOneOver({ 0, 4 }));
    }

    void TestAxes()
    {
        CHECK(AxesOf(1, false).ns && !AxesOf(1, false).we && AxesOf(5, false).ns && !AxesOf(5, false).we);
        CHECK(AxesOf(1, true).ns && !AxesOf(1, true).we);
        CHECK(!AxesOf(2, true).ns && AxesOf(2, true).we);
        CHECK(AxesOf(3, true).Double() && AxesOf(8, true).Double());
    }

    void TestDebris()
    {
        CHECK(DebrisCloses(0, false) == 0 && DebrisCloses(2, false) == 0 && DebrisCloses(3, false) == 1);
        CHECK(DebrisCloses(12, false) == 1);
        CHECK(DebrisCloses(1, true) == 0 && DebrisCloses(2, true) == 1 && DebrisCloses(6, true) == 3);
        CHECK(DebrisCloses(11, true) == 5);
        // Normal: four lanes at most (one open left of the pair).
        auto n = SplitCloses(1, { true, false }, 2, 0, false);
        CHECK(n.first == 1 && n.second == 0);
        n = SplitCloses(5, { true, false }, 2, 0, false);
        CHECK(n.first == 1);
        // Heroic single slide: four alive close both open lanes (no open lane).
        auto h = SplitCloses(DebrisCloses(4, true), { true, false }, 2, 0, true);
        CHECK(h.first == 2 && h.second == 0);
        h = SplitCloses(DebrisCloses(4, true), { false, true }, 0, 2, true);
        CHECK(h.first == 0 && h.second == 2);
        // Heroic double: north to south first, then west to east.
        h = SplitCloses(1, { true, true }, 2, 2, true);
        CHECK(h.first == 1 && h.second == 0);
        h = SplitCloses(3, { true, true }, 2, 2, true);
        CHECK(h.first == 2 && h.second == 1);
        h = SplitCloses(9, { true, true }, 2, 2, true);
        CHECK(h.first == 2 && h.second == 2);
        // The cells table (spec Heroic No Holes).
        CHECK(CellsLeft(0) == 4 && CellsLeft(1) == 4);
        CHECK(CellsLeft(2) == 2 && CellsLeft(3) == 2);
        CHECK(CellsLeft(4) == 1 && CellsLeft(5) == 1);
        CHECK(CellsLeft(6) == 0 && CellsLeft(12) == 0);
    }

    void TestShards()
    {
        CHECK(ShardsFor(0, 3, false) == 2 && ShardsFor(2, 4, false) == 2);
        for (std::uint32_t boulders = 3; boulders <= 10; ++boulders)
        {
            std::uint32_t sum = 0;
            for (std::uint32_t i = 0; i < boulders; ++i)
                sum += ShardsFor(i, boulders, true);
            CHECK(sum == 6);
        }
        CHECK(ShardsFor(0, 6, true) == 1 && ShardsFor(0, 3, true) == 2);
        CHECK(ShardsFor(0, 0, true) == 0);
        CHECK(ShardsAllowed(2, 10, false) == 2 && ShardsAllowed(2, 11, false) == 1 && ShardsAllowed(2, 12, false) == 0);
        CHECK(ShardsAllowed(2, 13, false) == 0);
        CHECK(ShardsAllowed(2, 12, true) == 2 && ShardsAllowed(2, 29, true) == 1 && ShardsAllowed(2, 30, true) == 0);
        // Compacted: x2 a ride, held at the ceiling.
        CHECK(CompactedMultiplier(0) == 1 && CompactedMultiplier(1) == 2 && CompactedMultiplier(3) == 8);
        CHECK(CompactedMultiplier(5) == 32 && CompactedMultiplier(9) == 32);
        CHECK(Near(SwingPct(false, 0), 1.5f) && Near(SwingPct(true, 0), 3.f) && Near(SwingPct(true, 2), 12.f));
        CHECK(Tune::kShardSwingMs == 2000);
        // Spec lazy play: 12 Shardlings at 1.5% per 2 s is 9% a second.
        CHECK(Near(float(Tune::kShardCapNormal) * Tune::kShardSwingPct.normal / 2.f, 9.f));
    }

    void TestKnockAndTrample()
    {
        CHECK(!KnockThisSlide(1, false) && KnockThisSlide(2, false) && !KnockThisSlide(3, false));
        CHECK(KnockThisSlide(4, false) && KnockThisSlide(1, true) && KnockThisSlide(3, true));
        // The throw: misc value / 10 across, base points / 10 up; on flat floor the flight lands about 25 yd away.
        float const across = float(Tune::kKnockMiscValue) / 10.f;
        float const up = float(Tune::kKnockBasePoints) / 10.f;
        float const flight = 2.f * up / 19.29f;
        CHECK(across * flight > 24.f && across * flight < 26.f);
        CHECK(TrampleFor(15.f) == TrampleKind::InPlace && TrampleFor(15.1f) == TrampleKind::Line);
        CHECK(TrampleFor(0.f) == TrampleKind::InPlace);
        CHECK(Tune::kTramplePct.normal == 35.f && Tune::kTramplePct.heroic == 70.f);
        CHECK(Tune::kKnockPct.normal == 15.f && Tune::kKnockPct.heroic == 30.f);
        CHECK(Tune::kTrampleRayYd >= std::hypot(Frame::kLengthNs, Frame::kWidthWe));
    }

    void TestDust()
    {
        Path const& lane = LanePath(3);
        std::vector<PathPoint> const spots = DustSpots(lane);
        CHECK(spots.size() == 1 + std::size_t(PathLength(lane) / Tune::kDustSpacingYd));
        CHECK(Near(spots.front().x, lane.front().x) && Near(spots.front().y, lane.front().y));
        // A full slide of dust (five lanes, heroic double: ten) stays under the ceiling's reach for one axis.
        std::size_t one = 0;
        for (std::uint32_t i = 0; i < Frame::kLanes; ++i)
            one += DustSpots(LanePath(i)).size();
        CHECK(one <= Tune::kDustCeiling);
    }

    void TestBeat()
    {
        CHECK(NextBeat(8000, 8000, 15000) == 23000);
        CHECK(NextBeat(8000, 20000, 15000) == 27500);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_landslide_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_landslide_rework : public"));
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_landslide_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "MaraudonTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "BossAI(creature, SLOT_LANDSLIDE), _arena(ArenaFor(SLOT_LANDSLIDE), LeashOptions(kKey))"));
        CHECK(Has(text, "options.bossStateId = SLOT_LANDSLIDE;"));
        // R-1-B n2: Knock Away only once the Avalanche bar started (a refused bar knocks nobody).
        {
            std::size_t const start = text.find("bool StartAvalanche(char const* why)");
            std::size_t const bar = text.find("_bars.Start(me, me, kAvalancheBar)", start);
            std::size_t const knock = text.find("KnockAway(\"slide\");", start);
            CHECK(start != std::string::npos && bar != std::string::npos && knock != std::string::npos);
            CHECK(bar < knock);
        }
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_landslide_rework()"));

        // D7: the adds' scripts, the charge's wiring (RB-115: IGNORE_PATHFINDING cleared on every exit), the bars.
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_theradrim_shardling, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_avalanche_boulder, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "_charge.MovementInform(type, id);"));
        std::size_t const cleanup = text.find("void Cleanup()");
        CHECK(cleanup != std::string::npos && text.find("_charge.Stop(me);", cleanup) != std::string::npos);
        CHECK(Has(text, "if (auto r = _bars.Check(me))"));
        CHECK(Has(text, ".Projectile(Tune::kRegistrySpeed)"));
        CHECK(Has(text, ".ProjectileUnit(unit)"));
        CHECK(Has(text, ".Rider(SPELL_KNOCKDOWN)"));
        for (char const* group : { "EMOTE_AVALANCHE = 0", "EMOTE_DEBRIS = 1", "EMOTE_TRAMPLE = 2",
            "EMOTE_EVERY_WALL = 3" })
            CHECK(Has(text, group));
        // Every add's UpdateAI calls NoAssist (rule 29).
        for (char const* add : { "struct npc_avalanche_boulder", "struct npc_theradrim_shardling" })
        {
            std::size_t const at = text.find(add);
            std::size_t const upd = text.find("void UpdateAI(", at);
            CHECK(at != std::string::npos && text.find("MaraudonRework::NoAssist(me);", upd) < text.find("};", upd));
        }
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestIds();
    TestFrame();
    TestPaths();
    TestTiming();
    TestPatterns();
    TestAxes();
    TestDebris();
    TestShards();
    TestKnockAndTrample();
    TestDust();
    TestBeat();
    TestSource();
    return Report("mara_landslide_test");
}
