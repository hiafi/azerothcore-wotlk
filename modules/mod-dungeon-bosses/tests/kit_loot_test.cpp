// Host tests for the shared dungeon kit's distinct loot (T1 world bosses WP-KT-W, F4; handoff section 3.2.7, section
// 7 #5 A): DungeonKitLoot.h (DistinctItems, PickDistinct). AddDistinctLoot is engine code (syn.sh compiles it; the
// items on the corpse and the group's rolls are playtest items).
#include "DungeonKitLoot.h"
#include "DungeonKitRaidCount.h"
#include "check.h"
#include <algorithm>
#include <cstdint>
#include <map>
#include <random>
#include <vector>

using namespace DungeonKit;

namespace
{
    // Azuregos's list size (10 epics) and Kazzak's (11), as stand-in ids.
    std::vector<std::uint32_t> List(std::uint32_t n, std::uint32_t first = 1000)
    {
        std::vector<std::uint32_t> out;
        for (std::uint32_t i = 0; i < n; ++i)
            out.push_back(first + i);
        return out;
    }

    bool AllDistinct(std::vector<std::uint32_t> items)
    {
        std::sort(items.begin(), items.end());
        return std::adjacent_find(items.begin(), items.end()) == items.end();
    }

    bool AllIn(std::vector<std::uint32_t> const& items, std::vector<std::uint32_t> const& pool)
    {
        for (std::uint32_t i : items)
            if (std::find(pool.begin(), pool.end(), i) == pool.end())
                return false;
        return true;
    }

    void TestDistinctItems()
    {
        CHECK(DistinctItems({}).empty());
        CHECK((DistinctItems({ 5, 3, 5, 0, 3, 7 }) == std::vector<std::uint32_t>{ 5, 3, 7 }));
        CHECK(DistinctItems({ 0, 0 }).empty());
    }

    // The count from the raid count: max(1, floor(held / 5)), unclamped; picks are distinct and from the list.
    void TestCountsAndDistinct()
    {
        std::mt19937 gen(12345);
        auto rng = [&](std::size_t n) { return std::uniform_int_distribution<std::size_t>(0, n - 1)(gen); };
        std::vector<std::uint32_t> const azuregos = List(10);
        std::vector<std::uint32_t> const kazzak = List(11, 2000);
        for (std::uint32_t players = 1; players <= 45; ++players)
        {
            std::uint32_t const count = RaidCount::LootItems(players);
            for (int trial = 0; trial < 50; ++trial)
            {
                std::vector<std::uint32_t> const a = PickDistinct(azuregos, count, rng);
                CHECK(a.size() == std::min<std::uint32_t>(count, 10));
                CHECK(AllDistinct(a) && AllIn(a, azuregos));
                std::vector<std::uint32_t> const k = PickDistinct(kazzak, count, rng);
                CHECK(k.size() == std::min<std::uint32_t>(count, 11));
                CHECK(AllDistinct(k) && AllIn(k, kazzak));
            }
        }
        // 5 players: 1 item; 20: 4; 40: 8; 45: 9 (the loot is not clamped).
        CHECK(PickDistinct(azuregos, RaidCount::LootItems(5), rng).size() == 1);
        CHECK(PickDistinct(azuregos, RaidCount::LootItems(20), rng).size() == 4);
        CHECK(PickDistinct(azuregos, RaidCount::LootItems(40), rng).size() == 8);
        CHECK(PickDistinct(azuregos, RaidCount::LootItems(45), rng).size() == 9);
    }

    // Capped by the list: asking for more than it holds gives every item once; duplicates count once.
    void TestCappedByList()
    {
        std::mt19937 gen(7);
        auto rng = [&](std::size_t n) { return std::uniform_int_distribution<std::size_t>(0, n - 1)(gen); };
        std::vector<std::uint32_t> const small = List(3);
        std::vector<std::uint32_t> all = PickDistinct(small, 8, rng);
        CHECK(all.size() == 3 && AllDistinct(all));
        std::sort(all.begin(), all.end());
        CHECK(all == small);
        std::vector<std::uint32_t> const dup = PickDistinct({ 9, 9, 9, 4, 0 }, 5, rng);
        CHECK(dup.size() == 2 && AllDistinct(dup) && AllIn(dup, { 9, 4 }));
        CHECK(PickDistinct({}, 4, rng).empty());
        CHECK(PickDistinct(small, 0, rng).empty());
    }

    // Equal chance: over many draws of 4 from 10, every item is picked about 40% of the time, at every draw position;
    // a list with a repeated id gives the repeat no extra weight.
    void TestEqualChance()
    {
        std::mt19937 gen(2026);
        auto rng = [&](std::size_t n) { return std::uniform_int_distribution<std::size_t>(0, n - 1)(gen); };
        std::vector<std::uint32_t> const pool = List(10);
        int constexpr kTrials = 100000;
        std::map<std::uint32_t, int> seen;
        std::map<std::uint32_t, int> first;
        for (int t = 0; t < kTrials; ++t)
        {
            std::vector<std::uint32_t> const picks = PickDistinct(pool, 4, rng);
            for (std::uint32_t i : picks)
                ++seen[i];
            ++first[picks.front()];
        }
        CHECK(seen.size() == 10 && first.size() == 10);
        for (auto const& [item, n] : seen)
        {
            double const share = double(n) / kTrials;                   // expected 0.40
            CHECK(share > 0.39 && share < 0.41);
        }
        for (auto const& [item, n] : first)
        {
            double const share = double(n) / kTrials;                   // expected 0.10
            CHECK(share > 0.093 && share < 0.107);
        }

        std::map<std::uint32_t, int> weighted;
        for (int t = 0; t < kTrials; ++t)
            ++weighted[PickDistinct({ 1, 1, 1, 1, 2 }, 1, rng).front()];
        double const one = double(weighted[1]) / kTrials;              // expected 0.50, not 0.80
        CHECK(one > 0.49 && one < 0.51);
    }

    // A misbehaving rng (out of range) never reads past the list.
    void TestRngClamped()
    {
        auto wild = [](std::size_t) { return std::size_t(1000000); };
        std::vector<std::uint32_t> const picks = PickDistinct(List(5), 3, wild);
        CHECK(picks.size() == 3 && AllDistinct(picks) && AllIn(picks, List(5)));
        auto zero = [](std::size_t) { return std::size_t(0); };
        CHECK((PickDistinct(List(5), 2, zero) == std::vector<std::uint32_t>{ 1000, 1001 }));
    }
}

int main()
{
    TestDistinctItems();
    TestCountsAndDistinct();
    TestCappedByList();
    TestEqualChance();
    TestRngClamped();
    return Report("kit_loot_test");
}
