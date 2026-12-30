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

#ifndef AZEROTHCORE_ENCHANT_SERPENT_FORM_H
#define AZEROTHCORE_ENCHANT_SERPENT_FORM_H

// Custom: classless enchants W11, Serpent Form (Cat x Assassination)
// (.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_serpent_form.py, the scripts
// src/server/scripts/Custom/custom_enchant_serpent_form.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantSerpentFormTest.cpp).

#include "Define.h"

namespace MysticEnchants::SerpentForm
{
    // apps/dbc-tools/lib/mystic_enchants_w11/serpent_form.py
    enum Spells : uint32
    {
        SPELL_SERPENT_FORM_AURA = 228260,
        SPELL_SERPENT_FORM      = 228261,   // the form: Cat Form with another look (EnchantFormGate.h)
    };

    // The clauses, 1-based (IsClauseActive).
    enum Clauses : uint8
    {
        CLAUSE_FORM = 1,    // the form, its poisons and its four abilities
    };
}

#endif
