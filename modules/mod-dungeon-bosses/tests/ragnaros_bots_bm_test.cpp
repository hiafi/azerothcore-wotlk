// The way out of Ragnaros's burning floor for the melee bots, on mod-boss-mechanics' own solver (MechanicSolver.h).
// Near and middle burn together: 7 s to leave both. As two shapes the solver has no way: it offers exits of each shape
// by itself (31 yd, which is inside the second), and its last look, round the edges of every circle there is, ends
// after the 240 nearest points, all of them on the lava the drill lays as circles. As one shape (FlameShapes) the exit
// lies past 48 yd. The scene as the bot view builds it in the drill: RagnarosFloor.h's lava as lasting circles.
// In his own room no lava is a shape (the mesh ends there), so there that last look finds the edge for two as well.
// Needs BM_SRC (tests/run.sh).
#include "../src/MoltenCore/RagnarosFloor.h"
#include "MechanicSolver.h"
#include "check.h"
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

using namespace BossMechanics;
using Geo::Vec3;
using McRagnaros::Band;
using McRagnaros::Vec2;
using Ms = std::chrono::milliseconds;
namespace Floor = McRagnaros::Floor;

namespace
{
    constexpr float kMargin = 0.75f;            // BossMechanics.Bots.SafetyMarginYd
    Ms const kNow{ 100000 };

    // The sim's ground is flat and whole: only the shapes are in the way.
    struct FlatOracle : Solver::PathOracle
    {
        bool Find(Vec3 const& from, Vec3 const& to, std::vector<Vec3>& out) override
        {
            out = { from, to };
            return true;
        }
    };

    void Add(Solver::Input& in, std::uint32_t id, Shape const& shape, Vec2 at, Solver::Timing const& timing)
    {
        Solver::Hazard h;
        h.id = id;
        h.shape = shape;
        h.poses.push_back({ at.x, at.y, 0.f, 0.f });
        h.marginYd = kMargin;
        h.timing = timing;
        in.hazards.push_back(h);
    }

    Solver::Plan Solve(Vec2 bot, std::vector<Band> const& fire, std::uint32_t leftMs, bool lava = true)
    {
        Solver::Input in;
        in.bot = { bot.x, bot.y, 0.f };
        in.now = kNow;
        in.role = { true, { 0.f, 0.f, 0.f }, 0.f, Floor::kMeleeMostYd };
        std::uint32_t id = 1;
        for (Band const& b : fire)
            Add(in, id++, b.inner > 0.f ? Shape::Donut(b.inner, b.outer) : Shape::Circle(b.outer), {},
                Solver::MakeInstant(kNow + Ms(leftMs), Ms(500)));
        Solver::Timing const lasting = Solver::MakeInterval(kNow - Ms(1000), Solver::kForever);
        if (lava)
        {
            for (Floor::Pool const& p : Floor::kPools)
                Add(in, 10, Shape::Circle(p.r), { p.x, p.y }, lasting);
            Add(in, 11, Shape::Donut(Floor::kOutYd, 95.f), {}, lasting);
        }
        FlatOracle oracle;
        return Solver::Solve(in, oracle);
    }

    bool Out(Solver::Plan const& plan, float pastYd)
    {
        return std::hypot(plan.target.x, plan.target.y) > pastYd;
    }

    std::vector<Band> Apart(std::uint32_t mask)
    {
        std::vector<Band> out;
        for (std::size_t i = 0; i < McRagnaros::kBands.size(); ++i)
            if (mask & (1u << i))
                out.push_back(McRagnaros::kBands[i]);
        return out;
    }

    void TestNearAndMiddle()
    {
        std::uint32_t const mask = McRagnaros::kBandNear | McRagnaros::kBandMiddle;
        std::uint32_t const warn = McRagnaros::FlamesWarnMs(mask);
        std::vector<Vec2> mouth;
        for (int i = 0; i < 8; ++i)
            if (auto const at = Floor::MeleePlace(mouth, {}))
                mouth.push_back(*at);
        CHECK(mouth.size() == 8);
        // As it is marked, and two seconds late.
        for (std::uint32_t const left : { warn, warn - 2000 })
            for (Vec2 const at : mouth)
            {
                Solver::Plan const two = Solve(at, Apart(mask), left);
                CHECK(two.outcome == Solver::Outcome::Fallback && !Out(two, 48.f));
                CHECK(two.stats.kept == 0 && two.stats.pocketCandidates == Solver::Detail::kMaxPocketCandidates);
                Solver::Plan const one = Solve(at, McRagnaros::FlameShapes(mask), left);
                CHECK(one.outcome == Solver::Outcome::Move && Out(one, 48.f));
                CHECK(Floor::Dry({ one.target.x, one.target.y }) && one.arriveAt < kNow + Ms(left));
                // It is the drill's lava that takes it from two: with none laid, as in his own room, both find one.
                for (std::vector<Band> const& fire : { Apart(mask), McRagnaros::FlameShapes(mask) })
                {
                    Solver::Plan const bare = Solve(at, fire, left, false);
                    CHECK(bare.outcome == Solver::Outcome::Move && Out(bare, 48.f));
                }
            }
        // From Majordomo's pool dry ground past the fire is 84 yd away: no clean way in 7 s for either. One shape
        // names a spot past the fire all the same, two name none.
        std::vector<Vec2> pool = Floor::Stand(std::vector<Floor::Job>(6, Floor::Job::Melee), true);
        pool.push_back(Floor::kPool);
        for (Vec2 const at : pool)
        {
            CHECK(!Floor::WayTo(at, float(warn) / 1000.f * 7.f, [](Vec2 to)
                { return std::hypot(to.x, to.y) > 48.f && Floor::Dry(to); }));
            Solver::Plan const two = Solve(at, Apart(mask), warn);
            CHECK(two.outcome == Solver::Outcome::Fallback && !Out(two, 48.f));
            Solver::Plan const one = Solve(at, McRagnaros::FlameShapes(mask), warn);
            CHECK(one.outcome == Solver::Outcome::Fallback && Out(one, 48.f));
        }
    }

    // One shape takes no way out from anybody: wherever the raid stands and whatever burns.
    void TestNobodyLoses()
    {
        using Floor::Job;
        std::vector<Job> raid(20, Job::Ranged);
        for (std::size_t i = 0; i < 12; ++i)
            raid[i] = i < 8 ? Job::Melee : Job::Healer;
        std::uint32_t twoFind = 0;
        std::uint32_t oneFinds = 0;
        for (std::uint32_t mask = 1; mask < McRagnaros::kBandAll; ++mask)
            for (Vec2 const at : Floor::Stand(raid, false))
            {
                std::uint32_t const left = McRagnaros::FlamesWarnMs(mask);
                bool const two = Solve(at, Apart(mask), left).outcome <= Solver::Outcome::Move;
                bool const one = Solve(at, McRagnaros::FlameShapes(mask), left).outcome <= Solver::Outcome::Move;
                CHECK(one || !two);
                twoFind += two;
                oneFinds += one;
            }
        std::printf("a way out: two shapes %u, one shape %u, of %zu\n", twoFind, oneFinds,
            raid.size() * (McRagnaros::kBandAll - 1));
    }
}

int main()
{
    TestNearAndMiddle();
    TestNobodyLoses();
    return Report("ragnaros_bots_bm_test");
}
