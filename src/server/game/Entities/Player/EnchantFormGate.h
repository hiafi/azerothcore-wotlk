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

#ifndef AZEROTHCORE_ENCHANT_FORM_GATE_H
#define AZEROTHCORE_ENCHANT_FORM_GATE_H

// Custom: classless enchants W11, a form an enchant teaches: Cat Form (form 1) with another look on its own button
// (Serpent Form 228261, Worgen Form 228281; mystic_enchants_kit.cat_form). The look is an effect of the form spell, so
// it needs nothing from here. Everything keyed on the form value 1 works in it as in Cat Form.
//
// This is the gate for what may be on only in that form: "while in Worgen Form", never in plain Cat Form 768. It is
// keyed on the form spell's aura, so Shadow Dance over the form keeps it open, and a change from one cat form to
// another without leaving form 1 closes it. The scripts (custom_enchant_form_gate.cpp):
// - spell_custom_enchant_form, on the form spell: it is refused while the listener's clause is not usable;
// - spell_custom_enchant_form_aura, on the form spell: Sync at every apply and remove (a shift, a cancel, death, a
//   saved form at login);
// - spell_custom_enchant_form_gate, on the enchant's aura: Sync at slot and unslot. An unslot leaves the form;
// - at login a saved form the player does not know any more is taken off.
// MysticEnchants::SetEnchants calls Sync too: a respec or a build change can turn the clause on or off in the form.
// Then EndLostForms: with the clause gone and the enchant still slotted, the form ends as at an unslot. Never from the
// aura scripts above, which run in the middle of a change (a login, a build load).
// An effect that only needs a check at its event uses InForm and IsClauseActive.

#include "Define.h"

class Player;
class Unit;

namespace MysticEnchants::FormGate
{
    struct Listener
    {
        uint32 enchantAura = 0;                             // the slotted enchant's aura
        bool (*isActive)(Player const* player) = nullptr;   // the listener's own clause (IsClauseActive)
        uint32 formSpell = 0;                               // the form the enchant teaches
        uint32 formAura = 0;                                // on the player while the gate is open, 0: none
        void (*onClose)(Player* player) = nullptr;          // optional: clean up when the form or the enchant ends. May
                                                            // run when nothing was on, so it must be safe to repeat
    };

    // Pure: `formAura` and `onClose` are optional, since the form's own CheckCast reads the listener too.
    constexpr bool IsValid(Listener const& listener)
    {
        return listener.enchantAura && listener.isActive && listener.formSpell;
    }

    // Pure: the enchant is on, the player is in this enchant's form and the clause is usable.
    constexpr bool IsOpen(bool enchantOn, bool inForm, bool clauseActive)
    {
        return enchantOn && inForm && clauseActive;
    }

    // Pure: the enchant is still on, but the form's own clause (CanEnter) is lost: the form ends. Another listener of
    // the form (a bonus that needs more than the form) has no say.
    constexpr bool LosesForm(bool enchantOn, bool inForm, bool canEnter)
    {
        return enchantOn && inForm && !canEnter;
    }

    // Whether `unit` is in the form `formSpell` puts it in. False for null, in plain Cat Form and in the other form.
    bool InForm(Unit const* unit, uint32 formSpell);

    // Call from an AddSC_ function (startup, single thread). Listeners are never removed. One form may have several.
    void Register(Listener const& listener);

    // Whether the player may enter `formSpell` now: the clause of its first listener. False without a listener.
    bool CanEnter(Player const* player, uint32 formSpell);

    // Brings every listener's form aura in line with the player's form, enchants and clauses. `removedEnchantAura` is
    // an enchant aura being taken off right now: it counts as gone, and its form ends.
    void Sync(Player* player, uint32 removedEnchantAura = 0);

    // Takes off every form whose clause is lost while its enchant stays on. Only for a settled player: spells, talents
    // and enchants of the build on are all in place (the end of SetEnchants).
    void EndLostForms(Player* player);

    // Whether the player is in any form an enchant teaches.
    bool InAnyForm(Player const* player);

    // At login: takes off a saved form whose spell the player does not know (the enchant was removed offline).
    void DropUnknownForms(Player* player);
}

#endif
