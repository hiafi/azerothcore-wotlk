/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// Custom: Class Advancement UI H6 - pins the pure plan rules (TalentPlan.h): additions, single-rank removals (210B,
// 211A, 212A) and staged talent abilities (209A), judged on the whole plan before anything is applied.

#include "TalentPlan.h"
#include "gtest/gtest.h"
#include <map>
#include <optional>
#include <vector>

namespace
{
using namespace TalentPlan;

// Tree 1: row 0 A (5 ranks), B (3 ranks); row 1 C (3 ranks, needs B 3), D (1 rank); row 2 E (1 rank, needs D);
// row 3 F (a talent ability). Tree 2: row 0 G (5 ranks).
enum : uint32 { A = 1, B = 2, C = 3, D = 4, E = 5, F = 6, G = 7 };

std::optional<Talent> Lookup(uint32 id)
{
    static std::map<uint32, Talent> const talents =
    {
        { A, { A, 1, 0, 5, 0, 0, false } },
        { B, { B, 1, 0, 3, 0, 0, false } },
        { C, { C, 1, 1, 3, B, 3, false } },
        { D, { D, 1, 1, 1, 0, 0, false } },
        { E, { E, 1, 2, 1, D, 1, false } },
        { F, { F, 1, 3, 1, 0, 0, true } },
        { G, { G, 2, 0, 5, 0, 0, false } },
    };

    auto itr = talents.find(id);
    if (itr == talents.end())
        return std::nullopt;

    return itr->second;
}

State MakeState(std::map<uint32, uint32> ranks, uint32 freePoints, uint32 rowGate = 2, bool mayUnlearn = true)
{
    State state;
    state.ranks = std::move(ranks);
    state.freePoints = freePoints;
    state.rowGate = rowGate;
    state.mayUnlearn = mayUnlearn;
    return state;
}

Outcome Judge(State const& state, std::vector<Change> const& plan)
{
    return Evaluate(state, plan, &Lookup);
}

Change Add(uint32 talent, uint32 rank) { return { talent, rank, false }; }
Change Remove(uint32 talent, uint32 rank) { return { talent, rank, true }; }
}

TEST(TalentPlanTest, AdditionsTopDown)
{
    Outcome const outcome = Judge(MakeState({}, 10), { Add(A, 3), Add(D, 1), Add(E, 1) });
    EXPECT_EQ(outcome.code, Code::Ok);
    EXPECT_TRUE(outcome.adds);
    EXPECT_EQ(outcome.ranks, (std::map<uint32, uint32>{ { A, 3 }, { D, 1 }, { E, 1 } }));
}

TEST(TalentPlanTest, AdditionRowGateUsesRowsAbove)
{
    // Row 1 needs 2 points above it (Hero gate 2); D in row 1 does not count for itself.
    EXPECT_EQ(Judge(MakeState({}, 10), { Add(A, 1), Add(D, 1) }).code, Code::RowGate);
    // Stock gate 5.
    EXPECT_EQ(Judge(MakeState({}, 10, 5), { Add(A, 4), Add(D, 1) }).code, Code::RowGate);
    EXPECT_EQ(Judge(MakeState({}, 10, 5), { Add(A, 5), Add(D, 1) }).code, Code::Ok);
}

TEST(TalentPlanTest, NotEnoughPoints)
{
    Outcome const outcome = Judge(MakeState({ { A, 2 } }, 2), { Add(A, 5) });
    EXPECT_EQ(outcome.code, Code::NoPoints);
    EXPECT_EQ(outcome.talent, uint32(A));
}

TEST(TalentPlanTest, DependsOnAdded)
{
    EXPECT_EQ(Judge(MakeState({}, 10), { Add(B, 2), Add(C, 1) }).code, Code::DependsOn);
    EXPECT_EQ(Judge(MakeState({}, 10), { Add(B, 3), Add(C, 1) }).code, Code::Ok);
}

TEST(TalentPlanTest, NothingToDo)
{
    EXPECT_EQ(Judge(MakeState({ { A, 3 } }, 5), { Add(A, 2) }).code, Code::AlreadyKnown);
    EXPECT_EQ(Judge(MakeState({ { A, 3 } }, 5), { Remove(A, 3) }).code, Code::AlreadyKnown);
}

TEST(TalentPlanTest, RemovalOffClasslessRefused)
{
    Outcome const outcome = Judge(MakeState({ { A, 3 } }, 0, 5, false), { Remove(A, 2) });
    EXPECT_EQ(outcome.code, Code::UnlearnRealm);
    EXPECT_EQ(outcome.talent, uint32(A));
}

TEST(TalentPlanTest, RemovalStepsDownOneRank)
{
    Outcome const outcome = Judge(MakeState({ { A, 3 }, { G, 1 } }, 0), { Remove(A, 2), Remove(G, 0) });
    EXPECT_EQ(outcome.code, Code::Ok);
    EXPECT_FALSE(outcome.adds);
    EXPECT_EQ(outcome.ranks, (std::map<uint32, uint32>{ { A, 2 } }));
    EXPECT_EQ(outcome.removed, (std::vector<uint32>{ A, G }));
}

TEST(TalentPlanTest, RemovalBreakingAHigherRowRefused)
{
    // A 2 opens row 1 (Hero gate 2) for D; taking a point out of A leaves D without its gate.
    Outcome const outcome = Judge(MakeState({ { A, 2 }, { D, 1 } }, 0), { Remove(A, 1) });
    EXPECT_EQ(outcome.code, Code::UnlearnRowGate);
    EXPECT_EQ(outcome.talent, uint32(A));
    EXPECT_EQ(outcome.blocker, uint32(D));

    // A third point in row 0 makes the removal safe.
    EXPECT_EQ(Judge(MakeState({ { A, 3 }, { D, 1 } }, 0), { Remove(A, 2) }).code, Code::Ok);

    // Stock gate 5.
    EXPECT_EQ(Judge(MakeState({ { A, 5 }, { D, 1 } }, 0, 5), { Remove(A, 4) }).code, Code::UnlearnRowGate);
}

TEST(TalentPlanTest, RemovalWithAnAdditionInTheSameRowsAllowed)
{
    // A point moves from A to B in row 0: D keeps its two points above it.
    Outcome const outcome = Judge(MakeState({ { A, 2 }, { D, 1 } }, 0), { Remove(A, 1), Add(B, 1) });
    EXPECT_EQ(outcome.code, Code::Ok);
    EXPECT_EQ(outcome.ranks, (std::map<uint32, uint32>{ { A, 1 }, { B, 1 }, { D, 1 } }));
}

TEST(TalentPlanTest, RemovalOfAPrerequisiteRefused)
{
    Outcome const outcome = Judge(MakeState({ { A, 4 }, { D, 1 }, { E, 1 } }, 0), { Remove(D, 0) });
    EXPECT_EQ(outcome.code, Code::UnlearnDepends);
    EXPECT_EQ(outcome.talent, uint32(D));
    EXPECT_EQ(outcome.blocker, uint32(E));

    // Taking the dependent out in the same plan is fine.
    EXPECT_EQ(Judge(MakeState({ { A, 4 }, { D, 1 }, { E, 1 } }, 0), { Remove(E, 0), Remove(D, 0) }).code, Code::Ok);

    // B 3 -> 2 breaks C's DependsOnRank 3.
    EXPECT_EQ(Judge(MakeState({ { B, 3 }, { C, 1 } }, 0), { Remove(B, 2) }).code, Code::UnlearnDepends);
}

TEST(TalentPlanTest, RemovalUnderABoughtAbilityThresholdRefused)
{
    // F (row 3) needs 6 tree points (Hero gate 2); the tree has exactly 6.
    State state = MakeState({ { A, 5 }, { B, 1 } }, 0);
    state.ownedAbilities = { F };
    Outcome const outcome = Judge(state, { Remove(B, 0) });
    EXPECT_EQ(outcome.code, Code::UnlearnThreshold);
    EXPECT_EQ(outcome.talent, uint32(B));
    EXPECT_EQ(outcome.blocker, uint32(F));

    // A point in another tree is free to go.
    state.ranks[G] = 1;
    EXPECT_EQ(Judge(state, { Remove(G, 0) }).code, Code::Ok);
}

TEST(TalentPlanTest, StagedAbilityCountsStagedPoints)
{
    // 209A: the staged points of the plan count toward F's 6.
    State state = MakeState({ { A, 2 } }, 10);
    Outcome outcome = Judge(state, { Add(A, 5), Add(B, 1), Add(F, 1) });
    EXPECT_EQ(outcome.code, Code::Ok);
    EXPECT_EQ(outcome.stagedAbilities, (std::vector<uint32>{ F }));

    outcome = Judge(state, { Add(A, 5), Add(F, 1) });
    EXPECT_EQ(outcome.code, Code::AbilityThreshold);
    EXPECT_EQ(outcome.talent, uint32(F));

    // Only an ability: no talent change, still a plan.
    state.ranks = { { A, 5 }, { B, 1 } };
    EXPECT_EQ(Judge(state, { Add(F, 1) }).code, Code::Ok);

    // Owned already: nothing to do.
    state.ownedAbilities = { F };
    EXPECT_EQ(Judge(state, { Add(F, 1) }).code, Code::AlreadyKnown);
}

TEST(TalentPlanTest, AbilityEntryShapes)
{
    State state = MakeState({ { A, 5 }, { B, 1 } }, 0);
    state.ownedAbilities = { F };
    // A bought talent ability is unlearned over CABL, never through the plan.
    EXPECT_EQ(Judge(state, { Remove(F, 0) }).code, Code::Unknown);
    EXPECT_EQ(Judge(state, { Add(F, 2) }).code, Code::Unknown);
    EXPECT_EQ(Judge(state, { Add(99, 1) }).code, Code::Unknown);
}

TEST(TalentPlanTest, DependsOnABoughtOrStagedAbility)
{
    // A talent depending on a talent ability (the Mage case, 146A): the owned or staged purchase meets it.
    auto const lookup = [](uint32 id) -> std::optional<Talent>
    {
        if (id == 50)
            return Talent{ 50, 1, 0, 1, 0, 0, true };

        if (id == 51)
            return Talent{ 51, 1, 0, 1, 50, 1, false };

        return Lookup(id);
    };

    State state = MakeState({}, 5);
    std::vector<Change> plan = { Add(51, 1) };
    EXPECT_EQ(Evaluate(state, plan, lookup).code, Code::DependsOn);

    plan = { Add(50, 1), Add(51, 1) };
    EXPECT_EQ(Evaluate(state, plan, lookup).code, Code::Ok);

    state.ownedAbilities = { 50 };
    plan = { Add(51, 1) };
    EXPECT_EQ(Evaluate(state, plan, lookup).code, Code::Ok);
}

TEST(TalentPlanTest, BrokenStateBlocksOnlyARemoval)
{
    // D sits in row 1 with nothing above it (a data change). A plan with only additions elsewhere leaves D alone; a
    // removal anywhere relearns every kept talent, D would be lost, so the plan is refused as Stale naming D.
    State state = MakeState({ { D, 1 }, { G, 2 } }, 3);
    EXPECT_EQ(Judge(state, { Add(A, 1) }).code, Code::Ok);
    EXPECT_EQ(Judge(state, { Add(D, 1), Add(G, 3) }).code, Code::Ok);
    Outcome const outcome = Judge(state, { Remove(G, 1) });
    EXPECT_EQ(outcome.code, Code::Stale);
    EXPECT_EQ(outcome.talent, uint32(D));
}

TEST(TalentPlanTest, StaleDependsOnBlocksARemoval)
{
    // E needs D, which is gone (a data change): only a removal elsewhere refuses.
    State state = MakeState({ { A, 2 }, { E, 1 }, { G, 2 } }, 3);
    EXPECT_EQ(Judge(state, { Add(G, 3) }).code, Code::Ok);
    EXPECT_EQ(Judge(state, { Remove(G, 1) }).code, Code::Stale);
}

TEST(TalentPlanTest, StaleRankOrAbilityBlocksARemoval)
{
    // A rank above today's count, or a held rank on a talent that became a talent ability.
    EXPECT_EQ(Judge(MakeState({ { B, 4 }, { G, 2 } }, 3), { Remove(G, 1) }).code, Code::Stale);
    EXPECT_EQ(Judge(MakeState({ { A, 5 }, { D, 1 }, { F, 1 }, { G, 2 } }, 3), { Remove(G, 1) }).code, Code::Stale);
    EXPECT_EQ(Judge(MakeState({ { B, 4 }, { G, 2 } }, 3), { Add(G, 3) }).code, Code::Ok);
    // An unknown held talent (removed from the data) refuses a removal too.
    EXPECT_EQ(Judge(MakeState({ { 99, 1 }, { G, 2 } }, 3), { Remove(G, 1) }).code, Code::Stale);
}

TEST(TalentPlanTest, NetPointsOfAddAndRemove)
{
    // No free point: a removal pays for an addition in the same plan.
    State state = MakeState({ { A, 3 }, { G, 1 } }, 0);
    EXPECT_EQ(Judge(state, { Remove(G, 0), Add(A, 4) }).code, Code::Ok);
    EXPECT_EQ(Judge(state, { Add(A, 4) }).code, Code::NoPoints);
}
