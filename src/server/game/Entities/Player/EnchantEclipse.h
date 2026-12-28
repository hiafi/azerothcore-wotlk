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

#ifndef AZEROTHCORE_ENCHANT_ECLIPSE_H
#define AZEROTHCORE_ENCHANT_ECLIPSE_H

// Custom: classless enchants W2, the one way into Eclipse
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 3). The talent's own proc
// (spell_dru_eclipse_balance, row -48516: Starfire 2912 and Wrath 5176 and their taught twins) and the enchants that
// let another spell trigger a side (Astral Bomber: Fireball and Fire Blast, Lunar; Verdant Convergence: Earth Shock,
// Solar) all run the same rules here: the Eclipse talent (any rank) is needed, only one side can be up at a time, and
// each side can be entered once per 30 s. A Starfire and an enchant trigger share that limit. Entering a side also
// casts Balance of Power when the druid has the talent. The pure rules are unit tested
// (src/test/server/game/Entities/EnchantEclipseTest.cpp).

#include "Define.h"

class AuraEffect;
class Unit;

namespace MysticEnchants::Eclipse
{
    enum Spells : uint32
    {
        SPELL_ECLIPSE_SOLAR     = 48517,    // Solar Eclipse: Nature damage, 15 s (entered by Starfire)
        SPELL_ECLIPSE_LUNAR     = 48518,    // Lunar Eclipse: Arcane damage, 15 s (entered by Wrath)
    };

    enum class Side : uint8
    {
        Solar,
        Lunar,
    };

    // ---- pure rules ----

    constexpr uint32 SIDE_LIMIT_MS = 30000;     // each side once per 30 s

    // When each side can be entered again, in game time ms (GameTime::GetGameTimeMS). 0: now.
    struct Limits
    {
        uint32 solarReadyAt = 0;
        uint32 lunarReadyAt = 0;
    };

    constexpr uint32 SpellOf(Side side)
    {
        return side == Side::Solar ? SPELL_ECLIPSE_SOLAR : SPELL_ECLIPSE_LUNAR;
    }

    constexpr uint32 ReadyAt(Limits const& limits, Side side)
    {
        return side == Side::Solar ? limits.solarReadyAt : limits.lunarReadyAt;
    }

    // Whether `side` can be entered at `now`: neither side is up (Celestial Alignment does not count) and the side's
    // 30 s have passed.
    constexpr bool CanEnter(Limits const& limits, Side side, bool solarUp, bool lunarUp, uint32 now)
    {
        if (solarUp || lunarUp)
            return false;
        return ReadyAt(limits, side) <= now;
    }

    // The limits after entering `side` at `now`: that side waits 30 s, the other keeps its own.
    constexpr Limits AfterEntering(Limits limits, Side side, uint32 now)
    {
        if (side == Side::Solar)
            limits.solarReadyAt = now + SIDE_LIMIT_MS;
        else
            limits.lunarReadyAt = now + SIDE_LIMIT_MS;
        return limits;
    }

    // ---- the world side (EnchantEclipse.cpp) ----

    // The side a spell enters as the talent counts it: Starfire (or its twin) Solar, Wrath (or its twin) Lunar. False
    // for every other spell, the Starfire cleave 200337 included.
    bool SideOf(uint32 spellId, Side& side);

    // `caster`'s Eclipse talent effect (EFFECT_0 of 48516/48521/48525, whose amount is the side's bonus), or null.
    AuraEffect const* FindTalent(Unit const* caster);

    // `caster`'s two 30 s limits (all zero before its first Eclipse), for an enchant that picks a side by them
    // (Knight of the Eclipse, W6). Read only.
    Limits GetLimits(Unit const* caster);

    // Whether `caster` (a player) can enter `side` now. Does not look for the talent.
    bool CanTrigger(Unit const* caster, Side side);

    // Enters `side`: casts the Eclipse with the talent's amount, starts the side's 30 s and casts Balance of Power
    // when the caster has it. Call it only after CanTrigger. The talent's own proc calls this.
    void Trigger(Unit* caster, Side side, AuraEffect const* talent);

    // The way in for an enchant: enters `side` for `caster` as the talent would. Does nothing without the Eclipse
    // talent (any rank), while a side is up or during the side's 30 s; rolls the talent's proc chance (100% today).
    // Gate the call with your clause (IsClauseActive). Returns whether the side was entered.
    bool TryTrigger(Unit* caster, Side side);
}

#endif
