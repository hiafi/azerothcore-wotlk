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

// Custom: classless enchants W1, Molten Lash: the hook functions called from other files (EnchantAmpLavaLash.h).

#include "EnchantAmpLavaLash.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellHistory.h"
#include "SpellInfo.h"

namespace MysticEnchants::AmpLavaLash
{
    static void ApplyCut(Player* player, uint32 spellId, uint32 cutMs)
    {
        player->GetSpellHistory()->ModifyCooldown(spellId, -int32(cutMs));
    }

    void CutCooldownPastGcd(Player* player, SpellInfo const* castSpell, uint32 spellId, uint32 cutMs, uint32 enchantId,
        uint8 clause)
    {
        if (!player || !castSpell || !cutMs)
            return;

        SpellHistory::CooldownStorageType const& cooldowns = player->GetSpellHistory()->GetSpellCooldowns();
        auto const itr = cooldowns.find(spellId);
        if (itr == cooldowns.end())
            return;

        uint32 const delayMs = CutDelayMs(player->GetSpellHistory()->GetRemainingGlobalCooldown(castSpell));
        if (!delayMs)
        {
            ApplyCut(player, spellId, cutMs);
            return;
        }

        // The event lives on the player's own m_Events, so it dies with the player and never outlives the pointer.
        SpellHistory::Clock::time_point const seenEnd = itr->second.CooldownEnd;
        player->m_Events.AddEventAtOffset([player, spellId, cutMs, enchantId, clause, seenEnd]()
        {
            if (!IsClauseActive(player, enchantId, clause))
                return;

            SpellHistory::CooldownStorageType const& now = player->GetSpellHistory()->GetSpellCooldowns();
            auto const entry = now.find(spellId);
            if (entry != now.end() && IsSameCooldown(seenEnd, entry->second.CooldownEnd))
                ApplyCut(player, spellId, cutMs);
        }, Milliseconds(delayMs));
    }
}
