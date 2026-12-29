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

#ifndef AZEROTHCORE_ENCHANT_VAMPIRE_LORD_H
#define AZEROTHCORE_ENCHANT_VAMPIRE_LORD_H

// Custom: classless enchants W8, Vampire Lord (Shadow casters x Holy Paladin)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_vampire_lord.py, the scripts
// src/server/scripts/Custom/custom_enchant_vampire_lord.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantVampireLordTest.cpp).

#include "Define.h"

class ProcEventInfo;
class Unit;

namespace MysticEnchants::VampireLord
{
    // The clauses (1-based, the order of the definitions).
    enum Clauses : uint8
    {
        CLAUSE_LEECH    = 1,    // single-target Shadow spell damage heals the player and nearby allies
        CLAUSE_BEACON   = 2,    // Shadow Bolt damage also heals the Beacon of Shadow
    };

    // apps/dbc-tools/lib/mystic_enchants_w8/vampire_lord.py
    enum Spells : uint32
    {
        SPELL_VAMPIRE_LORD_AURA     = 227820,   // the percents: EFFECT_0 direct, EFFECT_1 periodic, EFFECT_2 Beacon
        SPELL_VAMPIRE_LORD_HEAL     = 227821,   // names the leech in the combat log, never cast
        SPELL_BEACON_OF_SHADOW      = 227822,   // taught: a dummy aura on one ally
        SPELL_BEACON_OF_SHADOW_HEAL = 227823,   // names the Beacon's heal in the combat log, never cast
        SPELL_SHADOW_BOLT           = 686,
        SPELL_SEED_OF_CORRUPTION    = 27243,    // an area spell by decision 8: its own ticks do not count either
    };

    constexpr uint32 SHADOW_SCHOOL_BIT = 0x20;  // SPELL_SCHOOL_MASK_SHADOW
    constexpr uint32 LEECH_ALLIES = 4;          // [start] besides the player
    constexpr float BEACON_HEAL_RANGE = 60.0f;  // Beacon of Light's

    // How a damage event heals.
    enum class LeechRate : uint8
    {
        None,       // it does not count
        Direct,
        Periodic,   // damage over time and every tick of a channel
    };

    // What decision 8 asks of one damage event. The "parent" is the spell whose aura triggered the hit: Mind Flay's
    // channel for its damage helper, Death and Decay's area for its tick.
    struct DamageSource
    {
        uint32 schoolMask = 0;
        bool magicClass = false;        // the spell's damage class is magic (not melee, ranged or none)
        bool area = false;              // SpellInfo::IsAffectingArea, or Seed of Corruption
        bool periodic = false;          // a damage over time or leech tick
        bool parentArea = false;
        bool parentChanneled = false;
    };

    constexpr LeechRate RateOf(DamageSource const& source)
    {
        if (!(source.schoolMask & SHADOW_SCHOOL_BIT) || !source.magicClass || source.area || source.parentArea)
            return LeechRate::None;

        return source.periodic || source.parentChanneled ? LeechRate::Periodic : LeechRate::Direct;
    }

    // ---- the world side (EnchantVampireLord.cpp) ----

    // The rate of the damage in `eventInfo`; None without damage or when the player hit itself.
    LeechRate EventRate(Unit const* player, ProcEventInfo const& eventInfo);

    // Heals `player` for `pct` percent of `damage`, and the LEECH_ALLIES most injured allies near it for as much each.
    // The player has its own share, so four others never push it out.
    void Leech(Unit* player, uint32 damage, int32 pct);

    // The ally with `player`'s Beacon of Shadow, or nullptr.
    Unit* FindBeacon(Unit* player);

    // Heals the Beacon for `pct` percent of `damage`, if it is injured and in range.
    void HealBeacon(Unit* player, uint32 damage, int32 pct);

    // Takes `player`'s Beacon of Shadow off its ally.
    void RemoveBeacon(Unit* player);
}

#endif
