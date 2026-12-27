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

#ifndef AZEROTHCORE_ENCHANT_FURY_OF_THE_TITANS_H
#define AZEROTHCORE_ENCHANT_FURY_OF_THE_TITANS_H

// Custom: classless enchants W4, Fury of the Titans (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 4, Fury of the Titans). The spells are
// apps/dbc-tools/source/world/mystic_enchants_fury_of_the_titans.py, the scripts
// src/server/scripts/Custom/custom_enchant_fury_of_the_titans.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantFuryOfTheTitansTest.cpp).

#include "Define.h"

class Player;
class Spell;
class SpellInfo;
class Unit;

namespace MysticEnchants::FuryOfTheTitans
{
    // apps/dbc-tools/lib/mystic_enchants_w4/fury_of_the_titans.py
    enum Spells : uint32
    {
        SPELL_FURY_OF_THE_TITANS_AURA       = 227070,
        SPELL_TITANIC_STRIKE                = 227071,   // taught: the finisher, main hand
        SPELL_TITANIC_STRIKE_OFF_HAND       = 227072,   // the off-hand strike, cast by the script
        SPELL_TITANIC_MOMENTUM              = 227073,   // the visible buff, 3 stacks
        SPELL_TITANIC_MOMENTUM_PRESS        = 227074,   // hidden: the press that spent a stack (spell id in amount)
    };

    // Clause 1 Titanic Strike (WP4), clause 2 the builder: Heroic Strike, Mortal Strike and Slam hits award 1 combo
    // point and the points follow the player (EnchantWarriorPoints.h). Neither has a requirement.
    constexpr uint8 CLAUSE_TITANIC_STRIKE = 1;
    constexpr uint8 CLAUSE_BUILDER = 2;

    // The spec's numbers [start], as the tooltips show them.
    constexpr int32 WEAPON_PCT = 80;            // each strike's weapon percent before the points
    constexpr int32 PER_POINT_PCT = 20;         // per combo point spent
    constexpr uint8 MAX_COMBO_POINTS = 5;
    constexpr int32 MOMENTUM_PCT = 15;          // the press that spends a stack
    constexpr uint8 MOMENTUM_STACKS = 3;        // a Titanic Strike cast sets the buff to this
    constexpr uint32 SPELLFAMILY_WARRIOR_ID = 4;
    // d2 b3, the warrior damaging-ability group (source/classes/warrior/_masks.py DAMAGING_ABILITY_GROUP): nearly every
    // warrior strike carries it, so it never ties a hit to a press.
    constexpr uint32 GROUP_FLAG_2 = 0x8;

    // ---- pure rules ----

    // The strike's hit for the points spent: its weapon percent is WEAPON_PCT, so the hit is raised to
    // (WEAPON_PCT + PER_POINT_PCT x points) / WEAPON_PCT of itself. Points are 1 to 5: the core never casts the
    // finisher without one, and a count read without points (a GM cast) counts as 1.
    constexpr int32 StrikeAmount(int32 hit, uint8 points)
    {
        int64 const spent = points < 1 ? 1 : (points > MAX_COMBO_POINTS ? MAX_COMBO_POINTS : points);
        return int32(int64(hit) * (WEAPON_PCT + PER_POINT_PCT * spent) / WEAPON_PCT);
    }

    // The strike's total weapon percent for the points spent (the tooltip's "80% plus 20% per point").
    constexpr int32 StrikePct(uint8 points)
    {
        int32 const spent = points < 1 ? 1 : (points > MAX_COMBO_POINTS ? MAX_COMBO_POINTS : points);
        return WEAPON_PCT + PER_POINT_PCT * spent;
    }

    constexpr bool IsTitanicStrike(uint32 spellId)
    {
        return spellId == SPELL_TITANIC_STRIKE || spellId == SPELL_TITANIC_STRIKE_OFF_HAND;
    }

    // A cast spends one Titanic Momentum stack: a warrior-family cast the player pressed (not triggered) that
    // Warrior::IsStrikeCast calls direct (a direct damage effect, Execute, the Heroic Leap button, Rampage), other
    // than Titanic Strike.
    constexpr bool SpendsStack(uint32 family, bool triggered, bool strikeCast, uint32 spellId)
    {
        return family == SPELLFAMILY_WARRIOR_ID && !triggered && strikeCast && !IsTitanicStrike(spellId);
    }

    // A cast ends the running press: a pressed warrior-family direct ability, Titanic Strike included. A shout, a
    // stance or Recklessness does not.
    constexpr bool EndsPress(uint32 family, bool triggered, bool strikeCast)
    {
        return family == SPELLFAMILY_WARRIOR_ID && !triggered && strikeCast;
    }

    // A hit belongs to the press that spent the stack: the press's own spell, or a warrior-family spell that shares a
    // class bit with it outside the d2 b3 group (Execute 20647 with 5308, Whirlwind's off hand 44949 with 1680, the
    // Rampage strikes with 204630, the Heroic Leap landing with its button). Deep Wounds, Sweeping Strikes' copy and
    // the other share spells carry no class bit, so they never count.
    constexpr bool IsPressHit(uint32 hitFamily, uint32 hitId, uint32 hit0, uint32 hit1, uint32 hit2,
        uint32 pressId, uint32 press0, uint32 press1, uint32 press2)
    {
        if (hitFamily != SPELLFAMILY_WARRIOR_ID || !pressId || IsTitanicStrike(hitId))
            return false;

        if (hitId == pressId)
            return true;

        return (hit0 & press0) || (hit1 & press1) || (hit2 & press2 & ~GROUP_FLAG_2);
    }

    // A hit of the cast that spent the stack (the press marker's spell id): its builder point is the stack's, already
    // awarded at the cast (W4 ruling A: Heroic Strike, Mortal Strike or Slam spending a stack gives 1 point in all).
    constexpr bool IsStackPaidHit(uint32 pressId, uint32 hitId)
    {
        return pressId && hitId == pressId;
    }

    // The press's hit raised by MOMENTUM_PCT.
    constexpr int32 MomentumAmount(int32 hit)
    {
        return int32(int64(hit) * (100 + MOMENTUM_PCT) / 100);
    }

    // ---- hooks (EnchantFuryOfTheTitans.cpp) ----

    // The player pressed a warrior-family spell (PlayerScript OnPlayerSpellCast, not triggered): a cast that
    // EndsPress ends the old press; one that SpendsStack takes one Titanic Momentum stack, awards 1 combo point
    // (WarriorPoints::AwardPoints) on its target or melee victim and becomes the press. A builder's hit of that press
    // awards no second point (StackPaidHit).
    void OnWarriorCast(Player* player, Spell const* spell);

    // Every spell hit's pre-mitigation damage (UnitScript ModifySpellDamageTaken): a hit of the press, 15% more.
    void ModifyPressHit(Unit* attacker, int32& damage, SpellInfo const* spellInfo);

    // Whether this hit belongs to the cast that spent a Titanic Momentum stack (IsStackPaidHit on the press marker),
    // for WarriorPoints::OnSpellHit. One aura lookup; false without the marker.
    bool StackPaidHit(Player* player, uint32 hitId);

    // A Titanic Strike cast (hit or miss): Titanic Momentum fresh at 3 stacks.
    void GrantMomentum(Player* player);

    // The enchant aura went (unslot, or the aura for any reason): the buff and the press go with it.
    void OnEnchantRemoved(Unit* player);
}

#endif
