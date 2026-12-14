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
        storage.bySpell.reserve(storage.abilities.size());
        for (std::size_t i = 0; i < storage.abilities.size(); ++i)
            storage.bySpell.emplace(storage.abilities[i].spell, i);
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
}
