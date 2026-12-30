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

#ifndef AZEROTHCORE_ENCHANT_FORBIDDEN_TECHNIQUE_H
#define AZEROTHCORE_ENCHANT_FORBIDDEN_TECHNIQUE_H

// Custom: classless enchants W10, Forbidden Technique (Subtlety x hunter shots)
// (.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_forbidden_technique.py, the scripts
// src/server/scripts/Custom/custom_enchant_forbidden_technique.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantForbiddenTechniqueTest.cpp).

#include "Define.h"

namespace MysticEnchants::ForbiddenTechnique
{
    // apps/dbc-tools/lib/mystic_enchants_w10/forbidden_technique.py
    enum Spells : uint32
    {
        SPELL_FORBIDDEN_TECHNIQUE_AURA = 228200,
    };

    // The clauses, 1-based (IsClauseActive).
    enum Clauses : uint8
    {
        CLAUSE_TECHNIQUE = 1,    // the shot, the Dance and the way back
    };
}

#endif
