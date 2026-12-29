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

#ifndef AZEROTHCORE_ENCHANT_GROVE_RANGER_H
#define AZEROTHCORE_ENCHANT_GROVE_RANGER_H

// Custom: classless enchants W8, Grove Ranger (Hunter x Restoration Druid)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_grove_ranger.py, the scripts
// src/server/scripts/Custom/custom_enchant_grove_ranger.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantGroveRangerTest.cpp).

#include "Define.h"
#include <algorithm>

class Player;
class Unit;

namespace MysticEnchants::GroveRanger
{
    // The clauses (1-based, the order of the definitions).
    enum Clauses : uint8
    {
        CLAUSE_RANGED_POWER     = 1,    // ranged attack power from Agility
        CLAUSE_HEALING_POWER    = 2,    // healing power from Agility, with Spirit Focus
        CLAUSE_BLOOMING_SHOT    = 3,
        CLAUSE_MEDICINAL_STING  = 4,
    };

    // apps/dbc-tools/lib/mystic_enchants_w8/grove_ranger.py
    enum Spells : uint32
    {
        // The percents: EFFECT_0 the sting's heal, EFFECT_1 Grove Medicine per second, EFFECT_2 Blooming Shot's bonus.
        SPELL_GROVE_RANGER_AURA     = 227840,
        SPELL_RANGED_POWER          = 227841,   // clause 1's aura
        SPELL_HEALING_POWER         = 227842,   // clause 2's aura, on only with Spirit Focus
        SPELL_BLOOMING_SHOT         = 227843,   // taught
        SPELL_BLOOMING_SHOT_HEAL    = 227844,   // EFFECT_0 the heal, EFFECT_1 the bonus percent it is cast with
        SPELL_MEDICINAL_STING       = 227845,   // taught: a damage over time on one enemy
        SPELL_MEDICINAL_STING_HEAL  = 227846,   // names the sting's heal in the combat log, never cast
        SPELL_GROVE_MEDICINE        = 227847,   // the heal over time
        SPELL_HEALING_TOUCH         = 5185,
        SPELL_REGROWTH              = 8936,
    };

    constexpr uint32 BLOOMING_BONUS_AFTER_MS = 5000;    // [start] since the last Blooming Shot
    constexpr uint32 STING_ALLIES = 5;                  // [start]
    constexpr uint32 GROVE_MEDICINE_SECONDS = 6;

    // Whether a Blooming Shot cast at `nowMs` is stronger. The first one always is. Survives the clock's wrap.
    constexpr bool IsBloomingBonus(bool castBefore, uint32 lastCastMs, uint32 nowMs)
    {
        return !castBefore || nowMs - lastCastMs >= BLOOMING_BONUS_AFTER_MS;
    }

    // What one Grove Medicine heals for in all: `pct` percent of the tick's damage, at least 1, every second.
    constexpr uint32 GroveMedicineTotal(uint32 damage, int32 pct)
    {
        if (!damage || pct <= 0)
            return 0;

        uint64 const perSecond = std::max<uint64>(uint64(damage) * uint64(pct) / 100, 1);
        return uint32(std::min<uint64>(perSecond * GROVE_MEDICINE_SECONDS, 0x7FFFFFFF));
    }

    // ---- the world side (EnchantGroveRanger.cpp) ----

    // Notes a Blooming Shot cast now. Returns its bonus percent: the enchant's, or 0 too soon after the last one.
    int32 OnBloomingShotCast(Player* player);

    // A Medicinal Sting tick of `damage` on `target`: heals the allies near it and gives them Grove Medicine.
    void OnStingTick(Unit* player, Unit* target, uint32 damage, int32 healPct, int32 medicinePct);

    // Takes `player`'s Medicinal Sting off its target.
    void RemoveSting(Unit* player);

    // `spellId` was learned or forgotten: the auras of clauses 1 and 2 turn on or off with Healing Touch
    // and Regrowth.
    void OnSpellsChanged(Player* player, uint32 spellId);
}

#endif
