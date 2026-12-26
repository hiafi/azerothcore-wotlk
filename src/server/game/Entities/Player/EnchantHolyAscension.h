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

#ifndef AZEROTHCORE_ENCHANT_HOLY_ASCENSION_H
#define AZEROTHCORE_ENCHANT_HOLY_ASCENSION_H

// Custom: classless enchants W3, Holy Ascension (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 4, Holy Ascension). The spells are apps/dbc-tools/source/world/mystic_enchants_holy_ascension.py, the scripts
// src/server/scripts/Custom/custom_enchant_holy_ascension.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantHolyAscensionTest.cpp).

#include "Define.h"
#include <algorithm>
#include <cstddef>

class SpellInfo;
class Unit;

namespace MysticEnchants::HolyAscension
{
    // apps/dbc-tools/lib/mystic_enchants_w3/holy_ascension.py
    enum Spells : uint32
    {
        SPELL_HOLY_ASCENSION_AURA   = 226820,   // the slotted enchant; its proc row is every finished Holy cast
        SPELL_HOLY_ASCENSION_BUFF   = 226821,   // EFFECT_0 the Exorcism part, EFFECT_1 the Holy Shock part
        SPELL_ASCENDED_WAVE         = 226822,   // the Exorcism part's wave; effect 2's value = its damage
        SPELL_LIGHT_OF_THE_ASCENDED = 226823,   // the next Smite deals more
        SPELL_HOLY_FIRE             = 14914,
        SPELL_EXORCISM              = 879,
        SPELL_HOLY_SHOCK            = 20473,    // the player's cast; it casts 25912 (triggered) at an enemy
        SPELL_HOLY_SHOCK_DAMAGE     = 25912,    // Holy Shock 20473 casts it at an enemy (25914 at an ally)
        SPELL_SMITE                 = 585,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_EXORCISM   = 1,  // Holy Fire grants Holy Ascension; its Exorcism part
        CLAUSE_HOLY_SHOCK = 2,  // its Holy Shock part
        CLAUSE_LIGHT      = 3,  // a spent part grants Light of the Ascended for the next Smite
    };

    // The buff's effect that holds each part (its amount; 0 = spent or never given).
    constexpr uint8 PART_EXORCISM = 0;
    constexpr uint8 PART_HOLY_SHOCK = 1;

    constexpr int32 EXORCISM_BONUS_PCT = 30;    // in the data too: 226821 EFFECT_0
    constexpr int32 HOLY_SHOCK_PART = 100;      // 226821 EFFECT_1
    constexpr int32 WAVE_PCT = 50;              // of the Exorcism's hit
    constexpr std::size_t WAVE_TARGETS = 5;
    constexpr float WAVE_RADIUS = 8.0f;
    constexpr int32 LIGHT_BONUS_PCT = 40;       // in the data too: 226823 EFFECT_0
    constexpr float GUARANTEED_CRIT_CHANCE = 100.0f;

    // ---- pure rules ----

    // Whether a finished cast of `original` (OriginalOf of its id) grants Holy Ascension.
    constexpr bool Grants(uint32 original)
    {
        return original == SPELL_HOLY_FIRE;
    }

    // A part's amount at the grant: its full value while its clause is active, else 0 (never given).
    constexpr int32 PartAmount(bool clauseActive, int32 full)
    {
        return clauseActive ? full : 0;
    }

    // Whether the buff is used up: neither part is left.
    constexpr bool IsUsedUp(int32 exorcismPart, int32 holyShockPart)
    {
        return exorcismPart <= 0 && holyShockPart <= 0;
    }

    // A hit raised by `pct` percent.
    constexpr int32 Raised(int32 damage, int32 pct)
    {
        return damage <= 0 ? 0 : int32(int64(damage) * (100 + pct) / 100);
    }

    // The wave's damage from the Exorcism's raised hit and its target's taken factor (the hit divided by it, so each
    // wave target applies only its own taken modifiers, as Radiant Exorcism's cleave does). A factor of 0 or less
    // counts as 1.
    constexpr int32 WaveDamage(int32 raisedHit, float takenFactor)
    {
        float const factor = takenFactor > 0.0f ? takenFactor : 1.0f;
        return raisedHit <= 0 ? 0 : int32(float(raisedHit) / factor * float(WAVE_PCT) / 100.0f);
    }

    // Whether a crit roll with the spell `original` (OriginalOf of its id) is forced: it is the damaging Holy Shock,
    // rolled by a real Holy Shock's own 25912 cast (`realShock`: not Divine Toll's Shocks, which roll their crit with
    // 25912's SpellInfo outside any 25912 cast), while the Holy Shock part is up and clause 2 is active.
    constexpr bool ForcesCrit(uint32 original, bool realShock, int32 holyShockPart, bool clauseActive)
    {
        return original == SPELL_HOLY_SHOCK_DAMAGE && realShock && holyShockPart > 0 && clauseActive;
    }

    // How many of the `found` enemies near the Exorcism's target the wave hits.
    constexpr std::size_t WaveCount(std::size_t found)
    {
        return std::min(found, WAVE_TARGETS);
    }

    // ---- the world side (EnchantHolyAscension.cpp) ----

    // A Holy Fire cast of `caster`: a fresh Holy Ascension with the parts whose clauses are active (none: no buff).
    void Grant(Unit* caster);

    // The amount of `caster`'s part `part` (PART_*) of Holy Ascension, or 0.
    int32 PartOf(Unit const* caster, uint8 part);

    // `caster` spent the part `part`: it goes to 0, the buff goes once both are 0, and Light of the Ascended comes
    // fresh (clause 3).
    void SpendPart(Unit* caster, uint8 part);

    // Unit::SpellDoneCritChance: the damaging Holy Shock always crits while its part is up and clause 2 is active, but
    // only inside a real Holy Shock's 25912 cast (ForcesCrit).
    void ApplyCritChance(Unit const* caster, SpellInfo const* spellInfo, float& critChance);

    // spell_custom_holy_ascension_holy_shock: `caster`'s 25912 cast from a player-cast Holy Shock runs from its
    // OnCast to its AfterCast (its crit is rolled at launch, in between); null ends it. One per thread, as the map
    // updates run.
    void SetRealShock(Unit const* caster);

    // The enchant came off: both buffs go.
    void Clear(Unit* unit);
}

#endif
