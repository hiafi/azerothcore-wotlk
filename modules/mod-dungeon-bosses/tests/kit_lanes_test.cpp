// Host tests for the shared kit's lanes and walkers (Blackfathom Deeps KT-BFD, F62 and F80): DungeonKitLaneLogic.h
// (promoted from Razorfen Kraul with the same rules: RK's razorfen_kraul_kit_test still runs them through its names),
// the swim mode's band and run end (Thresher's Rush at depth, N43), Razorfen Kraul's names being the kit's own
// entities, and the engine file's pins (W25, W15, N43, no copy left in a dungeon folder).
#include "DungeonKitLaneLogic.h"
#include "RazorfenKraulKitLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

using namespace DungeonKit;

// Razorfen Kraul's names are the kit's entities (using-declarations), not copies.
static_assert(std::is_same_v<RazorfenKraulKit::LanePlan, DungeonKit::LanePlan>);
static_assert(std::is_same_v<RazorfenKraulKit::ChargeClock, DungeonKit::ChargeClock>);
static_assert(std::is_same_v<RazorfenKraulKit::WalkClock, DungeonKit::WalkClock>);
static_assert(std::is_same_v<RazorfenKraulKit::CleanFilter, DungeonKit::CleanFilter>);
static_assert(std::is_same_v<RazorfenKraulKit::Hazard, DungeonKit::CleanHazard>);
static_assert(std::is_same_v<RazorfenKraulKit::GuidSetCore, DungeonKit::GuidSetCore>);

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src";
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    void TestSwimBand()
    {
        // Thresher's Rush: 6 yd tall on a flat floor 20 yd under the surface: drawn at floor + 3, ZTolerance 3
        SwimBand const flat = SwimLaneBand(-52.f, -52.f, 6.f);
        CHECK(Near(flat.z, -49.f) && Near(flat.tolerance, 3.f));
        // a sloping floor (the Forgotten Pool: 6 to 15 yd deep): the band spans the lower floor to the higher + 6
        SwimBand const slope = SwimLaneBand(-46.8f, -38.6f, 6.f);
        CHECK(Near(slope.z - slope.tolerance, -46.8f) && Near(slope.z + slope.tolerance, -38.6f + 6.f));
        SwimBand const down = SwimLaneBand(-38.6f, -46.8f, 6.f);
        CHECK(Near(down.z, slope.z) && Near(down.tolerance, slope.tolerance));
        // a player standing on either floor is inside; one swimming 10 yd over the higher floor is not
        CHECK(std::fabs(-46.8f - slope.z) <= slope.tolerance + 1e-3f);
        CHECK(std::fabs(-38.6f - slope.z) <= slope.tolerance + 1e-3f);
        CHECK(std::fabs(-28.6f - slope.z) > slope.tolerance);
        // the swimmer's z never enters: the band is the floor's (N43)
        SwimBand const zero = SwimLaneBand(-50.f, -50.f, 0.f);
        CHECK(Near(zero.z, -50.f) && Near(zero.tolerance, 0.f));
        CHECK(Near(SwimLaneBand(-50.f, -50.f, -3.f).tolerance, 0.f));

        // the run ends 3 yd over the floor at the lane's end; no floor found: the swimmer's own z
        CHECK(Near(SwimRunZ(-35.f, -52.f, 3.f), -49.f));
        CHECK(Near(SwimRunZ(-35.f, std::nullopt, 3.f), -35.f));
        CHECK(Near(SwimRunZ(-35.f, -52.f, -1.f), -52.f));
        CHECK(kSwimFloorSearchYd >= 27.f);       // the deepest point of the Forgotten Pool (NM 5.7)
    }

    void TestPromotedRules()
    {
        // The rules came over as they were (the full set runs in razorfen_kraul_kit_test): a spot check.
        LanePlan const open = LanePlanFrom({ 0.f, 0.f }, { 10.f, 0.f }, 5.f, 0.f, nullptr, 0.f, -1.f);
        CHECK(open.valid && open.reaches && Near(open.length, 15.f));
        CHECK(!open.swim && !open.hasFloors && !open.hasEndZ);      // the new fields default off
        CHECK(Near(LaneZTolerance(70.f, 76.f), 9.f) && Near(LaneZTolerance(70.f, 70.f), 6.f));
        CHECK(LaneRunMs(24.f, 24.f) == 1000);
        CHECK(Near(WalkRate(3.5f, -50, true), 0.25f) && Near(WalkRate(3.5f, -50, false), 0.5f));
        CleanFilter filter;
        filter.AddCircle({ 0.f, 0.f }, 2.f, 7);
        CHECK(!filter.Clean({ 4.9f, 0.f }, 0.f) && filter.Clean({ 5.1f, 0.f }, 0.f));
        CHECK(CleanRingCandidates({ 0.f, 0.f }, 5.f, 4, 0.f).size() == 4);
        CHECK(CleanSpiralCandidates({ 0.f, 0.f }, 4.f, 2.f, 6, 0.f).size() == 13);
        GuidSetCore set;
        CHECK(set.Add(5) && !set.Add(5) && !set.Add(0));
        CHECK(set.TakeAll().size() == 1 && set.Empty());
    }

    void TestEngineSource()
    {
        std::string const lanes = ReadFile(SourceDir() / "Kit" / "DungeonKitLanes.cpp");
        CHECK(!lanes.empty());
        CHECK(Count(lanes, "AddUnitState(UNIT_STATE_IGNORE_PATHFINDING);") == 3);   // W25: the charge, the walks
        CHECK(Count(lanes, "ClearUnitState(UNIT_STATE_IGNORE_PATHFINDING);") == 2);
        CHECK(Count(lanes, "_core.TakeAll();") == 1);                               // W15
        CHECK(Count(lanes, "LaneEndZPick(moverZ, LaneExpectedEndZ(") == 1);         // RK R-1-A m2
        // F62, N43: the swim lane's band is the floor's, set in place of the slope band
        CHECK(Count(lanes, "SwimLaneBand(plan.startFloorZ, plan.endFloorZ, spec.swim->heightYd)") == 1);
        CHECK(Count(lanes, "strike.zTolerance = band.tolerance;") == 1);
        CHECK(Count(lanes, "plan.endZ = SwimRunZ(moverZ, endFloor, spec.swim->runHeightYd);") == 1);
        std::size_t const swim = lanes.find("if (spec.swim && plan.swim)");
        std::size_t const slope =
            lanes.find("strike.zTolerance = std::max(strike.zTolerance, LaneZTolerance(_z, _endZ));");
        CHECK(swim != std::string::npos && slope != std::string::npos && swim < slope);

        // F80: no dungeon folder keeps its own copy (Razorfen Kraul's names are using-declarations).
        for (char const* dir : { "RazorfenKraul", "BlackfathomDeeps" })
        {
            if (!std::filesystem::is_directory(SourceDir() / dir))
                continue;
            for (auto const& entry : std::filesystem::directory_iterator(SourceDir() / dir))
            {
                std::string const text = ReadFile(entry.path());
                for (char const* def : { "class LaneCharge\n", "class Walker\n", "class SummonSet\n",
                    "class ChargeClock\n", "class WalkClock\n", "class GuidSetCore\n", "class CleanFilter\n" })
                    CHECK(Count(text, def) == 0);
            }
        }
        std::string const rfk = ReadFile(SourceDir() / "RazorfenKraul" / "RazorfenKraulKit.h");
        for (char const* use : { "using DungeonKit::LaneCharge;", "using DungeonKit::Walker;",
            "using DungeonKit::SummonSet;", "class CleanSpot : public DungeonKit::CleanSpot" })
            CHECK(Count(rfk, use) == 1);
    }
}

int main()
{
    TestSwimBand();
    TestPromotedRules();
    TestEngineSource();
    return Report("kit_lanes_test");
}
