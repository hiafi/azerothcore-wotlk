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

#ifndef AZEROTHCORE_ENCHANT_HOT_STREAK_H
#define AZEROTHCORE_ENCHANT_HOT_STREAK_H

// Custom: classless enchants W1, the one way into Hot Streak
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md sections 3 to 5). The talent's own proc
// (spell_mage_hot_streak, row -44445: Fireball, Fire Blast, Scorch and Frostfire Bolt, mage spells only) and the
// enchants that let another spell count (Hot Hands: Pyroblast, Consumed by Fire: Soul Fire, Controlled Burn:
// Conflagrate) all run the same rule here: a crit shows Heating Up, a second crit in a row turns it into Hot Streak,
// a hit that does not crit clears Heating Up. While Warden of Demonreach is slotted, neither can be gained. The pure
// rule is unit tested (src/test/server/game/Entities/EnchantHotStreakTest.cpp).

#include "Define.h"

class AuraEffect;
class Unit;

namespace MysticEnchants::HotStreak
{
    enum Spells : uint32
    {
        SPELL_HOT_STREAK_R1     = 44445,    // the talent (Fire row 8); its EFFECT_0 is the proc's trigger aura
        SPELL_HOT_STREAK_R2     = 44446,
        SPELL_HOT_STREAK_R3     = 44448,
        SPELL_HEATING_UP        = 200044,   // the first crit (Stage HU), 10 s
        SPELL_HOT_STREAK_PROC   = 48108,    // the instant, always-critical Pyroblast
    };

    // ---- pure rules ----

    enum class Step : uint8
    {
        None,       // nothing changes (a crit while gaining is blocked)
        Reset,      // clear Heating Up (a hit that did not crit)
        HeatUp,     // show Heating Up (the first crit)
        Ignite,     // Heating Up becomes Hot Streak (the second crit in a row)
    };

    // What one counted hit does. `heatingUp`: the mage shows Heating Up; `blocked`: gaining is off (Warden of
    // Demonreach). A non-crit always resets, as the talent did before W1.
    constexpr Step NextStep(bool crit, bool heatingUp, bool blocked)
    {
        if (!crit)
            return Step::Reset;
        if (blocked)
            return Step::None;
        return heatingUp ? Step::Ignite : Step::HeatUp;
    }

    // ---- the world side (EnchantHotStreak.cpp) ----

    // Whether `mage` can gain neither Heating Up nor Hot Streak: Warden of Demonreach is slotted and on. False for
    // every character without it, on the Classic realm, and for a null unit.
    bool GainBlocked(Unit const* mage);

    // The rule for one counted hit, run on `mage`. `talent` is the mage's Hot Streak talent effect (EFFECT_0 of
    // 44445/44446/44448); the auras are cast as triggered by it. The talent's own proc calls this.
    void Advance(Unit* mage, bool crit, AuraEffect const* talent);

    // The way in for an enchant: `caster`'s hit with a spell the enchant lets count. Does nothing without the Hot
    // Streak talent (any rank). Gate the call with your clause (IsClauseActive), call it once per direct hit, crit or
    // not, and never for a periodic tick. Returns whether the talent was found and the rule ran.
    bool CountHit(Unit* caster, bool crit);
}

#endif
