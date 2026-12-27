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

// Custom: classless enchants W4, Wind Rager: the hook functions called from other files (EnchantWindRager.h).

#include "EnchantWindRager.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuras.h"

namespace MysticEnchants::WindRager
{
    void AddRisingWinds(Player* warrior, uint8 gain)
    {
        if (!warrior || !gain || !IsClauseActive(warrior, ENCHANT_WIND_RAGER, CLAUSE_RISING_WINDS))
            return;

        Aura* stacks = warrior->GetAura(SPELL_RISING_WINDS);
        uint8 const current = stacks && !stacks->IsRemoved() ? stacks->GetStackAmount() : 0;
        RisingWindsGain const after = AfterGain(current, gain);

        if (after.tornado && warrior->IsAlive())
            warrior->CastSpell(warrior, SPELL_RAMPANT_TORNADO, true);

        if (!after.stacks)
        {
            warrior->RemoveAurasDueToSpell(SPELL_RISING_WINDS);
            return;
        }

        if (!stacks || stacks->IsRemoved())
            stacks = warrior->AddAura(SPELL_RISING_WINDS, warrior);
        if (!stacks)
            return;

        stacks->SetStackAmount(after.stacks);
        stacks->RefreshDuration();
    }

    uint8 CalmCharges(Unit const* unit)
    {
        Aura const* charges = unit ? unit->GetAura(SPELL_CALM_BEFORE_THE_STORM) : nullptr;
        return charges && !charges->IsRemoved() ? charges->GetStackAmount() : 0;
    }

    void GrantCalm(Player* warrior)
    {
        if (warrior && CanGainCalm(CalmCharges(warrior)))
            warrior->CastSpell(warrior, SPELL_CALM_BEFORE_THE_STORM, true);
    }

    void SpendCalm(Player* warrior)
    {
        if (Aura* charges = warrior ? warrior->GetAura(SPELL_CALM_BEFORE_THE_STORM) : nullptr)
            charges->ModStackAmount(-1);
    }

    void Clear(Unit* unit)
    {
        if (!unit)
            return;

        unit->RemoveAurasDueToSpell(SPELL_CALM_BEFORE_THE_STORM);
        unit->RemoveAurasDueToSpell(SPELL_RISING_WINDS);
        unit->RemoveAurasDueToSpell(SPELL_RAMPANT_TORNADO);
    }
}
