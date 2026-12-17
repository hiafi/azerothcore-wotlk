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

#ifndef AZEROTHCORE_TALENT_PLAN_H
#define AZEROTHCORE_TALENT_PLAN_H

// Custom: Class Advancement UI H6 (.agents/plans/classless-ui/classless-ui.H6-POLISH.md, rulings 209A, 210B, 211A,
// 212A). The pure rules of a talent window plan: additions, single-rank removals and staged talent abilities, judged
// on the whole plan before anything is applied. They take plain values, so they are unit tested without a Player
// (src/test/server/game/Entities/TalentPlanTest.cpp). The Player side is
// src/server/scripts/Custom/custom_talent_ui.cpp.
//
// The row gate is judged on the final ranks: a talent in row r needs r * gate points in the rows above it in its tree.
// That is the state every stock learn order leaves (the first point at or below a row is learned while only the rows
// above hold points), so a plan with no removals is judged as Player::LearnTalent would judge it learned top-down.

#include "Define.h"
#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <vector>

namespace TalentPlan
{
    // The CTAL LR codes these rules pick (custom_talent_ui.cpp owns the full list).
    enum class Code : uint8
    {
        Ok                  = 0,
        NoPoints            = 1,
        RowGate             = 3,
        DependsOn           = 4,
        Unknown             = 5,
        AlreadyKnown        = 8,    // nothing to do
        UnlearnRealm        = 10,   // 210B: a removal off the Classless realm, or by a headless session
        UnlearnRowGate      = 11,   // 211A: a higher row of that tree would lose its row gate
        UnlearnDepends      = 12,   // 211A: another held talent depends on it
        UnlearnThreshold    = 13,   // 211A: a bought talent ability would lose its tree threshold
        AbilityThreshold    = 14,   // 209A: a staged talent ability whose tree, plan included, is below its threshold
        Stale               = 17,   // a plan with a removal relearns every kept talent; this one no longer fits today's
                                    // data (row, prerequisite, rank, now a talent ability): reset the build instead
    };

    struct Talent
    {
        uint32 id = 0;
        uint32 tab = 0;
        uint32 row = 0;
        uint32 maxRank = 0;
        uint32 dependsOn = 0;       // Talent.dbc DependsOn, 0 = none
        uint32 dependsOnRank = 0;   // the rank (1-based) DependsOn needs
        bool ability = false;       // a human Hero's talent ability: bought with ability points, never a talent rank
    };

    // One plan entry. An addition raises the talent to `rank` (an entry at or below the held rank does nothing, as
    // before H6); a removal lowers it to `rank` (0 = unlearned); a talent ability entry (rank 1) stages its purchase.
    struct Change
    {
        uint32 talent = 0;
        uint32 rank = 0;
        bool removal = false;
    };

    struct State
    {
        std::map<uint32, uint32> ranks;     // talent -> rank (1-based) the active group holds
        std::set<uint32> ownedAbilities;    // talents whose bought ability the active group owns
        uint32 freePoints = 0;
        uint32 rowGate = 5;
        bool mayUnlearn = false;            // 210B: the Classless realm, a player with a client
    };

    struct Outcome
    {
        Code code = Code::Ok;
        uint32 talent = 0;                  // the entry refused
        uint32 blocker = 0;                 // what refused it: the talent losing its gate or prerequisite, the ability
        std::map<uint32, uint32> ranks;     // the ranks once the plan is applied (talents at 0 left out)
        std::vector<uint32> stagedAbilities; // talents whose ability the plan buys, in plan order
        std::vector<uint32> removed;        // talents the plan lowers, in plan order
        bool adds = false;                  // some talent goes up
    };

    namespace Detail
    {
        inline uint32 RankOf(std::map<uint32, uint32> const& ranks, uint32 talent)
        {
            auto itr = ranks.find(talent);
            return itr != ranks.end() ? itr->second : 0;
        }

        inline uint32 Total(std::map<uint32, uint32> const& ranks)
        {
            uint32 total = 0;
            for (auto const& [talent, rank] : ranks)
                total += rank;

            return total;
        }
    }

    // `lookup(id)` returns std::optional<Talent> (nullopt for an unknown talent). Every talent the state holds is
    // looked up too, for the row gates of a tree.
    template <typename Lookup>
    Outcome Evaluate(State const& state, std::span<Change const> plan, Lookup&& lookup)
    {
        Outcome outcome;
        outcome.ranks = state.ranks;

        std::map<uint32, std::optional<Talent>> cache;
        auto const info = [&](uint32 id) -> Talent const*
        {
            auto [itr, inserted] = cache.try_emplace(id);
            if (inserted)
                itr->second = lookup(id);

            return itr->second ? &*itr->second : nullptr;
        };

        auto const refuse = [&outcome](Code code, uint32 talent, uint32 blocker = 0)
        {
            outcome.code = code;
            outcome.talent = talent;
            outcome.blocker = blocker;
            return outcome;
        };

        // The entries, in the order sent.
        for (Change const& change : plan)
        {
            Talent const* talent = info(change.talent);
            if (!talent)
                return refuse(Code::Unknown, change.talent);

            if (talent->ability)
            {
                // A bought talent ability is unlearned on its own (CABL), never through the plan.
                if (change.removal || change.rank != 1)
                    return refuse(Code::Unknown, change.talent);

                if (!state.ownedAbilities.contains(change.talent) &&
                    std::find(outcome.stagedAbilities.begin(), outcome.stagedAbilities.end(), change.talent) ==
                        outcome.stagedAbilities.end())
                    outcome.stagedAbilities.push_back(change.talent);

                continue;
            }

            uint32 const current = Detail::RankOf(outcome.ranks, change.talent);
            if (change.removal)
            {
                if (!state.mayUnlearn)
                    return refuse(Code::UnlearnRealm, change.talent);

                if (change.rank >= current)
                    continue;

                if (change.rank)
                    outcome.ranks[change.talent] = change.rank;
                else
                    outcome.ranks.erase(change.talent);

                if (std::find(outcome.removed.begin(), outcome.removed.end(), change.talent) == outcome.removed.end())
                    outcome.removed.push_back(change.talent);

                continue;
            }

            if (change.rank < 1 || change.rank > talent->maxRank)
                return refuse(Code::Unknown, change.talent);

            if (change.rank > current)
                outcome.ranks[change.talent] = change.rank;
        }

        // What actually changed against the state (an entry undone by a later one is no change).
        std::vector<uint32> raised;
        for (auto const& [talent, rank] : outcome.ranks)
            if (rank > Detail::RankOf(state.ranks, talent))
                raised.push_back(talent);

        std::erase_if(outcome.removed, [&](uint32 talent)
        {
            return Detail::RankOf(outcome.ranks, talent) >= Detail::RankOf(state.ranks, talent);
        });
        outcome.adds = !raised.empty();

        if (!outcome.adds && outcome.removed.empty() && outcome.stagedAbilities.empty())
            return refuse(Code::AlreadyKnown, plan.empty() ? 0 : plan.back().talent);

        uint32 const before = Detail::Total(state.ranks);
        uint32 const after = Detail::Total(outcome.ranks);
        if (after > before && after - before > state.freePoints)
            return refuse(Code::NoPoints, raised.empty() ? 0 : raised.front());

        // Points of a tree in the rows above `row` (all rows for row = ~0u).
        auto const pointsAbove = [&](std::map<uint32, uint32> const& ranks, uint32 tab, uint32 row)
        {
            uint32 points = 0;
            for (auto const& [id, rank] : ranks)
                if (Talent const* talent = info(id); talent && talent->tab == tab && talent->row < row)
                    points += rank;

            return points;
        };

        // The first talent the plan lowers in `tab` above `row` (the one the client is told about).
        auto const removedIn = [&](uint32 tab, uint32 row)
        {
            for (uint32 id : outcome.removed)
                if (Talent const* talent = info(id); talent && talent->tab == tab && talent->row < row)
                    return id;

            return outcome.removed.empty() ? 0u : outcome.removed.front();
        };

        auto const isRaised = [&raised](uint32 id)
        {
            return std::find(raised.begin(), raised.end(), id) != raised.end();
        };

        auto const abilityHeld = [&](uint32 id, bool withStaged)
        {
            return state.ownedAbilities.contains(id) || (withStaged &&
                std::find(outcome.stagedAbilities.begin(), outcome.stagedAbilities.end(), id) !=
                    outcome.stagedAbilities.end());
        };

        // A removal is applied as a reset and a relearn of every kept talent (custom_talent_ui.cpp), so then every
        // kept talent must pass today's rules, not only the raised ones: a talent a data change broke would be lost.
        bool const relearn = !outcome.removed.empty();

        // Each held talent keeps its row gate and its prerequisite. A rule the state already broke (a data change)
        // refuses only a talent the plan raises, or (with a removal) the whole plan as Stale.
        for (auto const& [id, rank] : outcome.ranks)
        {
            Talent const* talent = info(id);
            if (!talent)
                return refuse(relearn ? Code::Stale : Code::Unknown, id);

            if (relearn && (talent->ability || rank > talent->maxRank))
                return refuse(Code::Stale, id);

            uint32 const gate = talent->row * state.rowGate;
            if (pointsAbove(outcome.ranks, talent->tab, talent->row) < gate)
            {
                if (isRaised(id))
                    return refuse(Code::RowGate, id);

                if (pointsAbove(state.ranks, talent->tab, talent->row) >= gate)
                    return refuse(Code::UnlearnRowGate, removedIn(talent->tab, talent->row), id);

                if (relearn)
                    return refuse(Code::Stale, id);
            }

            if (!talent->dependsOn)
                continue;

            auto const met = [&](std::map<uint32, uint32> const& ranks, bool withStaged)
            {
                return Detail::RankOf(ranks, talent->dependsOn) >= talent->dependsOnRank ||
                    abilityHeld(talent->dependsOn, withStaged);
            };

            if (!met(outcome.ranks, true))
            {
                if (isRaised(id))
                    return refuse(Code::DependsOn, id);

                if (met(state.ranks, false))
                    return refuse(Code::UnlearnDepends, talent->dependsOn, id);

                if (relearn)
                    return refuse(Code::Stale, id);
            }
        }

        // Talent abilities need their tree's row * gate points (H3 120: tree points, every row).
        std::vector<uint32> abilities(state.ownedAbilities.begin(), state.ownedAbilities.end());
        abilities.insert(abilities.end(), outcome.stagedAbilities.begin(), outcome.stagedAbilities.end());
        for (uint32 id : abilities)
        {
            Talent const* talent = info(id);
            if (!talent)
                continue;

            uint32 const threshold = talent->row * state.rowGate;
            if (pointsAbove(outcome.ranks, talent->tab, ~0u) >= threshold)
                continue;

            if (!state.ownedAbilities.contains(id))
                return refuse(Code::AbilityThreshold, id);

            if (pointsAbove(state.ranks, talent->tab, ~0u) >= threshold)
                return refuse(Code::UnlearnThreshold, removedIn(talent->tab, ~0u), id);
        }

        return outcome;
    }
}

#endif
