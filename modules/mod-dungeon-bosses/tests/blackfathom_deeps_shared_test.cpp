// Host tests for BlackfathomDeepsSharedLogic.h (WP-S0's shared patterns; handoff section 3.2, section 3.11): P2 the
// water box (InWater over a polygon and a circle, the surface margin and the floor slack), the dwell clock and its
// ledger (the grace across a bob to the surface), the dry spot picker (the band, the spacing, the tie, nothing fits)
// and the fling's flight time; P5 the age ladder (oldest first, ties by insertion, priorities with a floor). The
// engine half's source rules: the fling moves the pet with its owner, the ladder replaces its own rows only.
#include "../src/BlackfathomDeeps/BlackfathomDeepsSharedLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace BlackfathomDeepsShared;
namespace R = BlackfathomDeepsRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "BlackfathomDeeps";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    void TestWaterBox()
    {
        // The first pool as a box: surface -58.1, floor -67.
        WaterBox const pool = WaterBox::Polygon({ { -364.f, -40.f }, { -270.f, -40.f }, { -270.f, 77.f },
            { -364.f, 77.f } }, R::kFirstPoolSurfaceZ, R::kFirstPoolFloorZ);
        CHECK(InWater(pool, -328.f, 43.f, -60.f));
        CHECK(!InWater(pool, -328.f, 43.f, R::kBaronRockTopZ));            // on a rock
        CHECK(!InWater(pool, -328.f, 43.f, -58.3f));                        // at the surface: under by 0.2 only
        CHECK(InWater(pool, -328.f, 43.f, -58.7f));
        CHECK(InWater(pool, -328.f, 43.f, -68.f));                          // on the floor (slack 2)
        CHECK(!InWater(pool, -328.f, 43.f, -70.f));                         // under the floor: another layer
        CHECK(!InWater(pool, -400.f, 43.f, -60.f));                         // outside the footprint
        // The Forgotten Pool as a circle: surface -31.77 [GPS].
        WaterBox const deep = WaterBox::Circle(R::kSerrakisCentroid.XY(), 30.f, R::kForgottenPoolSurfaceZ, -58.6f,
            1.f);
        CHECK(InWater(deep, -768.9f, -171.3f, -45.f));
        CHECK(!InWater(deep, -768.9f, -171.3f, -32.f));                     // a swimmer at the surface
        CHECK(!InWater(deep, -730.f, -171.3f, -45.f));                      // 38.9 yd out
    }

    void TestDwell()
    {
        DwellClock clock(1000);
        CHECK(clock.Tick(true, 500) == 500);
        CHECK(clock.Tick(true, 500) == 1000);
        CHECK(clock.Tick(false, 600) == 1000);      // a bob to the surface: the run survives
        CHECK(clock.Tick(true, 500) == 1500);
        CHECK(clock.Tick(false, 600) == 1500);
        CHECK(clock.Tick(false, 600) == 0);         // out longer than the grace: restarted
        CHECK(clock.Tick(false, 600) == 0);

        DwellLedger ledger(1000);
        CHECK(ledger.Tick(1, false, 500) == 0 && ledger.Size() == 0);   // never in: no entry
        CHECK(ledger.Tick(1, true, 500) == 500);
        CHECK(ledger.Tick(2, true, 200) == 200 && ledger.Size() == 2);
        CHECK(ledger.DwellMs(1) == 500 && ledger.DwellMs(3) == 0);
        CHECK(ledger.Tick(1, false, 2000) == 0 && ledger.Size() == 1);  // out past the grace: dropped
        ledger.Reset(2);
        CHECK(ledger.Size() == 0);
    }

    void TestDrySpots()
    {
        std::vector<Point3> const spots{ { 0.f, 10.f, 0.f, 0.f }, { 0.f, 20.f, 0.f, 0.f }, { 0.f, -10.f, 0.f, 0.f },
            { 30.f, 0.f, 0.f, 0.f } };
        Point3 const from{ 0.f, 0.f, 0.f, 0.f };
        // The nearest inside the band; a tie goes to the lower index.
        std::optional<std::size_t> pick = PickDrySpotIndex(spots, from, 5.f, 25.f);
        CHECK(pick && *pick == 0);
        pick = PickDrySpotIndex(spots, from, 15.f, 25.f);
        CHECK(pick && *pick == 1);
        // A taken landing keeps its spacing: spot 0 is taken, spot 2 (20 yd from it) is next.
        std::vector<Point3> taken{ spots[0] };
        pick = PickDrySpotIndex(spots, from, 5.f, 25.f, taken, 8.f);
        CHECK(pick && *pick == 2);
        taken.push_back(spots[2]);
        pick = PickDrySpotIndex(spots, from, 5.f, 25.f, taken, 8.f);
        CHECK(pick && *pick == 1);
        taken.push_back(spots[1]);
        CHECK(!PickDrySpotIndex(spots, from, 5.f, 25.f, taken, 8.f));      // nothing fits: no throw
        CHECK(!PickDrySpot({}, from, 0.f, 100.f));
        std::optional<Point3> const far = PickDrySpot(spots, from, 26.f, 40.f);
        CHECK(far && far->x == 30.f);
        CHECK(FlingFlightMs(20.f, 20.f) == 1000 && FlingFlightMs(10.f, 0.f) == 1 && FlingFlightMs(0.f, 10.f) == 1);
    }

    void TestAgeLadder()
    {
        AgeLadder ladder;
        CHECK(ladder.Empty() && !ladder.Oldest());
        CHECK(ladder.Add(10, 3000));
        CHECK(ladder.Add(11, 1000));
        CHECK(ladder.Add(12, 1000));        // the same born time as 11: insertion order
        CHECK(!ladder.Add(11, 0));          // already on: its age is kept
        CHECK(ladder.Size() == 3);
        std::vector<std::uint64_t> const order = ladder.Order();
        CHECK(order.size() == 3 && order[0] == 11 && order[1] == 12 && order[2] == 10);
        CHECK(ladder.Oldest() && *ladder.Oldest() == 11);
        auto const prio = ladder.Priorities(3, 1, 2);
        CHECK(prio.size() == 3);
        CHECK(prio[0].first == 11 && prio[0].second == 3);
        CHECK(prio[1].first == 12 && prio[1].second == 2);
        CHECK(prio[2].first == 10 && prio[2].second == 2);      // the floor
        CHECK(ladder.Remove(11) && !ladder.Remove(11));
        CHECK(*ladder.Oldest() == 12);
        ladder.Clear();
        CHECK(ladder.Empty());
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "BlackfathomDeepsShared.cpp");
        CHECK(!text.empty());
        // The pet lands beside its owner.
        CHECK(text.find("Jump(player->GetPet(), px, py, spot.z, speedXY, speedZ);") != std::string::npos);
        // The ladder removes only the rows it wrote last time, then writes its own.
        CHECK(text.find("std::find(old.begin(), old.end(), e.guid) != old.end()") != std::string::npos);
        CHECK(text.find("BossMechanics::TargetEntry::ForUnit(guid, priority, who)") != std::string::npos);
        // The kit's CleanSpot and SummonSet, not a copy.
        std::string const header = ReadFile(SourceDir() / "BlackfathomDeepsShared.h");
        CHECK(header.find("using DungeonKit::SummonSet;") != std::string::npos);
        CHECK(header.find("class CleanSpot : public DungeonKit::CleanSpot") != std::string::npos);
    }
}

int main()
{
    TestWaterBox();
    TestDwell();
    TestDrySpots();
    TestAgeLadder();
    TestSource();
    return Report("blackfathom_deeps_shared_test");
}
