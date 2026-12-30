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

// Custom: classless enchants W10, spell charges with a recharge timer: the world side (EnchantCharges.h).

#include "EnchantCharges.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"

namespace MysticEnchants::Charges
{
    // The charges row a recharge row names, or nullptr.
    static SpellInfo const* ChargesOf(uint32 rechargeSpellId)
    {
        SpellInfo const* recharge = sSpellMgr->GetSpellInfo(rechargeSpellId);
        return recharge ? sSpellMgr->GetSpellInfo(uint32(recharge->Effects[EFFECT_0].MiscValue)) : nullptr;
    }

    // AddAura and not a cast: a charge comes back while the player is dead too (the rows allow a dead target).
    static void SetCount(Unit* unit, SpellInfo const* charges, uint32 count)
    {
        if (count)
            unit->SetAuraStack(charges->Id, unit, count);
        else
            unit->RemoveAurasDueToSpell(charges->Id);
    }

    uint32 Count(Unit const* unit, uint32 rechargeSpellId)
    {
        SpellInfo const* charges = ChargesOf(rechargeSpellId);
        Aura const* stacks = charges ? unit->GetAura(charges->Id) : nullptr;
        return stacks ? stacks->GetStackAmount() : 0;
    }

    void Fill(Unit* unit, uint32 rechargeSpellId)
    {
        SpellInfo const* charges = ChargesOf(rechargeSpellId);
        if (!charges)
            return;

        unit->RemoveAurasDueToSpell(rechargeSpellId);
        SetCount(unit, charges, charges->StackAmount);
    }

    bool Spend(Unit* unit, uint32 rechargeSpellId)
    {
        SpellInfo const* charges = ChargesOf(rechargeSpellId);
        uint32 const count = Count(unit, rechargeSpellId);
        if (!charges || !count)
            return false;

        SetCount(unit, charges, count - 1);
        if (!unit->HasAura(rechargeSpellId))
            unit->AddAura(rechargeSpellId, unit);

        return true;
    }

    void OnRecharged(Unit* unit, uint32 rechargeSpellId)
    {
        SpellInfo const* charges = ChargesOf(rechargeSpellId);
        if (!charges)
            return;

        uint32 const count = AfterRecharge(Count(unit, rechargeSpellId), charges->StackAmount);
        SetCount(unit, charges, count);
        if (Recharges(count, charges->StackAmount))
            unit->AddAura(rechargeSpellId, unit);
    }

    void Clear(Unit* unit, uint32 rechargeSpellId)
    {
        unit->RemoveAurasDueToSpell(rechargeSpellId);
        if (SpellInfo const* charges = ChargesOf(rechargeSpellId))
            unit->RemoveAurasDueToSpell(charges->Id);
    }
}
