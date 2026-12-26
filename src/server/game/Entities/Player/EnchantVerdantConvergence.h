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

#ifndef AZEROTHCORE_ENCHANT_VERDANT_CONVERGENCE_H
#define AZEROTHCORE_ENCHANT_VERDANT_CONVERGENCE_H

// Custom: classless enchants W2, Verdant Convergence
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 4, Verdant Convergence). The spells are
// apps/dbc-tools/source/world/mystic_enchants_verdant_convergence.py, the scripts
// src/server/scripts/Custom/custom_enchant_verdant_convergence.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantVerdantConvergenceTest.cpp).

#include "Define.h"

class Player;

namespace MysticEnchants::VerdantConvergence
{
    // apps/dbc-tools/lib/mystic_enchants_w2/verdant_convergence.py
    enum Spells : uint32
    {
        SPELL_VERDANT_CONVERGENCE_AURA  = 226620,   // the slotted enchant; its removal takes Dawn away
        SPELL_VERDANT_CONVERGENCE_SOLAR = 226621,   // clause 1's aura: Earth Shock hits trigger Solar Eclipse
        SPELL_SUNBURST                  = 226622,   // taught: the burst, its splash and its DoT
        SPELL_VERDANT_CONVERGENCE_DAWN  = 226623,   // clause 3's aura: the clock that grants Dawn during Lunar Eclipse
        SPELL_DAWN                      = 226624,   // the charges: each makes one Sunburst instant with no cooldown
        SPELL_EARTH_SHOCK               = 8042,     // the player's (first rank)
    };

    // The clauses, 1-based (MysticEnchants::IsClauseActive).
    constexpr uint8 CLAUSE_SOLAR = 1;
    constexpr uint8 CLAUSE_SUNBURST = 2;
    constexpr uint8 CLAUSE_DAWN = 3;

    constexpr uint32 DAWN_INTERVAL_MS = 4000;   // one Dawn per 4 s of Lunar Eclipse
    constexpr uint8 DAWN_MAX = 3;               // held at most
    constexpr uint32 SPLASH_TARGETS = 4;        // Sunburst's EFFECT_1: enemies near the target, the target not counted

    // ---- pure rules ----

    // How long an aura has been up, from its full and its remaining duration in ms. 0 for a permanent aura or a
    // remaining time out of range.
    constexpr uint32 ElapsedMs(int32 maxDuration, int32 remaining)
    {
        return maxDuration > 0 && remaining >= 0 && remaining <= maxDuration ? uint32(maxDuration - remaining) : 0;
    }

    // The Dawns a Lunar Eclipse up for `lunarElapsedMs` still owes, after `grantedThisLunar` given during it: one per
    // full DAWN_INTERVAL_MS (at 4, 8 and 12 s of a 15 s Lunar). The cap on held charges is DawnChargesAfter's.
    constexpr uint8 DawnsDue(uint32 lunarElapsedMs, uint8 grantedThisLunar)
    {
        uint32 const earned = lunarElapsedMs / DAWN_INTERVAL_MS;
        return earned > grantedThisLunar ? uint8(earned - grantedThisLunar) : 0;
    }

    // Charges held after `gained` more on top of `current`, up to DAWN_MAX.
    constexpr uint8 DawnChargesAfter(uint8 current, uint8 gained)
    {
        uint32 const total = uint32(current) + gained;
        return total < DAWN_MAX ? uint8(total) : DAWN_MAX;
    }

    // ---- the player side (EnchantVerdantConvergence.cpp) ----

    // Gives `count` Dawns: refreshes the charges' duration and adds to them, up to DAWN_MAX.
    void GrantDawn(Player* player, uint8 count);

    // Dawn came on: a Sunburst cooldown its own last hard cast started is set aside and cleared, on the client too.
    // Another entry (a school lockout) is left alone.
    void HoldCooldown(Player* player);

    // Dawn went (last charge spent, expired, death, unslot, logout): the set-aside cooldown comes back if time is left.
    void RestoreCooldown(Player* player);

    // After any Sunburst cast: a cooldown it started is noted as Sunburst's own; with none (a Dawn cast), the client's
    // cooldown is set to the server's once the global cooldown is over.
    void OnSunburstCast(Player* player);
}

#endif
