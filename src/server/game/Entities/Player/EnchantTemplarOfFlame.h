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

#ifndef AZEROTHCORE_ENCHANT_TEMPLAR_OF_FLAME_H
#define AZEROTHCORE_ENCHANT_TEMPLAR_OF_FLAME_H

// Custom: classless enchants W6, Templar of Flame (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 6, Templar of Flame). The spells are apps/dbc-tools/source/world/mystic_enchants_templar_of_flame.py,
// the scripts src/server/scripts/Custom/custom_enchant_templar_of_flame.cpp. The pure rules take plain values, so they
// are unit tested without the world (src/test/server/game/Entities/EnchantTemplarOfFlameTest.cpp).

#include "Define.h"
#include <vector>

class Player;
class Unit;

namespace MysticEnchants::TemplarOfFlame
{
    // apps/dbc-tools/lib/mystic_enchants_w6/templar_of_flame.py
    enum Spells : uint32
    {
        SPELL_TEMPLAR_OF_FLAME_AURA = 227350,
        // The seventh seal type, Paladin::SealType::Fervor (W6 WP1; census-w6/WP1-REPORT.md "Shared pieces"). The
        // paladin seal tables in PaladinMechanics.cpp and Blade of Justice's echo table name these ids, so each must
        // stay a real spell row (spell_pal_seal_aura::Validate checks both passives of every type).
        SPELL_SEAL_OF_FERVOR                = 227351,   // the taught seal (counts as Seal of Righteousness 21084)
        SPELL_SEAL_OF_FERVOR_HIT            = 227352,   // its passive, auto-attack form (P bit)
        SPELL_SEAL_OF_FERVOR_HIT_NORMALIZED = 227353,   // its passive, ability form (P bit)
        SPELL_PRIMED_FERVOR                 = 227354,   // "Primed: Fervor" (spell_group 1211, one Primed at a time)
        SPELL_UNLEASH_FERVOR                = 227355,   // Judgement of Fervor, the direct Fire unleash (U bit)
        SPELL_UNLEASH_FERVOR_AOE            = 227356,   // Deliverance of Fervor, per target (U bit)
        SPELL_FERVOR_BURN                   = 227357,   // the burn over 3 s, cast with each unleash (U bit)
        SPELL_FERVOR_ECHO                   = 227358,   // Blade of Justice's echo while Seal of Fervor is up (P bit)
    };

    // Called by spell_pal_judgement_dispatch (spell_paladin_seals.cpp) once per Judgement or Deliverance that
    // consumed a Primed: Fervor, after the unleash and the burn were cast on every living target hit (`targets`;
    // `mainTarget` is the explicit target if it is among them, else the first, or null). Templar of Flame's spread
    // goes here (W6 WP2); it checks its own clause (MysticEnchants::IsClauseActive).
    void OnFervorUnleashed(Player* player, std::vector<Unit*> const& targets, Unit* mainTarget, uint8 stacks,
        bool aoe);
}

#endif
