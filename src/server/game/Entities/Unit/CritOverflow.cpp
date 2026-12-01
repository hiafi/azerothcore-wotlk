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

#include "CritOverflow.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace CritOverflow
{
    float GetChanceAbove100(Unit const* caster, Unit const* target, SpellInfo const* spellInfo,
        SpellSchoolMask schoolMask, WeaponAttackType attackType)
    {
        if (!caster || !target || !spellInfo)
            return 0.0f;

        float chance = caster->SpellDoneCritChance(target, spellInfo, schoolMask, attackType, false);
        chance = target->SpellTakenCritChance(caster, spellInfo, schoolMask, chance, attackType, false);
        return chance > 100.0f ? chance - 100.0f : 0.0f;
    }

    float GetDamageMult(Unit const* caster, Unit const* target, SpellInfo const* spellInfo,
        SpellSchoolMask schoolMask, WeaponAttackType attackType, float pctPerPoint)
    {
        if (pctPerPoint <= 0.0f)
            return 1.0f;

        return 1.0f + pctPerPoint / 100.0f * GetChanceAbove100(caster, target, spellInfo, schoolMask, attackType);
    }
}
