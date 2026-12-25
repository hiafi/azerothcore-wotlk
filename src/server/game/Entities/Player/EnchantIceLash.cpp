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

// Custom: classless enchants P1, Ice Lash (EnchantIceLash.h).

#include "EnchantIceLash.h"
#include "CooldownMechanics.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellInfo.h"

namespace MysticEnchants::IceLash
{
    bool HasFingersOfFrost(Unit const* caster)
    {
        return caster && caster->HasAura(SPELL_FINGERS_OF_FROST) &&
            IsClauseActive(caster, ENCHANT_ICE_LASH, CLAUSE_FINGERS_OF_FROST);
    }

    void ApplyCritChance(Unit const* caster, SpellInfo const* spellInfo, float& critChance)
    {
        if (spellInfo->Id == SPELL_ICE_LASH && HasFingersOfFrost(caster))
            critChance = GUARANTEED_CRIT_CHANCE;
    }

    void OnLavaLashReset(Player* player)
    {
        if (IsClauseActive(player, ENCHANT_ICE_LASH, CLAUSE_ICE_LASH))
            CooldownMechanics::ResetSpellCooldown(player, SPELL_ICE_LASH);
    }
}
