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

// Custom: classless enchants W1, Burning Darkness: the hook functions called from other files
// (EnchantBurningDarkness.h).

#include "EnchantBurningDarkness.h"
#include "MysticEnchants.h"
#include "SpellAuras.h"
#include "Unit.h"

namespace MysticEnchants::BurningDarkness
{
    float SpendConflagrateStacks(Unit* caster)
    {
        if (!caster || !IsClauseActive(caster, ENCHANT_BURNING_DARKNESS, CLAUSE_CONFLAGRATE))
            return 1.0f;

        Aura* stacks = caster->GetAura(SPELL_BURNING_DARKNESS_CONFLAGRATE);
        if (!stacks)
            return 1.0f;

        float const multiplier = StackMultiplier(stacks->GetStackAmount());
        stacks->Remove();
        return multiplier;
    }
}
