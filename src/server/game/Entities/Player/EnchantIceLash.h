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

#ifndef AZEROTHCORE_ENCHANT_ICE_LASH_H
#define AZEROTHCORE_ENCHANT_ICE_LASH_H

// Custom: classless enchants P1, Ice Lash (.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md). The
// spells are apps/dbc-tools/source/world/mystic_enchants_ice_lash.py, the scripts
// src/server/scripts/Custom/custom_enchant_ice_lash.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantIceLashTest.cpp).

#include "Define.h"
#include <algorithm>

class Player;
class SpellInfo;
class Unit;

namespace MysticEnchants::IceLash
{
    // apps/dbc-tools/lib/mystic_enchants_p1/ice_lash.py
    enum Spells : uint32
    {
        SPELL_ICE_LASH_AURA     = 226360,   // EFFECT_0: the percent more damage under Frostbrand
        SPELL_ICE_LASH          = 226361,   // taught: Lava Lash as Frost
        SPELL_FINGERS_OF_FROST  = 74396,    // the charges (2, 15 s)
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_ICE_LASH         = 1,    // teaches Ice Lash, stronger under Frostbrand
        CLAUSE_FINGERS_OF_FROST = 2,    // with a charge: always crits and refills the charges
    };

    constexpr float GUARANTEED_CRIT_CHANCE = 100.0f;

    // Ice Lash's damage under the active imbue: `bonusPct` percent more under Frostbrand. A negative bonus counts as 0.
    constexpr int32 HitDamage(int32 damage, bool frostbrand, int32 bonusPct)
    {
        if (!frostbrand || damage <= 0)
            return damage;

        return int32(int64(damage) * (100 + std::max(bonusPct, 0)) / 100);
    }

    // The Fingers of Frost half works for `caster` now: clause 2 is usable and a charge is up.
    bool HasFingersOfFrost(Unit const* caster);

    // Unit::SpellDoneCritChance, last: Ice Lash with a Fingers of Frost charge always crits.
    void ApplyCritChance(Unit const* caster, SpellInfo const* spellInfo, float& critChance);

    // Volcanic Eruption reset Lava Lash's cooldown: Ice Lash counts as Lava Lash, so its own cooldown goes too.
    void OnLavaLashReset(Player* player);
}

#endif
