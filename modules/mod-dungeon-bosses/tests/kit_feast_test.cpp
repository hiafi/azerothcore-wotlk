// Host tests for the shared kit's feast (Maraudon KT-MAR, HANDOFF section 7 #9 A: promoted from Razorfen Downs P6,
// behavior unchanged): DungeonKitFeastLogic.h (the food pick, the meal clock, the stacks, the heal) under its kit
// names, the RFD re-export (the same types, not copies), Maraudon's two uses (Noxxion's Reabsorb: the Spawn comes;
// Meshlok's Harvest: he walks, a pod within 12 yd eaten at once), and pins on the engine and RFD's files.
#include "DungeonKitFeastLogic.h"
#include "RazorfenDownsKitLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

using namespace DungeonKit;

namespace
{
    std::filesystem::path SrcDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src";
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

    FoodView Food(std::uint64_t guid, float x, float y, std::uint32_t rank = 0, bool valid = true)
    {
        FoodView f;
        f.guid = guid;
        f.at = Vec2{ x, y };
        f.rank = rank;
        f.valid = valid;
        return f;
    }

    void TestPickFood()
    {
        Vec2 const from{ 0.f, 0.f };
        CHECK(!PickFood({}, from));
        std::vector<FoodView> foods{ Food(1, 10.f, 0.f), Food(2, 5.f, 0.f), Food(3, 2.f, 0.f, 0, false) };
        CHECK(PickFood(foods, from) == std::size_t(1));
        CHECK(!PickFood(foods, from, 4.f));
        CHECK(PickFood(foods, from, 6.f) == std::size_t(1));
        // Ties within kFoodTieYd: the lower rank, then the lower guid.
        std::vector<FoodView> tie{ Food(9, 5.f, 0.f, 2), Food(7, 0.f, 5.05f, 1), Food(4, -5.f, 0.f, 1) };
        CHECK(PickFood(tie, from) == std::size_t(2));
        CHECK(kFoodTieYd > 0.f && kFoodTieYd < 0.5f);
    }

    void TestClockAndStacks()
    {
        FeastClock clock;
        FeastTuning t;
        t.mealMs = 2000;
        t.reachYd = 3.f;
        t.approachMs = 6000;
        clock.Begin(t);
        CHECK(clock.Update(500, 8.f) == FeastStep::None);
        CHECK(clock.Update(500, 2.9f) == FeastStep::Arrived && clock.Phase() == FeastPhase::Eating);
        CHECK(clock.Update(1999, 2.9f) == FeastStep::None);
        CHECK(clock.Update(1, 2.9f) == FeastStep::Meal && !clock.Active());
        clock.Begin(t);
        CHECK(clock.Update(6000, 10.f) == FeastStep::TimedOut);
        FeastStacks open;                       // Noxxion's Engorged: no cap
        for (int i = 0; i < 30; ++i)
            open.Eat();
        CHECK(open.Stacks() == 30 && !open.AtCap());
        FeastStacks capped(5);
        for (int i = 0; i < 7; ++i)
            capped.Eat();
        CHECK(capped.Stacks() == 5 && capped.AtCap());
        CHECK(HealAmount(200000, 4.f) == 8000 && HealAmount(200000, 5.f) == 10000 && HealAmount(1000, 0.f) == 0);
    }

    // Meshlok's Harvest (D4 digest): he walks to the nearest ripe pod; the WP eats a pod within 12 yd at once
    // (PickFood with maxYd 12 first, then the nearest anywhere). Unripe pods are not valid.
    void TestHarvestRecipe()
    {
        Vec2 const meshlok{ 0.f, 0.f };
        std::vector<FoodView> pods{ Food(11, 20.f, 0.f), Food(12, 0.f, 13.f), Food(13, 4.f, 3.f, 0, false) };
        CHECK(!PickFood(pods, meshlok, 12.f));          // none ripe within 12 yd
        CHECK(PickFood(pods, meshlok) == std::size_t(1)); // the nearest ripe one (13 yd)
        pods[2].valid = true;                           // the 5 yd pod ripens
        CHECK(PickFood(pods, meshlok, 12.f) == std::size_t(2));
    }

    // The re-export: RFD's names are the kit's types (one implementation, no copy).
    void TestReExport()
    {
        CHECK((std::is_same_v<RazorfenDownsKit::FoodView, DungeonKit::FoodView>));
        CHECK((std::is_same_v<RazorfenDownsKit::FeastClock, DungeonKit::FeastClock>));
        CHECK((std::is_same_v<RazorfenDownsKit::FeastTuning, DungeonKit::FeastTuning>));
        CHECK((std::is_same_v<RazorfenDownsKit::FeastStacks, DungeonKit::FeastStacks>));
        CHECK((std::is_same_v<RazorfenDownsKit::FeastStep, DungeonKit::FeastStep>));
        CHECK((std::is_same_v<RazorfenDownsKit::FeastPhase, DungeonKit::FeastPhase>));
        CHECK(&RazorfenDownsKit::kFoodTieYd == &DungeonKit::kFoodTieYd);
    }

    void TestSources()
    {
        std::string const h = ReadFile(SrcDir() / "Kit" / "DungeonKitFeast.h");
        std::string const cpp = ReadFile(SrcDir() / "Kit" / "DungeonKitFeast.cpp");
        CHECK(!h.empty() && !cpp.empty());
        CHECK(Has(h, "uint32 constexpr kFeastPointId = 47201;"));
        CHECK(Has(h, "std::string logDungeon = \"kit\";"));
        // the same engine steps as RFD's (walk or pull, stop on arrival, heal, one triggered stack below the cap)
        CHECK(Has(cpp, "boss->GetMotionMaster()->MovePoint(kFeastPointId, food->GetPosition());"));
        CHECK(Has(cpp, "food->GetMotionMaster()->MovePoint(kFeastPointId, boss->GetPosition());"));
        CHECK(Has(cpp, "if (grew && _spec.stackSpell)"));
        CHECK(Has(cpp, "boss->CastSpell(boss, _spec.stackSpell, true);"));
        CHECK(Has(cpp, "LogMechanic(_spec.logDungeon.c_str(), _spec.logPrefix.c_str(), \"feast-meal\","));
        // not in DungeonKit.h (opt-in)
        CHECK(!Has(ReadFile(SrcDir() / "Kit" / "DungeonKit.h"), "DungeonKitFeast.h"));
        // RFD re-exports and keeps its log line; no second copy of the engine there
        std::string const rfdH = ReadFile(SrcDir() / "RazorfenDowns" / "RazorfenDownsKit.h");
        std::string const rfdCpp = ReadFile(SrcDir() / "RazorfenDowns" / "RazorfenDownsKit.cpp");
        std::string const rfdLogic = ReadFile(SrcDir() / "RazorfenDowns" / "RazorfenDownsKitLogic.h");
        CHECK(Has(rfdH, "#include \"DungeonKitFeast.h\""));
        CHECK(Has(rfdH, "using DungeonKit::Feast;") && Has(rfdH, "using DungeonKit::FeastHow;"));
        CHECK(Has(rfdH, "struct FeastSpec : DungeonKit::FeastSpec"));
        CHECK(Has(rfdH, "logDungeon = RazorfenDownsRework::kLogDungeon;"));
        CHECK(!Has(rfdCpp, "Feast::Begin") && !Has(rfdCpp, "Feast::Update"));
        CHECK(Has(rfdLogic, "#include \"DungeonKitFeastLogic.h\"") && !Has(rfdLogic, "class FeastClock"));
    }
}

int main()
{
    TestPickFood();
    TestClockAndStacks();
    TestHarvestRecipe();
    TestReExport();
    TestSources();
    return Report("kit_feast_test");
}
