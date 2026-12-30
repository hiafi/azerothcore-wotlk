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

// Custom: classless enchants W10, the damage-taken store: the world side (EnchantDamageStore.h).

#include "EnchantDamageStore.h"
#include "EnchantAmpHaunt.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "Unit.h"
#include <utility>
#include <vector>

namespace MysticEnchants::DamageStore
{
    // The aura and its storing effect. Filled at startup, only read afterwards.
    static std::vector<std::pair<uint32, uint8>> stores;

    void Register(uint32 spellId, uint8 effIndex)
    {
        stores.emplace_back(spellId, effIndex);
    }

    void OnDamage(Unit const* attacker, Unit* victim, uint32 damage)
    {
        if (stores.empty() || !victim || !Counts(attacker == victim, damage))
            return;

        for (auto const& [spellId, effIndex] : stores)
        {
            // Several casters may each have theirs on the victim.
            auto const [first, last] = victim->GetAppliedAuras().equal_range(spellId);
            for (auto itr = first; itr != last; ++itr)
                if (AuraEffect* store = itr->second->GetBase()->GetEffect(effIndex))
                    store->SetAmount(AmpHaunt::AddToStore(store->GetAmount(), damage));
        }
    }
}
