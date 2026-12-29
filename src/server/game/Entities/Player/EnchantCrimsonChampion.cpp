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

// Custom: classless enchants W7, Crimson Champion: the hook functions called from other files
// (EnchantCrimsonChampion.h).

#include "EnchantCrimsonChampion.h"
#include "EnchantBlockHook.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuras.h"

namespace MysticEnchants::CrimsonChampion
{
    bool IsBlockClauseActive(Player const* player)
    {
        return IsClauseActive(player, ENCHANT_CRIMSON_CHAMPION, CLAUSE_BLOCK);
    }

    void OnBlock(BlockHook::Blocked const& blocked)
    {
        // The charge first: the damage may kill the attacker.
        blocked.blocker->CastSpell(blocked.blocker, SPELL_CHARGE, true);
        blocked.blocker->CastSpell(blocked.attacker, SPELL_BLOCK_DAMAGE, true);
    }

    bool TrySpendCharges(Player* player)
    {
        Aura const* charges = player ? player->GetAura(SPELL_CHARGE) : nullptr;
        if (!charges || !CanSpend(charges->GetStackAmount()))
            return false;

        player->RemoveAurasDueToSpell(SPELL_CHARGE);
        return true;
    }

    bool OnSpenderCast(Player* player, uint32 originalSpellId, bool triggered)
    {
        return !triggered && IsBurstSpender(originalSpellId) &&
            IsClauseActive(player, ENCHANT_CRIMSON_CHAMPION, CLAUSE_CRIMSON_BURST) && TrySpendCharges(player);
    }

    void Clear(Unit* unit)
    {
        if (unit)
            unit->RemoveAurasDueToSpell(SPELL_CHARGE);
    }
}
