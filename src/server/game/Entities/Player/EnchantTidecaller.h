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

#ifndef AZEROTHCORE_ENCHANT_TIDECALLER_H
#define AZEROTHCORE_ENCHANT_TIDECALLER_H

// Custom: classless enchants W9, Tidecaller (shaman and druid epic)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 5). The spells are
// apps/dbc-tools/source/world/mystic_enchants_tidecaller.py, the scripts
// src/server/scripts/Custom/custom_enchant_tidecaller.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantTidecallerTest.cpp).

#include "Define.h"
#include <algorithm>

class Player;
class SpellInfo;
class Unit;

namespace MysticEnchants::Tidecaller
{
    // apps/dbc-tools/lib/mystic_enchants_w9/tidecaller.py
    enum Spells : uint32
    {
        SPELL_TIDECALLER_AURA         = 228060, // clause 1: Healing Rain's pulses
        SPELL_TIDECALLER_TICKS        = 228061, // clause 2's own aura: the ticks that extend the rain
        SPELL_TIDECALLER_WAVE         = 228062, // clause 3's own aura: Healing Wave's critical strikes
        SPELL_TIDECALLER_REJUVENATION = 228063, // clause 4's own aura: Rejuvenation casts
        SPELL_TIDECALLERS_BOON        = 228064, // on an ally, EFFECT_0 = percent for all its stacks
        SPELL_TIDECALLERS_GIFT        = 228065, // on the player, the same
    };

    constexpr uint8 CLAUSE_BOON        = 1;
    constexpr uint8 CLAUSE_EXTEND      = 2;
    constexpr uint8 CLAUSE_GIFT        = 3;
    constexpr uint8 CLAUSE_TIDAL_WAVES = 4;

    constexpr int32 EXTEND_MS = 1000;
    constexpr int32 EXTEND_LIMIT_MS = 6000;     // per cast of Healing Rain
    constexpr uint8 TIDAL_WAVES_CHARGES = 1;

    // ---- pure rules ----

    // A tick of `heal` raised by both buffs' percents, which multiply (one is healing taken, one healing done).
    constexpr uint32 RaisedTick(uint32 heal, int32 boonPct, int32 giftPct)
    {
        uint64 const raised = uint64(heal) * uint64(100 + std::max(boonPct, 0)) * uint64(100 + std::max(giftPct, 0));
        return uint32(std::min<uint64>(raised / 10000, 0x7FFFFFFF));
    }

    // ---- the world side (EnchantTidecaller.cpp) ----

    // One stack of the Boon on `ally`, one of the Gift on the player. The caller checks the clause.
    void GrantBoon(Player* player, Unit* ally);
    void GrantGift(Player* player);

    // Raises one tick of `healer`'s Nature heal over time on `target`. Every other tick, a damage tick included, is
    // left alone. A Boon that outlives the enchant does nothing: each buff counts only while its clause is active.
    void ModifyTick(Unit const* target, Unit const* healer, uint32& heal, SpellInfo const* spellInfo);

    // Takes the charges the enchant gave from a player without the Tidal Waves talent.
    void ClearTidalWaves(Player* player);
}

#endif
