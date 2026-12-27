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

// Custom: classless enchants W4, combo points for warriors: the world side (EnchantWarriorPoints.h).

#include "EnchantWarriorPoints.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace MysticEnchants::WarriorPoints
{
    static_assert(FURY_OF_THE_TITANS == ENCHANT_FURY_OF_THE_TITANS);
    static_assert(WARRIORS_EDGE == ENCHANT_WARRIORS_EDGE);

    bool IsActive(Unit const* unit)
    {
        // Runs from Unit::KeepsComboPointsOnSelf for every unit: a creature stops at IsPlayer, and the two aura lookups
        // reject a player without either enchant before the clause check reads the definitions.
        if (!unit || !unit->IsPlayer())
            return false;

        bool const fury = unit->HasAura(FURY_AURA) && IsClauseActive(unit, FURY_OF_THE_TITANS, FURY_BUILDER_CLAUSE);
        bool const edge = !fury && unit->HasAura(EDGE_AURA) && IsClauseActive(unit, WARRIORS_EDGE, EDGE_BUILDER_CLAUSE);
        return EitherActive(fury, edge);
    }

    void AwardPoints(Player* player, Unit* target, uint8 points)
    {
        if (!player || !target || target == player || !points || !IsActive(player))
            return;

        player->AddComboPoints(target, int8(points));
    }

    void OnSpellHit(Unit* target, Unit* attacker, SpellInfo const* spellInfo)
    {
        // Every spell hit in the world: the spell id first, the player and its enchants after.
        if (!spellInfo || !target || !attacker || target == attacker)
            return;

        uint32 const original = OriginalOf(spellInfo->Id);
        if (!IsBuilder(original))
            return;

        Player* player = attacker->ToPlayer();
        if (!player || !target->IsAlive())
            return;

        bool const fury = player->HasAura(FURY_AURA) && IsClauseActive(player, FURY_OF_THE_TITANS, FURY_BUILDER_CLAUSE);
        bool const edge = player->HasAura(EDGE_AURA) && IsClauseActive(player, WARRIORS_EDGE, EDGE_BUILDER_CLAUSE);
        bool const stackPaid = FuryOfTheTitans::StackPaidHit(player, spellInfo->Id);
        if (uint8 const points = PointsForHit(original, fury, edge, stackPaid))
            player->AddComboPoints(target, int8(points));
    }
}
