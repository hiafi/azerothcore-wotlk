// Host tests for the shared kit's kill order book (Maraudon KT-MAR, HANDOFF section 3.4 and P3; FF F23, F31):
// DungeonKitKillOrderLogic.h (the rank band, ties, the count gate, the cap, the change test), the recipes of its
// users (Noxxion's Spawns nearest him, Razorlash heroic's nearest Hedgeroot while more than 4 hedges live), a sequence
// over a fight's re-ranks (B12), and pins on the engine half (only its own guids, only on a change).
#include "DungeonKitKillOrderLogic.h"
#include "check.h"
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace DungeonKit;

namespace
{
    std::filesystem::path KitDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Kit";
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

    KillOrderUnit U(std::uint64_t guid, float score, bool valid = true)
    {
        KillOrderUnit u;
        u.guid = guid;
        u.score = score;
        u.valid = valid;
        return u;
    }

    void TestBand()
    {
        KillOrderRule rule;                     // top 5, floor 1
        std::vector<KillOrderRank> r = RankKillOrder({ U(3, 9.f), U(1, 2.f), U(2, 5.f) }, rule);
        CHECK(r.size() == 3);
        CHECK(r[0].guid == 1 && r[0].priority == 5);
        CHECK(r[1].guid == 2 && r[1].priority == 4);
        CHECK(r[2].guid == 3 && r[2].priority == 3);
        // past the band every unit shares the floor (still above the boss at 0)
        std::vector<KillOrderUnit> many;
        for (std::uint64_t g = 1; g <= 8; ++g)
            many.push_back(U(g, float(g)));
        r = RankKillOrder(many, rule);
        CHECK(r.size() == 8 && r[4].priority == 1 && r[5].priority == 1 && r[7].priority == 1);
        for (KillOrderRank const& k : r)
            CHECK(k.priority >= 1);
        // a top under the floor is lifted to it
        rule.top = 0;
        rule.floor = 2;
        r = RankKillOrder({ U(1, 1.f), U(2, 2.f) }, rule);
        CHECK(r.size() == 2 && r[0].priority == 2 && r[1].priority == 2);
        // negative band: below the boss (a unit listed only to be ignored for him)
        rule.top = -1;
        rule.floor = -3;
        r = RankKillOrder({ U(1, 1.f), U(2, 2.f), U(3, 3.f), U(4, 4.f) }, rule);
        CHECK(r[0].priority == -1 && r[2].priority == -3 && r[3].priority == -3);
    }

    void TestTiesAndInvalid()
    {
        KillOrderRule rule;
        std::vector<KillOrderRank> r = RankKillOrder({ U(9, 4.f), U(4, 4.f), U(6, 1.f, false), U(0, 0.f) }, rule);
        CHECK(r.size() == 2);                   // the invalid one and guid 0 are never listed
        CHECK(r[0].guid == 4 && r[1].guid == 9);   // a tie: the lower guid first
        CHECK(ValidKillOrderUnits({ U(1, 1.f), U(2, 1.f, false), U(0, 1.f) }) == 1);
        CHECK(RankKillOrder({}, rule).empty());
    }

    // Razorlash heroic (F31): cut the nearest Hedgeroot while MORE than 4 hedges live; only the nearest listed.
    void TestGateAndCap()
    {
        KillOrderRule rule;
        rule.gateAbove = 4;
        rule.maxListed = 1;
        std::vector<KillOrderUnit> roots{ U(1, 12.f), U(2, 4.f), U(3, 30.f), U(4, 8.f) };
        CHECK(RankKillOrder(roots, rule).empty());                          // 4 hedges: the gate is shut
        roots.push_back(U(5, 20.f));
        std::vector<KillOrderRank> r = RankKillOrder(roots, rule);
        CHECK(r.size() == 1 && r[0].guid == 2 && r[0].priority == 5);       // 5 hedges: the nearest root only
        // the gate reads the count given (the living hedges), not the roots listed
        CHECK(RankKillOrder(roots, rule, 4u).empty());
        CHECK(RankKillOrder({ U(7, 1.f) }, rule, 6u).size() == 1);
        CHECK(KillOrderGateOpen(rule, 5) && !KillOrderGateOpen(rule, 4));
        KillOrderRule always;
        CHECK(KillOrderGateOpen(always, 0));
        rule.maxListed = 3;
        CHECK(RankKillOrder(roots, rule).size() == 3);
    }

    // B12: a fight's re-ranks. Noxxion's Spawns crawl at him (scores fall); the order follows the nearest, a dead
    // Spawn drops out, and an unchanged order is not re-published (SameKillOrder).
    void TestSequence()
    {
        KillOrderRule rule;
        std::vector<KillOrderUnit> spawns{ U(10, 20.f), U(11, 18.f), U(12, 22.f), U(13, 19.f), U(14, 21.f) };
        std::vector<KillOrderRank> last = RankKillOrder(spawns, rule);
        CHECK(last.front().guid == 11);
        std::uint32_t publishes = 1;
        for (int tick = 1; tick <= 12; ++tick)
        {
            for (KillOrderUnit& s : spawns)
                s.score = std::max(0.f, s.score - (s.guid == 12 ? 3.5f : 2.f));   // Spawn 12 ramps faster
            if (tick == 6)
                spawns[1].valid = false;        // Spawn 11 dies
            std::vector<KillOrderRank> now = RankKillOrder(spawns, rule);
            if (!SameKillOrder(now, last))
                ++publishes;
            last = now;
            for (KillOrderRank const& k : now)
                CHECK(k.guid != 11 || tick < 6);
            for (std::size_t i = 1; i < now.size(); ++i)
                CHECK(now[i - 1].priority >= now[i].priority);
        }
        CHECK(publishes < 13);                  // not every tick
        CHECK(last.size() == 4);
    }

    void TestEngineSource()
    {
        std::string const h = ReadFile(KitDir() / "DungeonKitKillOrder.h");
        std::string const cpp = ReadFile(KitDir() / "DungeonKitKillOrder.cpp");
        CHECK(!h.empty() && !cpp.empty());
        CHECK(Has(cpp, "TargetEntry::ForUnit(r.guid, r.priority, who)"));
        CHECK(Has(cpp, "Mechanic::EditDescriptor(owner,"));
        // only the book's own guids come out of the descriptor
        CHECK(Has(cpp, "return e.guid && !e.entry && std::find(old.begin(), old.end(), e.guid) != old.end();"));
        // published only on a change (or forced)
        CHECK(Has(cpp, "if (!force && SameKillOrder(ranks, _listed))"));
        // Clear takes its entries out
        CHECK(Has(cpp, "Write(owner, {});"));
        CHECK(!Has(ReadFile(KitDir() / "DungeonKit.h"), "DungeonKitKillOrder.h"));
    }
}

int main()
{
    TestBand();
    TestTiesAndInvalid();
    TestGateAndCap();
    TestSequence();
    TestEngineSource();
    return Report("kit_kill_order_test");
}
