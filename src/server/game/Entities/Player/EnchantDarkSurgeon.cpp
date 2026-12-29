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

// Custom: classless enchants W8, Dark Surgeon: the hook functions called from other files (EnchantDarkSurgeon.h).

#include "EnchantDarkSurgeon.h"
#include "CellImpl.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MysticEnchants.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RogueMechanics.h"
#include "SpellAuras.h"
#include <list>

namespace MysticEnchants::DarkSurgeon
{
    namespace
    {
        Unit* SelectedEnemy(Player* player)
        {
            Unit* selected = ObjectAccessor::GetUnit(*player, player->GetTarget());
            return selected && selected->IsAlive() && player->IsValidAttackTarget(selected) ? selected : nullptr;
        }

        // The nearest enemy in range: hostile, or neutral and in combat with the player.
        Unit* NearestEnemy(Player* player)
        {
            std::list<Unit*> units;
            Acore::AnyUnfriendlyUnitInObjectRangeCheck check(player, player, COMBO_POINT_RANGE);
            Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(player, units, check);
            Cell::VisitObjects(player, searcher, COMBO_POINT_RANGE);

            Unit* nearest = nullptr;
            for (Unit* unit : units)
                if (player->IsValidAttackTarget(unit) && (unit->IsHostileTo(player) || unit->IsInCombatWith(player)) &&
                    (!nearest || player->GetDistance(unit) < player->GetDistance(nearest)))
                    nearest = unit;

            return nearest;
        }

        // One point if any enemy is in range. It goes on the selected enemy, where the client shows the points, even
        // when only another one is in range; on the nearest without a selection. Never GainComboPoints without a
        // target: that would grant the point with no enemy at all.
        void GrantComboPoint(Player* player)
        {
            Unit* selected = SelectedEnemy(player);
            Unit* inRange = selected && player->IsWithinDistInMap(selected, COMBO_POINT_RANGE) ? selected :
                NearestEnemy(player);
            if (inRange)
                Rogue::GainComboPoints(player, selected ? selected : inRange, 1);
        }
    }

    void OnMutilateHit(Player* player)
    {
        if (!player || !player->IsAlive())
            return;

        if (IsClauseActive(player, ENCHANT_DARK_SURGEON, CLAUSE_CONVERSION))
            player->CastSpell(player, SPELL_DARK_SURGEON_BUFF, true);

        if (!IsClauseActive(player, ENCHANT_DARK_SURGEON, CLAUSE_DARK_TRANSFUSION))
            return;

        Aura* stacks = player->GetAura(SPELL_TRANSFUSION);
        if (GainsStack(stacks ? stacks->GetStackAmount() : 0, player->HasAura(SPELL_TRANSFUSION_TIMER)))
        {
            player->CastSpell(player, SPELL_TRANSFUSION, true);
            player->CastSpell(player, SPELL_TRANSFUSION_TIMER, true);
        }
        else if (stacks)
            stacks->RefreshDuration();
    }

    void SpendTransfusion(Player* player)
    {
        if (Aura* stacks = player ? player->GetAura(SPELL_TRANSFUSION) : nullptr)
            stacks->ModStackAmount(-1);
    }

    void FinishDarkTransfusion(Player* player)
    {
        if (!player || !player->IsAlive())
            return;

        player->CastSpell(player, SPELL_DARK_TRANSFUSION_HEAL, true);
        // Not EnergizeBySpell: it makes threat, and Dark Transfusion makes none.
        player->ModifyPower(POWER_ENERGY, ENERGY, false);
        player->SendEnergizeSpellLog(player, SPELL_DARK_TRANSFUSION, ENERGY, POWER_ENERGY);
        GrantComboPoint(player);
    }

    void Clear(Unit* unit)
    {
        if (!unit)
            return;

        unit->RemoveAurasDueToSpell(SPELL_DARK_SURGEON_BUFF);
        unit->RemoveAurasDueToSpell(SPELL_TRANSFUSION);
        unit->RemoveAurasDueToSpell(SPELL_TRANSFUSION_TIMER);
    }
}
