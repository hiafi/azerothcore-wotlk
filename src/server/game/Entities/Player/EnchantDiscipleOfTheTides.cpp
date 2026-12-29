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

// Custom: classless enchants W9, Disciple of the Tides: the hook functions called from other files
// (EnchantDiscipleOfTheTides.h).

#include "EnchantDiscipleOfTheTides.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"

namespace MysticEnchants::DiscipleOfTheTides
{
    void SendWave(Player* player, Unit* ally)
    {
        if (!player || !player->IsAlive() || !ally || !ally->IsAlive() ||
            !IsClauseActive(player, ENCHANT_DISCIPLE_OF_THE_TIDES, CLAUSE_BLESSED_WAVES))
            return;

        // One stack per bolt, not per ally it heals
        if (player->CastSpell(ally, SPELL_BLESSED_WAVES_BOLT, true) == SPELL_CAST_OK)
            player->CastSpell(player, SPELL_TIDAL_SWELL, true);
    }

    void SpendTidalSwell(Player* player)
    {
        if (Aura* stacks = player ? player->GetAura(SPELL_TIDAL_SWELL) : nullptr)
            stacks->ModStackAmount(-1);
    }

    void Shield(Player* player, Unit* ally, int32 amount)
    {
        if (!player || !ally || !ally->IsAlive() || amount <= 0)
            return;

        AuraEffect const* running = ally->GetAuraEffect(SPELL_TIDAL_SHIELD_ABSORB, EFFECT_0, player->GetGUID());
        int32 const kept = KeptShield(amount, running ? running->GetAmount() : 0);
        player->CastCustomSpell(SPELL_TIDAL_SHIELD_ABSORB, SPELLVALUE_BASE_POINT0, kept, ally, true);
    }

    void Clear(Unit* unit)
    {
        if (!unit)
            return;

        unit->RemoveAurasDueToSpell(SPELL_TIDAL_SWELL);
        unit->RemoveAurasDueToSpell(SPELL_TIDAL_SHIELD_ABSORB, unit->GetGUID());
    }
}
