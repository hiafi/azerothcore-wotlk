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

#ifndef AZEROTHCORE_ENCHANT_CHARGES_H
#define AZEROTHCORE_ENCHANT_CHARGES_H

// Custom: classless enchants W10, "N charges, M sec recharge" (census-w10/WP1-REPORT.md). The client has no spell
// charges, so they are two visible buffs on the player: the charges, a stack each, which the spell needs
// (CasterAuraSpell: no stack grays the button) and its script spends; and the recharge timer, which gives one charge
// back when it runs out and starts again until all are there. One timer at a time, as in retail. No haste changes it:
// the other timers of this kind (Transfusion Recharge) are fixed too, and Cooldown Haste only reaches long cooldowns.
//
// The rows are mystic_enchants_kit.charges and mystic_enchants_kit.recharge. A recharge row names its charges (the
// MiscValue of its first effect), so all functions take the recharge spell. The enchant's script calls Fill when its
// aura goes on, Clear when it goes off and Spend in the spell's OnCast, after its own IsClauseActive.

#include "Define.h"

class Unit;

namespace MysticEnchants::Charges
{
    // ---- pure rules ----

    // The charges after one came back.
    constexpr uint32 AfterRecharge(uint32 charges, uint32 maximum)
    {
        return charges < maximum ? charges + 1 : maximum;
    }

    // Whether the timer has to run.
    constexpr bool Recharges(uint32 charges, uint32 maximum)
    {
        return charges < maximum;
    }

    // ---- the world side (EnchantCharges.cpp) ----

    // How many charges `unit` has.
    uint32 Count(Unit const* unit, uint32 rechargeSpellId);

    // All charges, no timer: when the enchant goes on.
    void Fill(Unit* unit, uint32 rechargeSpellId);

    // Takes one charge and starts the timer unless it runs already. False when there is none.
    bool Spend(Unit* unit, uint32 rechargeSpellId);

    // One charge comes back, and the timer starts again if one is still missing: its end (custom_enchant_charges.cpp).
    void OnRecharged(Unit* unit, uint32 rechargeSpellId);

    // Charges and timer go: when the enchant goes off.
    void Clear(Unit* unit, uint32 rechargeSpellId);
}

#endif
