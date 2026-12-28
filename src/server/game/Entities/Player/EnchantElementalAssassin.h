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

#ifndef AZEROTHCORE_ENCHANT_ELEMENTAL_ASSASSIN_H
#define AZEROTHCORE_ENCHANT_ELEMENTAL_ASSASSIN_H

// Custom: classless enchants W6, Elemental Assassin (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 6, Elemental Assassin). The spells are
// apps/dbc-tools/source/world/mystic_enchants_elemental_assassin.py, the scripts
// src/server/scripts/Custom/custom_enchant_elemental_assassin.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantElementalAssassinTest.cpp).

#include "Define.h"

class Player;
class Unit;

namespace MysticEnchants::ElementalAssassin
{
    // apps/dbc-tools/lib/mystic_enchants_w6/elemental_assassin.py
    enum Spells : uint32
    {
        SPELL_ELEMENTAL_ASSASSIN_AURA = 227370,  // the slotted enchant
        SPELL_BLADE_NATURE            = 227371,  // Elemental Blade (Nature): Stormstrike +10%, from Earth Shock
        SPELL_BLADE_FIRE              = 227372,  // Elemental Blade (Fire), from Flame Shock
        SPELL_BLADE_FROST             = 227373,  // Elemental Blade (Frost), from Frost Shock
        SPELL_BLADE_NATURE_BACKSTAB   = 227374,  // each blade's hidden Backstab half (another family)
        SPELL_BLADE_FIRE_BACKSTAB     = 227375,
        SPELL_BLADE_FROST_BACKSTAB    = 227376,
        SPELL_ELEMENTAL_ASSASSIN_BUFF = 227377,  // EFFECT_0 = % more direct damage, EFFECT_1 = seconds longer
        SPELL_BACKSTAB                = 53,
        SPELL_EARTH_SHOCK             = 8042,
        SPELL_FLAME_SHOCK             = 8050,
        SPELL_FROST_SHOCK             = 8056,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_BLADES   = 1,    // a shock grants its Elemental Blade; each raises Backstab and Stormstrike
        CLAUSE_ASSASSIN = 2,    // Backstab grants Elemental Assassin; the next shock cast spends it
    };

    constexpr int32 NO_MODIFIER_PCT = 100;

    // ---- pure rules ----

    // The Elemental Blade a shock grants, by OriginalOf of its id (a twin counts as its original); 0 for any other.
    constexpr uint32 BladeOf(uint32 original)
    {
        switch (original)
        {
            case SPELL_EARTH_SHOCK:
                return SPELL_BLADE_NATURE;
            case SPELL_FLAME_SHOCK:
                return SPELL_BLADE_FIRE;
            case SPELL_FROST_SHOCK:
                return SPELL_BLADE_FROST;
            default:
                return 0;
        }
    }

    // A blade's hidden Backstab half; 0 for any other id.
    constexpr uint32 BackstabHalfOf(uint32 blade)
    {
        switch (blade)
        {
            case SPELL_BLADE_NATURE:
                return SPELL_BLADE_NATURE_BACKSTAB;
            case SPELL_BLADE_FIRE:
                return SPELL_BLADE_FIRE_BACKSTAB;
            case SPELL_BLADE_FROST:
                return SPELL_BLADE_FROST_BACKSTAB;
            default:
                return 0;
        }
    }

    // Whether a shock cast grants its blade or spends Elemental Assassin: the player's own cast, never a triggered one
    // (Earthen Ascendance's Earth Shock copies, Elemental Weapons' Flame Shock spread).
    constexpr bool CountsAsShockCast(uint32 original, bool triggered)
    {
        return !triggered && BladeOf(original) != 0;
    }

    // The empowered shock's direct hit: `pct` percent more (Elemental Assassin's EFFECT_0). Never negative.
    constexpr int32 EmpoweredHit(int32 hit, int32 pct)
    {
        return hit <= 0 ? 0 : int32(int64(hit) * (NO_MODIFIER_PCT + (pct > 0 ? pct : 0)) / NO_MODIFIER_PCT);
    }

    // The empowered shock's aura duration on the target: `extraSec` seconds longer (EFFECT_1). An aura without a
    // duration (infinite or expired) is left alone.
    constexpr int32 ExtendedDuration(int32 durationMs, int32 extraSec)
    {
        return durationMs <= 0 || extraSec <= 0 ? durationMs : durationMs + extraSec * 1000;
    }

    // ---- the world side (EnchantElementalAssassin.cpp) ----

    // A shock cast by `player`, before its effects (BeforeCast): while clause 2 is usable and Elemental Assassin is
    // up, removes it and returns true with its two values (this cast is the empowered one), else false.
    bool TakeEmpower(Player* player, uint32 original, bool triggered, int32& damagePct, int32& extraSec);

    // A shock cast by `player`, once cast (AfterCast): its blade while clause 1 is usable, refreshed when up.
    void GrantBlade(Player* player, uint32 original, bool triggered);

    // A landed, non-triggered Backstab of `player`: Elemental Assassin while clause 2 is usable.
    void OnBackstabHit(Player* player, bool triggered);

    // Puts on (`apply`) or takes off a blade's Backstab half, with the blade itself.
    void OnBladeChanged(Unit* unit, uint32 blade, bool apply);

    // The enchant came off: no blade, Backstab half or Elemental Assassin stays.
    void Clear(Unit* unit);
}

#endif
