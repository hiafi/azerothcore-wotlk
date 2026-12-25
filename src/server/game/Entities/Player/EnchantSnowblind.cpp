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

// Custom: classless enchants W1, Snowblind: the hook functions called from other files (EnchantSnowblind.h).

#include "EnchantSnowblind.h"
#include <algorithm>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace
{
    std::mutex LostPrismsLock;
    // By caster; one entry per enemy whose death took a prism, so an AoE kill keeps them all.
    std::unordered_map<uint64, std::vector<MysticEnchants::Snowblind::LostPrism>> LostPrisms;
}

namespace MysticEnchants::Snowblind
{
    void RememberLostPrism(uint64 caster, uint64 victim, uint32 nowMs)
    {
        std::lock_guard<std::mutex> lock(LostPrismsLock);
        std::vector<LostPrism>& lost = LostPrisms[caster];
        // Only the current tick's losses can still match: older ones go, so the list stays small.
        std::erase_if(lost, [victim, nowMs](LostPrism const& prism)
        {
            return prism.lostAtMs != nowMs || prism.victim == victim;
        });
        lost.push_back({ victim, nowMs });
    }

    bool FindLostPrism(uint64 caster, uint64 victim, uint32 nowMs, bool take)
    {
        std::lock_guard<std::mutex> lock(LostPrismsLock);
        auto const itr = LostPrisms.find(caster);
        if (itr == LostPrisms.end())
            return false;

        std::vector<LostPrism>& lost = itr->second;
        auto const prism = std::find_if(lost.begin(), lost.end(), [victim, nowMs](LostPrism const& entry)
        {
            return IsSameKill(entry, victim, nowMs);
        });
        if (prism == lost.end())
            return false;

        if (take)
        {
            lost.erase(prism);
            if (lost.empty())
                LostPrisms.erase(itr);
        }

        return true;
    }

    void ForgetLostPrisms(uint64 caster)
    {
        std::lock_guard<std::mutex> lock(LostPrismsLock);
        LostPrisms.erase(caster);
    }
}
