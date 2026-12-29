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

// Custom: classless enchants W9, Low Tide: the hook functions called from other files (EnchantLowTide.h).

#include "EnchantLowTide.h"
#include "EnchantAllyHeal.h"
#include "EnchantNatureHeal.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuras.h"
#include "SpellInfo.h"

namespace MysticEnchants::LowTide
{
    void ApplyCritTaken(Unit const* target, Unit const* caster, SpellInfo const* spellInfo, bool isHealOverTime,
        float& critChance)
    {
        // The cheapest tests first: this runs for every critical roll of everyone.
        if (!(spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_NATURE) || !caster->IsPlayer() ||
            !caster->HasAura(SPELL_LOW_TIDE_AURA))
            return;

        if (!spellInfo->HasEffect(SPELL_EFFECT_HEAL) && !spellInfo->HasAura(SPELL_AURA_PERIODIC_HEAL))
            return;

        if (CountsAsRiptideTarget(target->HasAura(SPELL_RIPTIDE, caster->GetGUID()),
                OriginalOf(spellInfo->Id) == SPELL_RIPTIDE, isHealOverTime) &&
            IsClauseActive(caster, ENCHANT_LOW_TIDE, CLAUSE_CRIT))
            critChance += CRIT_PCT;
    }

    void SpreadRiptide(Player* player, Unit* healed)
    {
        for (Unit* ally : AllyHeal::Pick(player, healed, SPREAD_RANGE, SPREAD_CANDIDATES, SPELL_RIPTIDE, true,
            { .aura = SPELL_RIPTIDE }))
            if (player->CastSpell(ally, SPELL_RIPTIDE, TRIGGERED_FULL_MASK) == SPELL_CAST_OK)
                return;
    }

    void ExtendRiptide(Player* player, Unit* target)
    {
        NatureHeal::ExtendUpTo(target->GetAura(SPELL_RIPTIDE, player->GetGUID()), EXTENSION_MS, EXTENSION_LIMIT_MS);
    }
}
