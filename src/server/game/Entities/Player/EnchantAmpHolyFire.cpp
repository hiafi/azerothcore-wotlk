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
// Custom: classless enchants W2, Sacred Embers: the hook functions called from other files (EnchantAmpHolyFire.h).

#include "EnchantAmpHolyFire.h"
#include "CooldownMechanics.h"
#include "EnchantAmpLavaLash.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

namespace MysticEnchants::AmpHolyFire
{
    void ResetPastGcd(Player* player, uint32 spellId)
    {
        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
        if (!player || !spellInfo)
            return;

        SpellHistory::CooldownStorageType const& cooldowns = player->GetSpellHistory()->GetSpellCooldowns();
        auto const itr = cooldowns.find(spellId);
        if (itr == cooldowns.end())
            return;

        uint32 const gcdMs = player->GetSpellHistory()->GetRemainingGlobalCooldown(spellInfo);
        uint32 const delayMs = AmpLavaLash::CutDelayMs(gcdMs);
        if (!delayMs)
        {
            CooldownMechanics::ResetSpellCooldown(player, spellId);
            return;
        }

        // The event lives on the player's own m_Events, so it dies with the player and never outlives the pointer.
        SpellHistory::Clock::time_point const seenEnd = itr->second.CooldownEnd;
        player->m_Events.AddEventAtOffset([player, spellId, seenEnd]()
        {
            if (!IsClauseActive(player, ENCHANT_AMP_HOLY_FIRE, CLAUSE))
                return;

            SpellHistory::CooldownStorageType const& now = player->GetSpellHistory()->GetSpellCooldowns();
            auto const entry = now.find(spellId);
            if (entry != now.end() && AmpLavaLash::IsSameCooldown(seenEnd, entry->second.CooldownEnd))
                CooldownMechanics::ResetSpellCooldown(player, spellId);
        }, Milliseconds(delayMs));
    }
}
