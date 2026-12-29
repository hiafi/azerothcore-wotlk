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

#ifndef AZEROTHCORE_ENCHANT_HOLY_RADIANCE_H
#define AZEROTHCORE_ENCHANT_HOLY_RADIANCE_H

// Custom: classless enchants W8, Holy Radiance (priest epic)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 5). The spells are
// apps/dbc-tools/source/world/mystic_enchants_holy_radiance.py, the scripts
// src/server/scripts/Custom/custom_enchant_holy_radiance.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantHolyRadianceTest.cpp).

//
// Renew is no single-target aura, so nothing lists a priest's Renews. While the enchant is on, the priest keeps the
// guids of the units it put Renew on; the heal walks that list and drops whoever no longer has it.

#include "Define.h"
#include <algorithm>

class Unit;

namespace MysticEnchants::HolyRadiance
{
    // The clauses (1-based, the order of the definitions).
    enum Clauses : uint8
    {
        CLAUSE_SPREAD   = 1,    // Greater Heal and Flash Heal also heal the other allies with Renew
        CLAUSE_COST     = 2,    // Renew costs less: data only (SPELL_HOLY_RADIANCE_COST)
        CLAUSE_PENANCE  = 3,    // Penance's first heal bolt consumes Renew
    };

    // apps/dbc-tools/lib/mystic_enchants_w8/holy_radiance.py and the priest spells the enchant reads
    enum Spells : uint32
    {
        SPELL_HOLY_RADIANCE_AURA    = 227880,   // EFFECT_0 = Greater Heal's percent, EFFECT_1 = Flash Heal's
        SPELL_HOLY_RADIANCE_HEAL    = 227881,   // names the heal in the combat log, never cast
        SPELL_HOLY_RADIANCE_COST    = 227882,   // the clause aura of CLAUSE_COST
        SPELL_RENEW                 = 139,
        SPELL_GREATER_HEAL          = 2060,
        SPELL_FLASH_HEAL            = 2061,
        SPELL_PENANCE_HEAL_BOLT     = 47750,    // not Empowered Penance's extra bolts, another spell
    };

    // How far from the priest an ally with Renew is healed (Renew's own range), and how far the slotted enchant looks
    // for Renews that are already up.
    constexpr float HEAL_RANGE = 40.0f;
    constexpr float SEED_RANGE = 100.0f;

    // ---- pure rules ----

    constexpr bool IsSpreadingHeal(uint32 original)
    {
        return original == SPELL_GREATER_HEAL || original == SPELL_FLASH_HEAL;
    }

    // The bolt that consumes Renew: the first of a Penance (`tick` counts from 1).
    constexpr bool ConsumesRenew(uint32 original, uint32 tick)
    {
        return original == SPELL_PENANCE_HEAL_BOLT && tick == 1;
    }

    // `pct` percent of `heal`, rounded down.
    constexpr uint32 Share(uint32 heal, int32 pct)
    {
        return pct > 0 ? uint32(std::min<uint64>(uint64(heal) * uint64(pct) / 100, 0x7FFFFFFF)) : 0;
    }

    // What a Renew of `perTick` still owes after `ticksDone` ticks. Haste shortens the interval, not the duration, and
    // the last tick pays the part of a tick that is left over (AuraEffect::GetFinalTickBonusMultiplier), so that part
    // counts too. 0 once the last tick is done.
    constexpr uint32 RenewRest(int32 perTick, int32 maxDurationMs, int32 intervalMs, uint32 ticksDone)
    {
        if (perTick <= 0 || maxDurationMs <= 0 || intervalMs <= 0 || int64(ticksDone) >= maxDurationMs / intervalMs)
            return 0;

        int64 const leftMs = int64(maxDurationMs) - int64(ticksDone) * intervalMs;
        return uint32(std::min<int64>(int64(perTick) * leftMs / intervalMs, 0x7FFFFFFF));
    }

    // ---- the world side (EnchantHolyRadiance.cpp) ----

    // `caster`'s Renew landed on or was renewed on `target`. Nothing without the enchant.
    void TrackRenew(Unit* caster, Unit* target);

    // The enchant went on: lists the Renews that are already up on `priest` and around it. A Renew further away than
    // SEED_RANGE joins when it is cast again.
    void SeedRenews(Unit* priest);

    // The enchant went off.
    void ForgetRenews(Unit* priest);

    // Heals every hurt ally in range with `priest`'s Renew, except `healed`, for `amount`.
    void HealRenewed(Unit* priest, Unit const* healed, uint32 amount);

    // Takes `priest`'s Renew off `ally` and heals it for what the Renew still owed.
    void ConsumeRenew(Unit* priest, Unit* ally);
}

#endif
