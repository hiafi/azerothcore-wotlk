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

#ifndef AZEROTHCORE_ENCHANT_PROPHET_OF_WRATH_H
#define AZEROTHCORE_ENCHANT_PROPHET_OF_WRATH_H

// Custom: classless enchants W2, Prophet of Wrath (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 4, Prophet of Wrath). The spells are apps/dbc-tools/source/world/mystic_enchants_prophet_of_wrath.py, the
// scripts src/server/scripts/Custom/custom_enchant_prophet_of_wrath.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantProphetOfWrathTest.cpp).

#include "Define.h"

class SpellInfo;
class Unit;

namespace MysticEnchants::ProphetOfWrath
{
    // apps/dbc-tools/lib/mystic_enchants_w2/prophet_of_wrath.py
    enum Spells : uint32
    {
        SPELL_PROPHET_OF_WRATH_AURA        = 226660,    // clause 1; EFFECT_0: the seconds a cast cuts
        SPELL_PROPHET_OF_WRATH_WINDOW_AURA = 226661,    // clause 2's hidden aura
        SPELL_PROPHET_OF_WRATH_WINDOW      = 226662,    // the window buff; EFFECT_0 aura 163 misc Arcane | Holy
        SPELL_DIVINE_ILLUMINATION          = 31842,     // family 10, class bits shared: everything by id
        SPELL_SMITE                        = 585,
        SPELL_HOLY_FIRE                    = 14914,
        SPELL_ARCANE_BLAST                 = 30451,
        SPELL_ARCANE_MISSILE               = 7268,      // the missile of Arcane Missiles; Shadow Missile 226322 counts
    };

    constexpr uint8 CLAUSE_CUT = 1;
    constexpr uint8 CLAUSE_WINDOW = 2;

    constexpr int32 EXTEND_MS = 500;
    constexpr int32 CAP_MS = 15000;     // [start] for each application of Divine Illumination

    // SpellSchoolMask values (SharedDefines.h), kept here so the rules need no world headers.
    constexpr uint32 SCHOOL_MASK_HOLY = 0x02;
    constexpr uint32 SCHOOL_MASK_ARCANE = 0x40;

    // ---- pure rules ----

    // A finished cast cuts Divine Illumination's cooldown when it is, or counts as, Smite or Holy Fire (`original` is
    // OriginalOf of its id). Once per cast, hit or miss.
    constexpr bool CutsIllumination(uint32 original)
    {
        return original == SPELL_SMITE || original == SPELL_HOLY_FIRE;
    }

    // A hit that gets the window: Arcane Blast and the Arcane Missile, or a spell that counts as one.
    constexpr bool IsWindowSpell(uint32 original)
    {
        return original == SPELL_ARCANE_BLAST || original == SPELL_ARCANE_MISSILE;
    }

    // The school a window hit deals: its own (Spell.dbc) plus Holy. Arcane + Holy, and Shadow + Holy for Shadow
    // Missile.
    constexpr uint32 WindowSchool(uint32 spellSchoolMask)
    {
        return spellSchoolMask | SCHOOL_MASK_HOLY;
    }

    // A percent damage aura (done or taken) of misc `auraMiscMask` that the window's Holy part adds by hand: the core
    // reads such auras by the Spell.dbc school only, so one that has Holy and none of the spell's own school would be
    // lost. One that has both already counted once and must not count again.
    constexpr bool IsAddedSchoolBonus(uint32 auraMiscMask, uint32 spellSchoolMask)
    {
        return (auraMiscMask & SCHOOL_MASK_HOLY) && !(auraMiscMask & spellSchoolMask);
    }

    // A window spell whose Spell.dbc school is neither Arcane nor Holy (Shadow Missile): the window buff's crit damage
    // aura, matched by the Spell.dbc school, misses it, so the hook in Unit::SpellCriticalDamageBonus adds it.
    constexpr bool NeedsCritDamageHook(uint32 original, uint32 spellSchoolMask)
    {
        return IsWindowSpell(original) && !(spellSchoolMask & (SCHOOL_MASK_ARCANE | SCHOOL_MASK_HOLY));
    }

    // How much a window hit lengthens Divine Illumination whose maximum duration is `maxDuration`, `baseMaxDuration`
    // being the one it was applied with (Aura::CalcMaxDuration). A new application resets the maximum, so the cap is
    // per application (Swarming Wrath's AmpWrath::ExtensionMs).
    constexpr int32 ExtensionMs(int32 maxDuration, int32 baseMaxDuration)
    {
        if (maxDuration <= 0 || baseMaxDuration <= 0)
            return 0;

        int32 const room = baseMaxDuration + CAP_MS - maxDuration;
        return room <= 0 ? 0 : (room < EXTEND_MS ? room : EXTEND_MS);
    }

    // ---- the player side (EnchantProphetOfWrath.cpp) ----

    // The window is open: the unit's own Divine Illumination is up and clause 2 is active.
    bool IsWindowOpen(Unit const* unit);

    // Puts the window buff on, or brings it in line with Divine Illumination's time, when the window is open.
    void OpenWindow(Unit* unit);

    // Takes the window buff off.
    void CloseWindow(Unit* unit);

    // A window hit: lengthens Divine Illumination (capped) and the buff with it.
    void ExtendIllumination(Unit* unit);

    // The Holy-only percent bonuses of a window hit, done by `caster` and taken by `victim` (IsAddedSchoolBonus).
    float AddedSchoolMultiplier(Unit const* caster, Unit const* victim, SpellInfo const* spellInfo);

    // Unit::SpellCriticalDamageBonus hook: the window's crit damage percent for a window spell of another school.
    float CritDamageBonusPct(Unit const* caster, SpellInfo const* spellInfo);
}

#endif
