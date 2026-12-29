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

// Custom: classless enchants W7, the shared self-heal: the world side (EnchantSelfHeal.h).

#include "EnchantSelfHeal.h"
#include "Player.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"

namespace MysticEnchants::SelfHeal
{
    int32 Heal(Player* player, uint32 healSpellId, uint32 amount)
    {
        SpellInfo const* healSpell = sSpellMgr->GetSpellInfo(healSpellId);
        if (!player || !player->IsAlive() || !healSpell || !amount)
            return 0;

        uint32 const heal = player->SpellHealingBonusTaken(player, healSpell, amount, HEAL);
        HealInfo healInfo(player, player, heal, healSpell, healSpell->GetSchoolMask());
        int32 const gain = player->HealBySpell(healInfo);
        // HealBySpell adds no threat by itself.
        player->GetThreatMgr().ForwardThreatForAssistingMe(player, float(gain) * THREAT_PER_HEAL, healSpell);
        return gain;
    }

    int32 HealFromDamage(Player* player, uint32 healSpellId, uint32 damage, int32 pct)
    {
        return Heal(player, healSpellId, ShareOf(damage, pct));
    }

    int32 HealFromMaxHealth(Player* player, uint32 healSpellId, int32 pct)
    {
        return player ? Heal(player, healSpellId, ShareOf(player->GetMaxHealth(), pct)) : 0;
    }
}
