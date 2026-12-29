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

#ifndef AZEROTHCORE_ENCHANT_DOMINANT_WORD_SHIELD_H
#define AZEROTHCORE_ENCHANT_DOMINANT_WORD_SHIELD_H

// Custom: classless enchants W8, Dominant Word: Shield (priest epic)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 5). The spells are
// apps/dbc-tools/source/world/mystic_enchants_dominant_word_shield.py, the scripts
// src/server/scripts/Custom/custom_enchant_dominant_word_shield.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantDominantWordShieldTest.cpp).

#include "Define.h"
#include <algorithm>

class Player;
class Unit;

namespace MysticEnchants::DominantWordShield
{
    // The clauses (1-based, the order of the definitions).
    enum Clauses : uint8
    {
        CLAUSE_SHIELD   = 1,    // the large, short shield on a hurt target, and its shorter cooldown
        CLAUSE_RAPTURE  = 2,    // Rapture restores more mana
    };

    // apps/dbc-tools/lib/mystic_enchants_w8/dominant_word_shield.py
    enum Spells : uint32
    {
        // EFFECT_0 = the absorb, EFFECT_1 = the health the target must be below, EFFECT_2 = Rapture's mana, percents
        SPELL_DOMINANT_WORD_SHIELD_AURA = 227900,
        SPELL_POWER_WORD_SHIELD         = 17,   // not Greater Power Word: Shield 200155, which shares its script
    };

    constexpr int32 SHIELD_DURATION_MS = 5000;
    constexpr uint32 COOLDOWN_CUT_MS = 1000;

    // ---- pure rules ----

    // `pct` percent of `amount`, rounded down. Nothing below 100: the enchant only ever adds.
    constexpr int32 Raised(int32 amount, int32 pct)
    {
        return amount > 0 && pct > 100 ? int32(std::min<int64>(int64(amount) * pct / 100, 0x7FFFFFFF)) : amount;
    }

    constexpr bool IsShieldSpell(uint32 spellId)
    {
        return spellId == SPELL_POWER_WORD_SHIELD;
    }

    // ---- the world side (EnchantDominantWordShield.cpp) ----

    // Whether the shield `spellId` that `caster` puts on `target` now is the large one.
    bool Applies(Unit const* caster, Unit const* target, uint32 spellId);

    // spell_priest.cpp: the absorb of that shield, `amount` itself when it is not the large one.
    int32 Absorb(Unit const* caster, Unit const* target, uint32 spellId, int32 amount);

    // spell_priest.cpp: the mana Rapture gives, to the priest or to the shielded target.
    int32 RaptureMana(Unit const* caster, int32 mana);

    // A cast of the large shield takes COOLDOWN_CUT_MS off the cooldown it just started.
    void CutCooldown(Player* priest);
}

#endif
