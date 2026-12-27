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

// Custom: classless enchants W4, bleeds you applied: the world side (EnchantBleeds.h).

#include "EnchantBleeds.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace MysticEnchants::Bleeds
{
    // Walks the target's applied auras once; `stopAtFirst` for HasOwn.
    static uint32 Count(Unit const* target, ObjectGuid caster, bool stopAtFirst)
    {
        if (!target || caster.IsEmpty())
            return 0;

        uint32 count = 0;
        for (auto const& [spellId, application] : target->GetAppliedAuras())
        {
            Aura const* aura = application->GetBase();
            if (!Counts(aura->GetSpellInfo()->GetAllEffectsMechanicMask(), aura->GetCasterGUID() == caster))
                continue;

            ++count;
            if (stopAtFirst)
                break;
        }

        return count;
    }

    uint32 CountOwn(Unit const* target, ObjectGuid caster)
    {
        return Count(target, caster, false);
    }

    bool HasOwn(Unit const* target, ObjectGuid caster)
    {
        return Count(target, caster, true) != 0;
    }
}
