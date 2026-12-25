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

// Custom: classless enchants W1, Midnight Flames: the hook functions called from other files (EnchantMidnightFlames.h).

#include "EnchantMidnightFlames.h"
#include "MysticEnchants.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace MysticEnchants::MidnightFlames
{
    bool OnTick(Unit* caster, Unit* target, SpellInfo const* spellInfo)
    {
        if (!caster || !target || !spellInfo || caster == target || !target->IsAlive() ||
            !AddsKindling(OriginalOf(spellInfo->Id)) ||
            !IsClauseActive(caster, ENCHANT_MIDNIGHT_FLAMES, CLAUSE_KINDLING))
            return false;

        // AddAura on an existing per-caster debuff adds a stack (CumulativeAura 5) and refreshes its duration.
        return caster->AddAura(SPELL_SHADOW_KINDLING, target) != nullptr;
    }

    uint8 SpendKindling(Unit* caster, Unit* target)
    {
        if (!caster || !target)
            return 0;

        Aura* kindling = target->GetAura(SPELL_SHADOW_KINDLING, caster->GetGUID());
        if (!kindling)
            return 0;

        // A stack left from before an unslot spends nothing and stays until it runs out.
        if (!IsClauseActive(caster, ENCHANT_MIDNIGHT_FLAMES, CLAUSE_KINDLING))
            return 0;

        uint8 const stacks = kindling->GetStackAmount();
        kindling->Remove();
        return stacks;
    }
}
