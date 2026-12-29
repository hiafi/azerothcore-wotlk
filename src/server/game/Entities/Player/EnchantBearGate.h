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

#ifndef AZEROTHCORE_ENCHANT_BEAR_GATE_H
#define AZEROTHCORE_ENCHANT_BEAR_GATE_H

// Custom: classless enchants W7, "while in Bear Form or Dire Bear Form" (census-w7/WP1-REPORT.md "Shared pieces"). The
// tank bear is form 8, FORM_DIREBEAR, for both 5487 and 9634. FORM_BEAR is Bestial Fury, a damage form that never
// tanks, so it is not in this gate.
//
// An enchant aura cannot use a Stances mask for this: a passive aura with one is taken off at every form change
// (AuraEffect::HandleShapeshiftBoosts) and only spells in the player's spell map, talents and glyphs are cast again.
// So an effect that must be on in the form is an aura of its own (`formAura`), put on and taken off here:
// - spell_custom_enchant_bear_gate_form, on 5487 and 9634, at every apply and remove of the form (a shift, a cancel,
//   death, a saved form at login);
// - spell_custom_enchant_bear_gate, on the enchant's aura (mystic_enchants_kit.bear_gate), at slot and unslot.
// Both do nothing for a player without a listener's enchant aura.
// An effect that only needs a check at its event uses InTankBear alone.

#include "Define.h"
#include "UnitDefines.h"

class Player;
class Unit;

namespace MysticEnchants::BearGate
{
    // Pure.
    constexpr bool IsTankBear(ShapeshiftForm form)
    {
        return form == FORM_DIREBEAR;
    }

    // Whether `unit` is in Bear Form or Dire Bear Form now. False for null and in Bestial Fury.
    bool InTankBear(Unit const* unit);

    struct Listener
    {
        uint32 enchantAura = 0;                             // the aura mystic_enchants_kit.bear_gate was given
        bool (*isActive)(Player const* player) = nullptr;   // the listener's own clause (IsClauseActive), required
        uint32 formAura = 0;                                // on the player while the gate is open, 0: none
        void (*onClose)(Player* player) = nullptr;          // optional: clean up when the form or the enchant ends. May
                                                            // run when nothing was on, so it must be safe to repeat
    };

    // Pure: a listener without its clause check, or with nothing to do, is refused.
    constexpr bool IsValid(Listener const& listener)
    {
        return listener.enchantAura && listener.isActive && (listener.formAura || listener.onClose);
    }

    // Call from an AddSC_ function (startup, single thread). Listeners are never removed.
    void Register(Listener const& listener);

    // Brings every listener's form aura in line with the player's form, enchants and clauses. `removedEnchantAura` is
    // an enchant aura being taken off right now, which counts as gone. The scripts call it; an enchant calls it only
    // when its clause can change inside the form.
    void Sync(Player* player, uint32 removedEnchantAura = 0);
}

#endif
