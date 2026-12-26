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

// Custom: classless enchants W1, Controlled Burn: the hook functions called from other files (EnchantControlledBurn.h).

#include "EnchantControlledBurn.h"
#include "EnchantTwins.h"
#include "MysticEnchants.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace MysticEnchants::ControlledBurn
{
    void AddStack(Unit* caster, Unit* target)
    {
        if (!caster || !target || caster == target || !target->IsAlive() ||
            !IsClauseActive(caster, ENCHANT_CONTROLLED_BURN, CLAUSE_FIRE_TAKEN))
            return;

        // AddAura on an existing per-caster debuff adds a stack (CumulativeAura 5) and refreshes its duration.
        caster->AddAura(SPELL_CONTROLLED_BURN_STACK, target);
    }

    void ApplyFireTaken(Unit const* victim, Unit const* caster, SpellInfo const* spellInfo, float& takenMod)
    {
        // Runs for every spell damage in the world: the cheap checks first.
        if (!victim || !caster || !spellInfo || !IsFire(spellInfo->GetSchoolMask()))
            return;

        Aura const* stacks = victim->GetAura(SPELL_CONTROLLED_BURN_STACK, caster->GetGUID());
        if (!stacks || !IsClauseActive(caster, ENCHANT_CONTROLLED_BURN, CLAUSE_FIRE_TAKEN))
            return;

        AddPct(takenMod, FireTakenPct(stacks->GetStackAmount()));
    }

    void OnChaosBoltHit(Unit* caster, Unit* target)
    {
        if (!caster || !target || caster == target || !IsClauseActive(caster, ENCHANT_CONTROLLED_BURN, CLAUSE_SAVE))
            return;

        // W3: a twin of Immolate (Elemental Immolation) counts as it
        Aura* immolate = target->GetAura(Twins::OwnAuraIdCountingAs(target, caster->GetGUID(), SPELL_IMMOLATE),
            caster->GetGUID());
        if (!immolate)
            return;

        // As Everlasting Affliction refreshes Corruption: the modified maximum duration (Kindling and clause 1
        // included) is kept, and so are the amount and the crit chance; the tick count starts over.
        immolate->RefreshDuration();

        // The marker lives as long as the Immolate it saves. A new marker each time, so its apply time is this
        // save's (UseSave compares it with the Immolate's).
        target->RemoveAura(SPELL_CONTROLLED_BURN_SAVE, caster->GetGUID());
        if (Aura* save = caster->AddAura(SPELL_CONTROLLED_BURN_SAVE, target))
        {
            save->SetMaxDuration(immolate->GetMaxDuration());
            save->SetDuration(immolate->GetDuration());
        }
    }

    bool UseSave(Unit* caster, Unit* target)
    {
        if (!caster || !target)
            return false;

        Aura* save = target->GetAura(SPELL_CONTROLLED_BURN_SAVE, caster->GetGUID());
        // A marker left from before an unslot saves nothing.
        if (!save || !IsClauseActive(caster, ENCHANT_CONTROLLED_BURN, CLAUSE_SAVE))
            return false;

        // Nor does a marker that outlived the Immolate it saved; it is used up either way.
        Aura const* immolate = target->GetAura(Twins::OwnAuraIdCountingAs(target, caster->GetGUID(), SPELL_IMMOLATE),
            caster->GetGUID());
        bool const covers = immolate && SaveCovers(immolate->GetApplyTime(), save->GetApplyTime());
        save->Remove();
        return covers;
    }
}
