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

// Custom: classless enchants W6, One With The Light: the hook functions called from other files
// (EnchantOneWithTheLight.h).

#include "EnchantOneWithTheLight.h"
#include "EnchantStrikeHit.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuras.h"

namespace MysticEnchants::OneWithTheLight
{
    void OnStrikeHit(Player* player, Spell* strike, Unit* target, bool firstOfCast)
    {
        if (!player || !strike || !target || target == player)
            return;

        // Clause 1: the Holy hit on this target, with the strike's crit there (AfterHit: it landed).
        if (IsClauseActive(player, ENCHANT_ONE_WITH_THE_LIGHT, CLAUSE_HOLY_HIT))
            StrikeHit::CastFromStrike(player, strike, target, true, SPELL_HOLY_HIT);

        // Clause 2: one stack per cast, however many targets it hit.
        if (firstOfCast && IsClauseActive(player, ENCHANT_ONE_WITH_THE_LIGHT, CLAUSE_EMPOWERED_LIGHT))
            player->CastSpell(player, SPELL_EMPOWERED_LIGHT, true);
    }

    void OnHolyFireCast(Player* player, uint32 spellId, bool triggered)
    {
        if (!player)
            return;

        Aura const* stacks = player->GetAura(SPELL_EMPOWERED_LIGHT);
        if (!stacks || !SpendsEmpoweredLight(OriginalOf(spellId), triggered, stacks->GetStackAmount(),
                player->HasAura(SPELL_KINDLED_FAITH_BUFF)))
            return;

        // Always, clause or not: no stack outlives the Holy Fire that used it.
        player->RemoveAurasDueToSpell(SPELL_EMPOWERED_LIGHT);
    }

    void Clear(Unit* unit)
    {
        if (unit)
            unit->RemoveAurasDueToSpell(SPELL_EMPOWERED_LIGHT);
    }
}
