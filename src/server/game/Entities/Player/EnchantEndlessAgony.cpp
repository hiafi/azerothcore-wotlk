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

// Custom: classless enchants W2, Endless Agony: the hook functions called from other files (EnchantEndlessAgony.h).

#include "EnchantEndlessAgony.h"
#include "MysticEnchants.h"
#include "SharedDefines.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace MysticEnchants::EndlessAgony
{
    void AddStack(Unit* caster, Unit* target)
    {
        if (!caster || !target || caster == target || !caster->IsPlayer() || !target->IsAlive() ||
            !IsClauseActive(caster, ENCHANT_ENDLESS_AGONY, CLAUSE_AGONY))
            return;

        // AddAura on an existing per-caster debuff adds a stack (CumulativeAura 5) and refreshes its duration.
        caster->AddAura(SPELL_ENDLESS_AGONY_STACK, target);
    }

    void ApplyBaneTaken(Unit const* victim, Unit const* caster, SpellInfo const* spellInfo, float& takenMod)
    {
        // Runs for every spell damage in the world: the cheap checks first. Both banes are Shadow.
        if (!victim || !caster || !spellInfo || !(spellInfo->GetSchoolMask() & SPELL_SCHOOL_MASK_SHADOW) ||
            !IsBane(OriginalOf(spellInfo->Id)))
            return;

        Aura const* stacks = victim->GetAura(SPELL_ENDLESS_AGONY_STACK, caster->GetGUID());
        if (!stacks || !IsClauseActive(caster, ENCHANT_ENDLESS_AGONY, CLAUSE_AGONY))
            return;

        AddPct(takenMod, BaneTakenPct(stacks->GetStackAmount()));
    }
}
