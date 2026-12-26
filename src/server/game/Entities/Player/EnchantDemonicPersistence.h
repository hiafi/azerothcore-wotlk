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

#ifndef AZEROTHCORE_ENCHANT_DEMONIC_PERSISTENCE_H
#define AZEROTHCORE_ENCHANT_DEMONIC_PERSISTENCE_H

// Custom: classless enchants W3, Demonic Persistence
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 5, Demonic Persistence). The spells are
// apps/dbc-tools/source/world/mystic_enchants_demonic_persistence.py, the scripts
// src/server/scripts/Custom/custom_enchant_demonic_persistence.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantDemonicPersistenceTest.cpp).

#include "Define.h"

namespace MysticEnchants::DemonicPersistence
{
    // apps/dbc-tools/lib/mystic_enchants_w3/demonic_persistence.py
    enum Spells : uint32
    {
        SPELL_DEMONIC_PERSISTENCE_AURA = 226860,
    };
}

#endif
