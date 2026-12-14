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

// Custom: Classless Hero HC8 - fork file, not upstream. The pure decision 60 chain walk, kept apart from HeroItems.cpp
// (which needs the quest and spell stores) so a unit test can link it alone.

#include "HeroItems.h"
#include <unordered_map>
#include <unordered_set>

namespace Hero
{
    std::vector<uint32> FindClassSpellChains(std::span<ClassQuestLink const> links)
    {
        std::unordered_map<uint32, ClassQuestLink const*> byId;
        std::unordered_multimap<uint32, ClassQuestLink const*> byPrev;
        std::unordered_set<uint32> held;
        for (ClassQuestLink const& link : links)
        {
            byId[link.questId] = &link;
            if (link.prevQuestId)
                byPrev.emplace(link.prevQuestId, &link);

            if (link.teachesSpell)
                held.insert(link.questId);
        }

        auto heldAndShared = [&](uint32 questId, uint32 requiredClasses)
        {
            auto itr = byId.find(questId);
            return itr != byId.end() && held.count(questId) && (itr->second->requiredClasses & requiredClasses);
        };

        bool changed = true;
        while (changed)
        {
            changed = false;
            for (ClassQuestLink const& link : links)
            {
                if (held.count(link.questId))
                    continue;

                bool leadsToHeld = heldAndShared(link.nextQuestId, link.requiredClasses)
                    || heldAndShared(link.nextInChain, link.requiredClasses);

                auto [first, last] = byPrev.equal_range(link.questId);
                for (auto itr = first; itr != last && !leadsToHeld; ++itr)
                    leadsToHeld = heldAndShared(itr->second->questId, link.requiredClasses);

                if (leadsToHeld)
                {
                    held.insert(link.questId);
                    changed = true;
                }
            }
        }

        std::vector<uint32> result(held.begin(), held.end());
        std::sort(result.begin(), result.end());
        return result;
    }
}
