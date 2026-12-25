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

// Custom: classless enchants W1, Consumed by Fire: the hook functions called from other files
// (EnchantConsumedByFire.h).

#include "EnchantConsumedByFire.h"
#include "MysticEnchants.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace MysticEnchants::ConsumedByFire
{
    bool ImmolateTriggersBackdraft(Unit const* owner, ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && eventInfo.GetActor() == owner && TriggersBackdraft(OriginalOf(spellInfo->Id)) &&
            IsClauseActive(owner, ENCHANT_CONSUMED_BY_FIRE, CLAUSE_IMMOLATE_BACKDRAFT);
    }
}
