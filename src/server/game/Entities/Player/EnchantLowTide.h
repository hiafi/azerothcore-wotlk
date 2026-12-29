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

#ifndef AZEROTHCORE_ENCHANT_LOW_TIDE_H
#define AZEROTHCORE_ENCHANT_LOW_TIDE_H

// Custom: classless enchants W9, Low Tide (shaman epic)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 5). The spells are
// apps/dbc-tools/source/world/mystic_enchants_low_tide.py, the scripts
// src/server/scripts/Custom/custom_enchant_low_tide.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantLowTideTest.cpp).

#include "Define.h"

class Player;
class SpellInfo;
class Unit;

namespace MysticEnchants::LowTide
{
    // apps/dbc-tools/lib/mystic_enchants_w9/low_tide.py
    enum Spells : uint32
    {
        SPELL_LOW_TIDE_AURA = 228000,   // the slotted enchant; its proc row sees Healing Wave and Riptide criticals
        SPELL_HEALING_WAVE  = 331,
        SPELL_RIPTIDE       = 61295,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_CRIT         = 1,    // Nature heals on allies with your Riptide
        CLAUSE_SPREAD       = 2,    // Healing Wave criticals spread Riptide
        CLAUSE_EXTENSION    = 3,    // Riptide tick criticals lengthen it
    };

    constexpr float CRIT_PCT = 20.0f;
    constexpr float SPREAD_RANGE = 20.0f;
    constexpr uint32 SPREAD_CANDIDATES = 40;    // the most injured one may be out of the player's reach or sight
    constexpr int32 EXTENSION_MS = 1000;
    constexpr int32 EXTENSION_LIMIT_MS = 6000;

    // What a critical heal of the player does.
    enum class CritEffect : uint8
    {
        None,
        Spread,
        Extend,
    };

    // ---- pure rules ----

    // Healing Wave's hit spreads, Riptide's tick lengthens; Riptide's own direct heal does neither. `originalSpellId`
    // is after OriginalOf.
    constexpr CritEffect EffectOf(uint32 originalSpellId, bool isTick)
    {
        if (isTick)
            return originalSpellId == SPELL_RIPTIDE ? CritEffect::Extend : CritEffect::None;

        return originalSpellId == SPELL_HEALING_WAVE ? CritEffect::Spread : CritEffect::None;
    }

    // Whether the target counts as one with the player's Riptide. Riptide's own heal over time always does: its
    // critical chance is taken before its aura is on the target. Its direct heal needs a Riptide that is already there.
    constexpr bool CountsAsRiptideTarget(bool hasRiptide, bool isRiptide, bool isHealOverTime)
    {
        return hasRiptide || (isRiptide && isHealOverTime);
    }

    // ---- the world side (EnchantLowTide.cpp) ----

    // Unit::SpellTakenCritChance, for every spell with a caster: adds the critical chance for a Nature heal of `caster`
    // on `target`. `isHealOverTime` is that function's skipEffectCheck: the snapshot of an aura, not a direct heal.
    void ApplyCritTaken(Unit const* target, Unit const* caster, SpellInfo const* spellInfo, bool isHealOverTime,
        float& critChance);

    // A Healing Wave critical on `healed`: Riptide on the most injured ally near it without one, `healed` included.
    // Triggered: no cost, no cooldown, and none of Riptide's other effects.
    void SpreadRiptide(Player* player, Unit* healed);

    // A critical tick of `player`'s Riptide on `target`.
    void ExtendRiptide(Player* player, Unit* target);
}

#endif
