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

#include "CooldownMechanics.h"
#include "DBCStores.h"
#include "GameTime.h"
#include "Player.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <vector>

namespace CooldownMechanics
{
    uint32 GetCooldownEndMs(SpellHistory::CooldownEntry const& entry)
    {
        int64 const remainingMs =
            std::chrono::duration_cast<Milliseconds>(entry.CooldownEnd - GameTime::GetSystemTime()).count();
        return uint32(int64(GameTime::GetGameTimeMS().count()) + remainingMs);
    }

    void ResetSpellCooldown(Player* player, uint32 spellId)
    {
        SpellHistory* history = player->GetSpellHistory();
        history->ResetCooldown(spellId);

        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
        if (uint32 const category = spellInfo ? spellInfo->GetCategory() : 0)
        {
            // Collected first: AddCooldown below rewrites the entries
            SpellHistory::Clock::time_point const now = GameTime::GetSystemTime();
            std::vector<SpellHistory::CooldownEntry> holders;
            for (auto const& [holderId, entry] : history->GetSpellCooldowns())
            {
                if (entry.ItemId || entry.CategoryId != category || entry.CategoryEnd <= now)
                    continue;

                SpellInfo const* holderInfo = sSpellMgr->GetSpellInfo(holderId);
                if (holderInfo && holderInfo->SpellFamilyName == spellInfo->SpellFamilyName)
                    holders.push_back(entry);
            }

            for (SpellHistory::CooldownEntry const& entry : holders)
                history->AddCooldown(entry.SpellId, entry.ItemId, entry.CooldownEnd, 0, now, entry.OnHold);
        }

        player->SendClearCooldown(spellId, player);
    }

    void ResetCategoryCooldown(Player* player, uint32 categoryId)
    {
        player->GetSpellHistory()->ResetCooldowns([categoryId](SpellHistory::CooldownStorageType::iterator itr) -> bool
        {
            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(itr->first);
            return itr->second.CategoryId == categoryId || (spellInfo && spellInfo->GetCategory() == categoryId);
        });

        SpellCategoryStore::const_iterator const categoryItr = sSpellsByCategoryStore.find(categoryId);
        if (categoryItr == sSpellsByCategoryStore.end())
            return;

        for (auto const& [itemBased, categorySpellId] : categoryItr->second)
            player->SendClearCooldown(categorySpellId, player);
    }
}
