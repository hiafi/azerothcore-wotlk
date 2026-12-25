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

// Custom: classless enchants W1, Warden of Demonreach: the hook functions called from other files (EnchantWarden.h).

#include "EnchantWarden.h"
#include "EnchantHotStreak.h"
#include "MysticEnchants.h"
#include "Unit.h"

namespace MysticEnchants::Warden
{
    void StripHotStreak(Unit* player)
    {
        if (!player || !IsClauseActive(player, ENCHANT_WARDEN, CLAUSE_NO_HOT_STREAK))
            return;

        // The default removal mode: an expiry would set off the T10 2 piece's Pushing the Limit (SpellAuras.cpp).
        player->RemoveAurasDueToSpell(HotStreak::SPELL_HEATING_UP);
        player->RemoveAurasDueToSpell(HotStreak::SPELL_HOT_STREAK_PROC);
    }

    void RemoveEmpowers(Unit* player)
    {
        if (!player)
            return;

        player->RemoveAurasDueToSpell(SPELL_EMPOWERED_ARCTIS);
        player->RemoveAurasDueToSpell(SPELL_EMPOWERED_FUEGO);
    }
}
