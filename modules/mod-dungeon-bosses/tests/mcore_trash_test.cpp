// Host tests for TrashLogic.h (WP KT-MC): the pack table, a pull's health, when a pack is over.
#include "../src/MoltenCore/MoltenCoreRework.h"
#include "../src/MoltenCore/TrashLogic.h"
#include "check.h"
#include <numeric>

using namespace MoltenCoreKit;

namespace
{
    std::uint64_t Sum(std::vector<std::uint32_t> const& v)
    {
        return std::accumulate(v.begin(), v.end(), std::uint64_t(0));
    }

    void TestTable()
    {
        TrashTable t;
        CHECK(t.Size() == 0 && t.PullOf(5) == 0 && t.GuidsOf(1).empty());
        std::vector<TrashRow> const bad = t.Set({ { 1, 100 }, { 1, 101 }, { 33, 102 }, { 0, 103 }, { 34, 104 },
            { 2, 100 }, { 2, 0 } });
        CHECK(bad.size() == 4);                         // pulls 0 and 34, a guid twice, no guid
        CHECK(t.Size() == 3);
        CHECK(t.PullOf(100) == 1 && t.PullOf(102) == 33 && t.PullOf(103) == 0);
        CHECK(t.GuidsOf(1) == (std::vector<std::uint32_t>{ 100, 101 }));
        CHECK(t.GuidsOf(0).empty());
        CHECK(t.Set({ { 4, 7 } }).empty());             // a second Set replaces the table
        CHECK(t.Size() == 1 && t.PullOf(100) == 0);
    }

    // The pull is worth the same whatever its size, and follows the count.
    void TestHealth()
    {
        CHECK(TrashPerPlayer(false) == 45000 && TrashPerPlayer(true) == 56250);
        CHECK(Sum(PackHealth(false, 20, 100, { 1.f })) == 900000);
        CHECK(Sum(PackHealth(false, 20, 100, { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f })) == 900000);
        CHECK(Sum(PackHealth(true, 20, 100, { 2.f, 1.f })) == 1125000);
        CHECK(Sum(PackHealth(false, 40, 100, { 2.f, 1.f })) == 1800000);
        CHECK(Sum(PackHealth(false, 3, 100, { 1.f })) == 450000);           // the raid count's floor of 10
        CHECK(Sum(PackHealth(false, 60, 100, { 1.f })) == 1800000);         // ... and its cap of 40
        CHECK(Sum(PackHealth(false, 20, 10, { 1.f, 1.f })) == 90000);       // `health 10`
        CHECK(PackHealth(false, 20, 0, { 1.f })[0] > 0);
    }

    void TestJudge()
    {
        PackMember const dead{ false, false };
        PackMember const idle{ true, false };
        PackMember const fights{ true, true };
        CHECK(JudgePack({ fights, dead }, true) == PackVerdict::Fighting);
        CHECK(JudgePack({ dead, dead }, true) == PackVerdict::Killed);
        CHECK(JudgePack({ dead, dead }, false) == PackVerdict::Killed);
        CHECK(JudgePack({ idle, dead }, true) == PackVerdict::Evade);
        CHECK(JudgePack({ idle, idle }, false) == PackVerdict::Fighting);   // the pull is a moment old
        CHECK(JudgePack({ idle, fights }, true) == PackVerdict::Fighting);
        CHECK(JudgePack({}, true) == PackVerdict::Killed);
    }
}

int main()
{
    TestTable();
    TestHealth();
    TestJudge();
    return Report("mcore_trash_test");
}
