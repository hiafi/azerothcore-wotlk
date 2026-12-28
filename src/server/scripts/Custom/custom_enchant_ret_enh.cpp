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

// Custom: classless enchants W6, Storm Crusader: the scripts (EnchantRetEnh.h). Every effect is gated by
// MysticEnchants::IsClauseActive. Clause 1 listens to the shared Stormstrike hook; clause 2 is one call from
// spell_pal_art_of_war (spell_paladin_retribution.cpp). No spell is bound: spell_pal_seal_builder is never bound to
// Stormstrike, which would give every Classless character seal stacks.

#include "EnchantRetEnh.h"
#include "EnchantStormstrike.h"

void AddSC_custom_enchant_ret_enh()
{
    MysticEnchants::Stormstrike::Listener listener;
    listener.enchantAura = MysticEnchants::RetEnh::SPELL_RET_ENH_AURA;
    listener.onLanded = &MysticEnchants::RetEnh::OnStormstrikeLanded;
    MysticEnchants::Stormstrike::Register(listener);
}
