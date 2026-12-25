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

#ifndef AZEROTHCORE_ENCHANT_AMP_WRATH_H
#define AZEROTHCORE_ENCHANT_AMP_WRATH_H

// Custom: classless enchants W1, Swarming Wrath (the Wrath amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3 (Wrath)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_wrath.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_wrath.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantAmpWrathTest.cpp).

#include "Define.h"

namespace MysticEnchants::AmpWrath
{
    // apps/dbc-tools/lib/mystic_enchants_w1/amp_wrath.py
    enum Spells : uint32
    {
        SPELL_AMP_WRATH_AURA     = 226950,
        SPELL_WRATH              = 5176,
        SPELL_INSECT_SWARM       = 5570,    // Plague 226341 counts as it (OriginalOf)
        SPELL_INSECT_SWARM_COPY  = 200352,  // Swarming Rot's copy; Plague's copy 226342 counts as it
    };

    constexpr uint8 CLAUSE = 1;

    constexpr int32 EXTEND_MS = 2000;
    constexpr int32 CAP_MS = 6000;

    // ---- pure rules ----

    // How much a Wrath crit lengthens a swarm whose maximum duration is `maxDuration`, `baseMaxDuration` being the one
    // it was applied with (Aura::CalcMaxDuration: spell modifiers included). A new application resets the maximum, so
    // the cap is per application.
    constexpr int32 ExtensionMs(int32 maxDuration, int32 baseMaxDuration)
    {
        if (maxDuration <= 0 || baseMaxDuration <= 0)
            return 0;

        int32 const room = baseMaxDuration + CAP_MS - maxDuration;
        return room <= 0 ? 0 : (room < EXTEND_MS ? room : EXTEND_MS);
    }
}

#endif
