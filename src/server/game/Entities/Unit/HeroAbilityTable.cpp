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

#include "HeroAbilities.h"
#include <unordered_map>

namespace Hero::Abilities
{
    namespace
    {
        struct TableStorage
        {
            std::vector<Ability> abilities;
            std::unordered_map<uint32, std::size_t> bySpell;
            std::unordered_map<uint32, std::vector<Ability const*>> byPurchase;    // PurchaseKey -> rows (H3)
            std::unordered_map<uint32, std::vector<Ability const*>> byTalent;      // talent id -> kind 2 rows (H3)
            std::unordered_map<uint32, std::vector<uint32>> teachers;              // spell -> purchase keys
        };

        TableStorage& Storage()
        {
            static TableStorage storage;
            return storage;
        }
    }

    void SetTable(std::vector<Ability> abilities)
    {
        TableStorage& storage = Storage();
        storage.abilities = std::move(abilities);
        storage.bySpell.clear();
        storage.byPurchase.clear();
        storage.byTalent.clear();
        storage.teachers.clear();
        storage.bySpell.reserve(storage.abilities.size());
        for (std::size_t i = 0; i < storage.abilities.size(); ++i)
        {
            Ability const& ability = storage.abilities[i];
            // A spell listed twice keeps its first row everywhere.
            if (!storage.bySpell.emplace(ability.spell, i).second)
                continue;

            storage.byPurchase[PurchaseKey(ability)].push_back(&ability);
            if (ability.kind == Kind::Talent && ability.talent)
                storage.byTalent[ability.talent].push_back(&ability);
        }
    }

    std::span<Ability const> GetTable()
    {
        return Storage().abilities;
    }

    Ability const* Find(uint32 spellId)
    {
        TableStorage const& storage = Storage();
        auto itr = storage.bySpell.find(spellId);
        return itr != storage.bySpell.end() ? &storage.abilities[itr->second] : nullptr;
    }

    std::span<Ability const* const> PurchaseMembers(uint32 key)
    {
        TableStorage const& storage = Storage();
        auto itr = storage.byPurchase.find(key);
        return itr != storage.byPurchase.end() ? std::span<Ability const* const>(itr->second) :
            std::span<Ability const* const>();
    }

    std::span<Ability const* const> TalentRows(uint32 talentId)
    {
        TableStorage const& storage = Storage();
        auto itr = storage.byTalent.find(talentId);
        return itr != storage.byTalent.end() ? std::span<Ability const* const>(itr->second) :
            std::span<Ability const* const>();
    }

    void SetTaughtSpells(std::span<std::pair<uint32, uint32> const> spellKeys)
    {
        TableStorage& storage = Storage();
        storage.teachers.clear();
        for (auto const& [spell, key] : spellKeys)
        {
            std::vector<uint32>& keys = storage.teachers[spell];
            if (std::find(keys.begin(), keys.end(), key) == keys.end())
                keys.push_back(key);
        }
    }

    std::span<uint32 const> PurchasesTeaching(uint32 spell)
    {
        TableStorage const& storage = Storage();
        auto itr = storage.teachers.find(spell);
        return itr != storage.teachers.end() ? std::span<uint32 const>(itr->second) : std::span<uint32 const>();
    }
}
