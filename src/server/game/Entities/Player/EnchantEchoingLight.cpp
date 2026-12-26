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

// Custom: classless enchants W3, Surging Echoes: the hook functions called from other files (EnchantEchoingLight.h).

#include "EnchantEchoingLight.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "Random.h"
#include "SpellMgr.h"

namespace MysticEnchants::EchoingLight
{
    // The spell_proc chance of the Surge of Light rank the player holds, highest first; 0 without the talent.
    static uint32 SurgeRankChance(Player const* player)
    {
        for (uint32 rank : { SPELL_SURGE_OF_LIGHT_R2, SPELL_SURGE_OF_LIGHT_R1 })
        {
            if (!player->HasAura(rank))
                continue;

            SpellProcEntry const* entry = sSpellMgr->GetSpellProcEntry(rank);
            return entry ? uint32(entry->Chance) : 0;
        }

        return 0;
    }

    void OnOverloadCopy(Player* player)
    {
        if (!player || !IsClauseActive(player, ENCHANT_ECHOING_LIGHT, CLAUSE_SURGE))
            return;

        float const chance = SurgeChancePct(SurgeRankChance(player), player->GetProcChancePercentage());
        if (chance > 0.0f && roll_chance_f(chance))
            player->CastSpell(player, SPELL_SURGE_OF_LIGHT, true);
    }
}
