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

#ifndef AZEROTHCORE_ENCHANT_ONE_WITH_THE_LIGHT_H
#define AZEROTHCORE_ENCHANT_ONE_WITH_THE_LIGHT_H

// Custom: classless enchants W6, One With The Light (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 6, One With The Light). The spells are
// apps/dbc-tools/source/world/mystic_enchants_one_with_the_light.py, the scripts
// src/server/scripts/Custom/custom_enchant_one_with_the_light.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantOneWithTheLightTest.cpp).
//
// Crusader Strike and Divine Storm also deal a Holy hit on each target they land on (MysticEnchants::StrikeHit, the
// strike's crit on that target copied), and each cast that lands gives a stack of Empowered Light (Holy Fire's cast
// 25% shorter per stack, up to 4). A Holy Fire cast spends the stacks, unless Kindled Faith already makes it instant.

#include "Define.h"

class Player;
class Spell;
class Unit;

namespace MysticEnchants::OneWithTheLight
{
    // apps/dbc-tools/lib/mystic_enchants_w6/one_with_the_light.py
    enum Spells : uint32
    {
        SPELL_ONE_WITH_THE_LIGHT_AURA   = 227450,   // the slotted enchant
        SPELL_HOLY_HIT                  = 227451,   // clause 1: the Holy hit (a StrikeHit helper)
        SPELL_EMPOWERED_LIGHT           = 227452,   // clause 2: the stacks (no charges; spent in C++)

        SPELL_CRUSADER_STRIKE           = 35395,
        SPELL_DIVINE_STORM              = 53385,
        SPELL_HOLY_FIRE                 = 14914,
        SPELL_KINDLED_FAITH_BUFF        = 200190,   // Holy Fire -100% cast, 1 charge (spell_priest_holy.cpp)
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_HOLY_HIT         = 1,    // the Holy hit (needs Crusader Strike or Divine Storm)
        CLAUSE_EMPOWERED_LIGHT  = 2,    // Empowered Light (needs a strike and Holy Fire)
    };

    constexpr uint8 EMPOWERED_LIGHT_MAX_STACKS = 4;     // in the data too: 227452 CumulativeAura
    constexpr int32 EMPOWERED_LIGHT_PCT = 25;           // per stack; 227452's -25

    // ---- pure rules ----

    // A strike of this enchant: Crusader Strike or Divine Storm (`originalId` through OriginalOf, so a later twin
    // bound here counts as its original).
    constexpr bool IsStrike(uint32 originalId)
    {
        return originalId == SPELL_CRUSADER_STRIKE || originalId == SPELL_DIVINE_STORM;
    }

    // Whether a Holy Fire cast spends Empowered Light: a Holy Fire (`originalId` through OriginalOf) cast for real
    // (not triggered) while stacks are up, unless Kindled Faith's buff already made it instant (default 10: the
    // stacks are kept then, since a -100% stops every later percent cast-time modifier). `stacks` and `kindledFaith`
    // are the state at the cast's start, when its cast time is taken: stacks that shortened the cast are spent even
    // if Kindled Faith procs during it (W6 review finding 2).
    constexpr bool SpendsEmpoweredLight(uint32 originalId, bool triggered, uint8 stacks, bool kindledFaith)
    {
        return originalId == SPELL_HOLY_FIRE && !triggered && stacks > 0 && !kindledFaith;
    }

    // Holy Fire's cast time with `stacks` stacks, from `baseMs` (percent cast-time modifiers add, then clamp at 0).
    constexpr int32 HolyFireCastMs(int32 baseMs, uint8 stacks)
    {
        int32 const pct = 100 - EMPOWERED_LIGHT_PCT * int32(stacks > EMPOWERED_LIGHT_MAX_STACKS ?
            EMPOWERED_LIGHT_MAX_STACKS : stacks);
        return pct <= 0 || baseMs <= 0 ? 0 : baseMs * pct / 100;
    }

    // ---- the world side (EnchantOneWithTheLight.cpp) ----

    // A Crusader Strike or Divine Storm (`strike`) landed on `target` (AfterHit, once per target): the Holy hit on it
    // (clause 1), and, for the first target of the cast (`firstOfCast`), a stack of Empowered Light (clause 2).
    void OnStrikeHit(Player* player, Spell* strike, Unit* target, bool firstOfCast);

    // A Holy Fire cast passed its last check (OnCast): spends the stacks when SpendsEmpoweredLight holds for the
    // state at its start (`stacksAtStart`, `kindledFaithAtStart`: read in the script's Load, inside Spell::prepare
    // before the cast time is taken).
    void OnHolyFireCast(Player* player, uint32 spellId, bool triggered, uint8 stacksAtStart, bool kindledFaithAtStart);

    // The enchant came off: Empowered Light goes.
    void Clear(Unit* unit);
}

#endif
