// Host tests for RazorfenDownsKitLogic.h (WP-S0, the shared helpers; handoff section 3.11 P6): the feast's food
// picker (nearest valid food, the reach limit, ties by rank then guid), the meal clock (approach, arrival, eating, the
// meal, the approach timeout), the stacks and their cap, the heal amount; and the engine halves' source rules (P3's
// carried circle, P8's pre-heal entry, F76's random player rule and room clean spot, the Climb re-export).
#include "../src/RazorfenDowns/RazorfenDownsKitLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace RazorfenDownsKit;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenDowns";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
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
        // The nearest valid one.
        std::vector<FoodView> foods{ Food(1, 10.f, 0.f), Food(2, 5.f, 0.f), Food(3, 2.f, 0.f, 0, false) };
        CHECK(PickFood(foods, from) == std::size_t(1));
        // The reach limit: nothing within 4 yd; 0 is no limit.
        CHECK(!PickFood(foods, from, 4.f));
        CHECK(PickFood(foods, from, 6.f) == std::size_t(1));
        CHECK(PickFood(foods, from, 0.f) == std::size_t(1));
        // A tie (within kFoodTieYd): the lower rank, then the lower guid, whatever the list order.
        std::vector<FoodView> tie{ Food(9, 5.f, 0.f, 2), Food(7, 0.f, 5.05f, 1), Food(4, -5.f, 0.f, 1) };
        CHECK(PickFood(tie, from) == std::size_t(2));
        tie[2].rank = 3;
        CHECK(PickFood(tie, from) == std::size_t(1));
        // Clearly nearer beats a better rank.
        std::vector<FoodView> nearer{ Food(1, 5.f, 0.f, 0), Food(2, 4.f, 0.f, 9) };
        CHECK(PickFood(nearer, from) == std::size_t(1));
        // All eaten: none.
        std::vector<FoodView> eaten{ Food(1, 1.f, 0.f, 0, false) };
        CHECK(!PickFood(eaten, from));
    }

    void TestFeastClock()
    {
        FeastClock clock;
        CHECK(clock.Phase() == FeastPhase::Idle && !clock.Active());
        CHECK(clock.Update(1000, 0.f) == FeastStep::None);      // idle: nothing happens
        FeastTuning t;
        t.mealMs = 3000;
        t.reachYd = 3.f;
        t.approachMs = 8000;
        clock.Begin(t);
        CHECK(clock.Active() && clock.Phase() == FeastPhase::Approach);
        CHECK(clock.Update(1000, 10.f) == FeastStep::None);
        CHECK(clock.Update(1000, 3.f) == FeastStep::Arrived);
        CHECK(clock.Phase() == FeastPhase::Eating && clock.PhaseMs() == 0);
        CHECK(clock.Update(2999, 3.f) == FeastStep::None);
        CHECK(clock.Update(1, 50.f) == FeastStep::Meal);         // the meal ends on time wherever the food went
        CHECK(clock.Phase() == FeastPhase::Done && !clock.Active());
        CHECK(clock.Update(5000, 0.f) == FeastStep::None);
        // The approach timeout; 0 is no limit.
        clock.Begin(t);
        CHECK(clock.Update(7999, 10.f) == FeastStep::None);
        CHECK(clock.Update(1, 10.f) == FeastStep::TimedOut && clock.Phase() == FeastPhase::Done);
        t.approachMs = 0;
        clock.Begin(t);
        CHECK(clock.Update(600000, 10.f) == FeastStep::None && clock.Active());
        clock.Stop();
        CHECK(clock.Phase() == FeastPhase::Idle && !clock.Active());
        CHECK(clock.Tuning().approachMs == 0);
    }

    void TestStacksAndHeal()
    {
        FeastStacks capped(3);
        CHECK(capped.Eat() == 1 && capped.Eat() == 2 && !capped.AtCap());
        CHECK(capped.Eat() == 3 && capped.AtCap());
        CHECK(capped.Eat() == 3 && capped.Stacks() == 3);
        capped.Reset();
        CHECK(capped.Stacks() == 0 && capped.Cap() == 3);
        FeastStacks open;           // heroic Devour: no cap
        for (int i = 0; i < 50; ++i)
            open.Eat();
        CHECK(open.Stacks() == 50 && !open.AtCap());
        open.SetCap(10);
        CHECK(open.AtCap());
        CHECK(HealAmount(100000, 5.f) == 5000 && HealAmount(100000, 0.f) == 0 && HealAmount(100000, -1.f) == 0);
        CHECK(HealAmount(124001, 2.5f) == 3100);
    }

    void TestEngineSources()
    {
        std::string const kit = ReadFile(SourceDir() / "RazorfenDownsKit.cpp");
        CHECK(!kit.empty());
        CHECK(Count(kit, "Mechanic::Circle(owner, BossMechanics::Anchor(carrier), spec.radiusYd,") == 1);
        CHECK(Count(kit, "d.healUntil.emplace_back(emoteAura, pct);") == 1);
        std::string const kitHeader = ReadFile(SourceDir() / "RazorfenDownsKit.h");
        CHECK(Count(kitHeader, "#include \"RazorfenDownsClimb.h\"") == 1);
        CHECK(Count(kitHeader, "#include \"RazorfenDownsKitLogic.h\"") == 1);
        std::string const shared = ReadFile(SourceDir() / "RazorfenDownsShared.cpp");
        CHECK(Count(shared, "rule.nonTank = false;") == 1);
        CHECK(Count(shared, "DungeonKit::CleanSpot(ArenaFor(slot), margin)") == 1);
    }
}

int main()
{
    TestPickFood();
    TestFeastClock();
    TestStacksAndHeal();
    TestEngineSources();
    return Report("razorfen_downs_shared_test");
}
