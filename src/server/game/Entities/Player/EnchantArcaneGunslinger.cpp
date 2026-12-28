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

// Custom: classless enchants W5, Arcane Gunslinger: the hook functions called from other files
// (EnchantArcaneGunslinger.h).

#include "EnchantArcaneGunslinger.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuras.h"

namespace MysticEnchants::ArcaneGunslinger
{
    uint8 Stacks(Unit const* unit)
    {
        Aura const* stacks = unit ? unit->GetAura(SPELL_GUNSLINGER) : nullptr;
        return stacks && !stacks->IsRemoved() ? stacks->GetStackAmount() : 0;
    }

    void AddStack(Player* hunter)
    {
        if (!hunter || !hunter->IsAlive() || !IsClauseActive(hunter, ENCHANT_ARCANE_GUNSLINGER, CLAUSE_GUNSLINGER))
            return;

        Aura* stacks = hunter->GetAura(SPELL_GUNSLINGER);
        if (!stacks || stacks->IsRemoved())
        {
            hunter->AddAura(SPELL_GUNSLINGER, hunter);
            return;
        }

        stacks->SetStackAmount(StacksAfterGain(stacks->GetStackAmount()));
        stacks->RefreshDuration();
    }

    void OnMissileBarrageGained(Unit* unit)
    {
        if (unit && unit->HasAura(SPELL_ARCANE_GUNSLINGER_AURA))
            unit->RemoveAurasDueToSpell(SPELL_GUNSLINGER);
    }

    void Clear(Unit* unit)
    {
        if (unit)
            unit->RemoveAurasDueToSpell(SPELL_GUNSLINGER);
    }
}
