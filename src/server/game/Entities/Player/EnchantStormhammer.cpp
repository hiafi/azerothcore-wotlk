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

// Custom: classless enchants W7, Stormhammer: the hook functions called from other files (EnchantStormhammer.h).

#include "EnchantStormhammer.h"
#include "EnchantLavaSweep.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellInfo.h"

namespace MysticEnchants::Stormhammer
{
    void OpenWindow(Unit* caster)
    {
        if (caster && IsClauseActive(caster, ENCHANT_STORMHAMMER, CLAUSE_WINDOW))
            caster->CastSpell(caster, SPELL_CHARGED_AIR, true);
    }

    bool IsHammerActive(Unit const* caster)
    {
        return caster && IsClauseActive(caster, ENCHANT_STORMHAMMER, CLAUSE_HAMMER);
    }

    void OnCooldownStarted(Player* player, SpellInfo const* spellInfo, uint32 itemId, int32 cooldownMs)
    {
        if (!player || !spellInfo || itemId)
            return;

        uint32 const sibling = SiblingOf(spellInfo->Id);
        if (sibling && IsHammerActive(player) && player->HasSpell(sibling))
            LavaSweep::MirrorCooldown(player, sibling, cooldownMs);
    }
}
