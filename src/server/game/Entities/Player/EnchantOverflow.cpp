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

// Custom: classless enchants W9, Overflow: the world side (EnchantOverflow.h).

#include "EnchantOverflow.h"
#include "Player.h"
#include "SpellAuras.h"

namespace MysticEnchants::Overflow
{
    void CountHealingTouch(Player* player)
    {
        Aura const* flowing = player->GetAura(SPELL_FLOWING);
        if (!Overflows(flowing ? flowing->GetStackAmount() : 0))
        {
            player->CastSpell(player, SPELL_FLOWING, TRIGGERED_FULL_MASK);
            return;
        }

        player->RemoveAurasDueToSpell(SPELL_FLOWING);
        player->CastSpell(player, SPELL_OVERFLOW_BUFF, TRIGGERED_FULL_MASK);
    }
}
