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
#ifndef AZEROTHCORE_ENCHANT_AMP_ICE_LANCE_H
#define AZEROTHCORE_ENCHANT_AMP_ICE_LANCE_H

// Custom: classless enchants W2, Splintering Ice (the Ice Lance amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3b (Ice Lance)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_ice_lance.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_ice_lance.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantAmpIceLanceTest.cpp).

#include "Define.h"

namespace MysticEnchants::AmpIceLance
{
    // apps/dbc-tools/lib/mystic_enchants_w2/amp_ice_lance.py
    enum Spells : uint32
    {
        SPELL_AMP_ICE_LANCE_AURA = 226980,
        SPELL_SPLINTER           = 226981,  // the copy: family 0, not a helper of Ice Lance (OriginalOf is its own id)
        SPELL_ICE_LANCE          = 30455,   // single rank; a spell that counts as it (OriginalOf) splinters too
        SPELL_SHATTERING_COLD    = 200003,  // caster-scoped "frozen" debuff (MageMechanics.cpp)
        SPELL_GLYPH_OF_ICE_LANCE = 56377,   // x4 instead of x3 on a higher-level target
    };

    constexpr uint8 CLAUSE = 1;
    constexpr float SPLINTER_RADIUS = 8.0f;
    constexpr int32 COPY_PCT = 50;      // the splinter deals this much of the Lance's hit

    // ---- pure rules ----

    // A landed hit splinters when it is, or counts as, Ice Lance (`original` is OriginalOf of its id). The proc row
    // never sees a triggered cast, so the splinter itself (its own id, triggered) never splinters.
    constexpr bool Splinters(uint32 original)
    {
        return original == SPELL_ICE_LANCE;
    }

    // Ice Lance's frozen rule for the splinter, on the splinter's own target (MageMechanics.cpp Ice Lance): x3, x4 with
    // the Glyph of Ice Lance on a higher-level enemy. `frozen` is a real freeze or the caster's Shattering Cold on that
    // enemy; the caster's Fingers of Frost charge does not count (Mage::IsFrozenTarget's charge test would triple
    // every splinter while a charge is held, without spending it).
    constexpr float FrozenMultiplier(bool frozen, bool glyph, bool victimHigherLevel)
    {
        if (!frozen)
            return 1.0f;
        return glyph && victimHigherLevel ? 4.0f : 3.0f;
    }

    // The splinter's damage before its own frozen rule, taken modifiers and crit: COPY_PCT of the Lance's hit before
    // crit (`lanceHit`, done and taken bonuses in), without the Lance's own frozen multiplier (`lanceFrozenFactor`,
    // FrozenMultiplier for the Lance's target, 1 when it was not frozen) and without the Lance target's taken modifiers
    // (`takenFactor`, its SpellDamageBonusTaken of 10000 over 10000; 0 or less counts as 1). At least 1 for a hit that
    // dealt anything.
    constexpr int32 SplinterDamage(int32 lanceHit, float lanceFrozenFactor, float takenFactor = 1.0f)
    {
        if (lanceHit <= 0)
            return 0;
        float const unfrozen = lanceFrozenFactor > 1.0f ? float(lanceHit) / lanceFrozenFactor : float(lanceHit);
        float const untaken = takenFactor > 0.0f ? unfrozen / takenFactor : unfrozen;
        int32 const copy = int32(untaken * float(COPY_PCT) / 100.0f);
        return copy > 0 ? copy : 1;
    }
}

#endif
