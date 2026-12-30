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

// Custom: classless enchants W11, Serpent Form: the scripts (EnchantSerpentForm.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantSerpentForm.h"
#include "EnchantFormGate.h"
#include "MysticEnchants.h"
#include "Player.h"

// The clause of Serpent Form: the form is cast and its gate is open only while it is usable.
static bool IsFormClauseActive(Player const* player)
{
    return MysticEnchants::IsClauseActive(player, MysticEnchants::ENCHANT_SERPENT_FORM,
        MysticEnchants::SerpentForm::CLAUSE_FORM);
}

void AddSC_custom_enchant_serpent_form()
{
    MysticEnchants::FormGate::Register({ MysticEnchants::SerpentForm::SPELL_SERPENT_FORM_AURA, &IsFormClauseActive,
        MysticEnchants::SerpentForm::SPELL_SERPENT_FORM });
}
