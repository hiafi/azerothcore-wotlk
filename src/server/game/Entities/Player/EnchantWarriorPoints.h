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

#ifndef AZEROTHCORE_ENCHANT_WARRIOR_POINTS_H
#define AZEROTHCORE_ENCHANT_WARRIOR_POINTS_H

// Custom: classless enchants W4, combo points for warriors (.agents/plans/classless-fusions/
// classless-fusions.MELEE-MAPPING.md section 1, decision 4 B, 4a, 4b; census-w4/WP1-REPORT.md). Fury of the Titans
// (51, clause 2) and Warrior's Edge (52, clause 1) share one builder clause: Heroic Strike, Mortal Strike and Slam hits
// (or a spell that counts as one, MysticEnchants::OriginalOf) award 1 combo point on the hit target, once per hit with
// both enchants slotted, and while either clause is active the player's points follow it to a new target, as a
// rogue's do (Unit::KeepsComboPointsOnSelf, ComboPointMechanics.cpp). Every warrior combo point goes through here. The
// hit hook is src/server/scripts/Custom/custom_enchant_warrior_points.cpp; the pure rules are unit tested
// (src/test/server/game/Entities/EnchantWarriorPointsTest.cpp).

#include "Define.h"
#include "EnchantFuryOfTheTitans.h"
#include "EnchantWarriorsEdge.h"

class Player;
class SpellInfo;
class Unit;

namespace MysticEnchants::WarriorPoints
{
    enum Spells : uint32
    {
        SPELL_HEROIC_STRIKE = 78,
        SPELL_MORTAL_STRIKE = 12294,
        SPELL_SLAM          = 1464,
    };

    // The two enchants and their builder clauses (1-based).
    constexpr uint32 FURY_OF_THE_TITANS = 51;   // ENCHANT_FURY_OF_THE_TITANS
    constexpr uint32 WARRIORS_EDGE = 52;        // ENCHANT_WARRIORS_EDGE
    constexpr uint8 FURY_BUILDER_CLAUSE = FuryOfTheTitans::CLAUSE_BUILDER;
    constexpr uint8 EDGE_BUILDER_CLAUSE = WarriorsEdge::CLAUSE_BUILDER;
    constexpr uint32 FURY_AURA = FuryOfTheTitans::SPELL_FURY_OF_THE_TITANS_AURA;
    constexpr uint32 EDGE_AURA = WarriorsEdge::SPELL_WARRIORS_EDGE_AURA;

    constexpr uint8 POINTS_PER_HIT = 1;

    // ---- pure rules ----

    // A builder: Heroic Strike, Mortal Strike or Slam, by the id the hit counts as (OriginalOf).
    constexpr bool IsBuilder(uint32 originalId)
    {
        return originalId == SPELL_HEROIC_STRIKE || originalId == SPELL_MORTAL_STRIKE || originalId == SPELL_SLAM;
    }

    // Either enchant's builder clause works.
    constexpr bool EitherActive(bool furyBuilderActive, bool edgeActive)
    {
        return furyBuilderActive || edgeActive;
    }

    // The points one landed hit awards. The hook runs once per hit, not once per enchant, so both enchants slotted
    // still give POINTS_PER_HIT (decision 4a: "slotting both gives 1 point per hit, not 2"). A hit of a cast that spent
    // a Titanic Momentum stack (`stackPaid`) gives none: the stack's point replaces the builder point (W4 ruling A).
    constexpr uint8 PointsForHit(uint32 originalId, bool furyBuilderActive, bool edgeActive, bool stackPaid = false)
    {
        return !stackPaid && IsBuilder(originalId) && EitherActive(furyBuilderActive, edgeActive) ? POINTS_PER_HIT : 0;
    }

    // Unit::KeepsComboPointsOnSelf with the enchants (decision 4b): a player keeps its points across targets when it
    // knows a rogue kit or a druid form (the stock fork rule, unchanged) or when the builder clause is active. A
    // creature never does.
    constexpr bool KeepsPoints(bool isPlayer, bool rogueKit, bool druidKit, bool builderActive)
    {
        return isPlayer && (rogueKit || druidKit || builderActive);
    }

    // ---- the world side (EnchantWarriorPoints.cpp) ----

    // Whether the unit is a player with the builder clause of Fury of the Titans or Warrior's Edge active
    // (MysticEnchants::IsClauseActive). Two aura lookups for a player without either enchant, false for a creature.
    // Later packages ask this, e.g. before a finisher of theirs reads warrior-built points.
    bool IsActive(Unit const* unit);

    // Awards `points` combo points on `target` through the core (Unit::AddComboPoints: max 5, points follow the player
    // while IsActive). For later packages that give warrior points (Titanic Strike's spent stacks): call this, never
    // AddComboPoints directly, so every warrior point has one entry. Nothing when the player is not IsActive.
    void AwardPoints(Player* player, Unit* target, uint8 points);

    // From the UnitScript hook (custom_enchant_warrior_points.cpp, OnSpellDamageTakenFinal): one landed, damaging hit.
    void OnSpellHit(Unit* target, Unit* attacker, SpellInfo const* spellInfo);
}

#endif
