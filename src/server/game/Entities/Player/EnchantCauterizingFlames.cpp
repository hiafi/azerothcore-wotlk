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

// Custom: classless enchants W8, Cauterizing Flames: the world side
// (EnchantCauterizingFlames.h).

#include "EnchantCauterizingFlames.h"
#include "Unit.h"

namespace MysticEnchants::CauterizingFlames
{
    uint32 HalfOn(Unit const* caster, Unit const* target)
    {
        return HalfFor(caster->IsFriendlyTo(target), caster->IsValidAttackTarget(target),
            caster->IsValidAssistTarget(target));
    }

    void HealFromDamage(Unit* caster, Unit* enemy, uint8 clause, uint32 damage, int32 pct)
    {
        Unit const* center = clause == CLAUSE_HOLY_FIRE ? caster : enemy;
        AllyHeal::HealFromDamage(caster, center, damage, ShareOf(clause, pct));
    }
}
