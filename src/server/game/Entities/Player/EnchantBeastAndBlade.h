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

#ifndef AZEROTHCORE_ENCHANT_BEAST_AND_BLADE_H
#define AZEROTHCORE_ENCHANT_BEAST_AND_BLADE_H

// Custom: classless enchants W5, Beast and Blade (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 5, Beast and Blade; section 6: Ambush stands in for Dispatch). The spells are
// apps/dbc-tools/source/world/mystic_enchants_beast_and_blade.py, the scripts
// src/server/scripts/Custom/custom_enchant_beast_and_blade.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantBeastAndBladeTest.cpp).
//
// Clause 1: each combo point builder the player casts (not triggered: a spell with an ADD_COMBO_POINTS effect, which
// covers the rogue and cat builders and W3 Energy Bolt but not Premeditation, or a W4 warrior builder while
// WarriorPoints::IsActive) adds a Blade Beast stack to the player's hunter pet, also at 5 points. While the pet has it,
// each pet special attack cast (MysticEnchants::PetSpecials onCast; Kill Command is the hunter's own hit) gives the
// player 5 energy, when the player has an energy bar. Clause 2: a finisher (SpellInfo::NeedsComboPoints) that spends N
// points rolls 20% x N (Proc Chance applies) for a Plan of Attack stack; an Ambush cast (twins through OriginalOf)
// spends every stack for Double Team, 15% more pet special attack damage per stack spent (PetSpecials modifyDamage).
// Nothing grants or spends pet focus.

#include "Define.h"

class Player;
class Spell;
class Unit;

namespace MysticEnchants::BeastAndBlade
{
    // apps/dbc-tools/lib/mystic_enchants_w5/beast_and_blade.py
    enum Spells : uint32
    {
        SPELL_BEAST_AND_BLADE_AURA  = 227290,
        SPELL_BLADE_BEAST           = 227291,   // the pet's stacks
        SPELL_PLAN_OF_ATTACK        = 227292,   // the player's stacks, from finishers
        SPELL_DOUBLE_TEAM           = 227293,   // the player's buff, from Ambush
        SPELL_AMBUSH                = 8676,
        SPELL_PREMEDITATION         = 14183,    // grants points, but is not a builder (CENSUS-W5-D)
    };

    // Clause 1 Blade Beast (no requirement), clause 2 Plan of Attack and Double Team (Ambush).
    constexpr uint8 CLAUSE_BLADE_BEAST = 1;
    constexpr uint8 CLAUSE_PLAN_OF_ATTACK = 2;

    // The spec's numbers [start], as the tooltips show them.
    constexpr uint8 BLADE_BEAST_MAX_STACKS = 5;
    constexpr int32 BLADE_BEAST_DAMAGE_PCT = 4;
    constexpr int32 BLADE_BEAST_TAKEN_PCT = 2;
    constexpr uint32 ENERGY_PER_SPECIAL = 5;
    constexpr uint32 PLAN_OF_ATTACK_CHANCE_PER_POINT = 20;
    constexpr uint8 PLAN_OF_ATTACK_MAX_STACKS = 3;
    constexpr int32 DOUBLE_TEAM_PCT_PER_STACK = 15;
    constexpr uint8 MAX_COMBO_POINTS = 5;

    // ---- pure rules ----

    // A combo point builder cast: pressed (not triggered), and either a spell with an ADD_COMBO_POINTS effect or a W4
    // warrior builder whose builder clause is active. The points it gains do not matter (5 points still counts).
    constexpr bool IsBuilderCast(bool triggered, bool addsComboPoints, bool warriorBuilder)
    {
        return !triggered && (addsComboPoints || warriorBuilder);
    }

    // A spell with an ADD_COMBO_POINTS effect that is a point grant, not a builder: Premeditation (its twins through
    // OriginalOf). Gouge, Riposte and Cheap Shot stay builders.
    constexpr bool IsPointGrantOnly(uint32 originalId)
    {
        return originalId == SPELL_PREMEDITATION;
    }

    // A finisher cast that can spend points: pressed, NeedsComboPoints, with points on the player.
    constexpr bool IsFinisherCast(bool triggered, bool needsComboPoints, uint8 points)
    {
        return !triggered && needsComboPoints && points > 0;
    }

    // Plan of Attack's chance for the points a finisher spent: 20% per point, 1 to 5 points.
    constexpr float PlanOfAttackChancePct(uint8 pointsSpent)
    {
        uint8 const points = pointsSpent > MAX_COMBO_POINTS ? MAX_COMBO_POINTS : pointsSpent;
        return float(PLAN_OF_ATTACK_CHANCE_PER_POINT * points);
    }

    // Double Team's bonus for the stacks Ambush spent (0 to 3).
    constexpr int32 DoubleTeamPct(uint8 stacks)
    {
        uint8 const spent = stacks > PLAN_OF_ATTACK_MAX_STACKS ? PLAN_OF_ATTACK_MAX_STACKS : stacks;
        return DOUBLE_TEAM_PCT_PER_STACK * spent;
    }

    // A pet special attack hit raised by Double Team (before armor, crit and the target's taken modifiers).
    constexpr int32 DoubleTeamDamage(int32 damage, uint8 stacks)
    {
        return damage <= 0 ? damage : int32(int64(damage) * (100 + DoubleTeamPct(stacks)) / 100);
    }

    // The energy one pet special attack cast gives: 5 while the pet has Blade Beast and the player has an energy bar.
    constexpr uint32 EnergyForSpecial(bool petHasBladeBeast, uint32 maxEnergy)
    {
        return petHasBladeBeast && maxEnergy > 0 ? ENERGY_PER_SPECIAL : 0;
    }

    // ---- the world side (EnchantBeastAndBlade.cpp) ----

    // Every spell cast a player presses (custom_enchant_beast_and_blade.cpp, OnPlayerSpellCast): builders, finishers
    // and Ambush. A player without the enchant aura stops at one lookup.
    void OnPlayerCast(Player* player, Spell const* spell);

    // The enchant aura went off (unslot, logout): Plan of Attack and Double Team off the player, Blade Beast (the
    // player's) off its current pet.
    void OnEnchantRemoved(Unit* unit);

    // Registers the PetSpecials listener (energy, Double Team). From AddSC_custom_enchant_beast_and_blade.
    void RegisterPetListener();
}

#endif
