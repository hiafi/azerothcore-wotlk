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

// Custom: classless enchants W1, Hot Hands: the hook functions called from other files (EnchantHotHands.h).

#include "EnchantHotHands.h"
#include "MysticEnchants.h"
#include "SpellAuraEffects.h"
#include "Unit.h"

namespace MysticEnchants::HotHands
{
    float MasteryFactor(Unit const* caster)
    {
        if (!IsClauseActive(caster, ENCHANT_HOT_HANDS, CLAUSE_ENGINE))
            return 1.0f;

        AuraEffect const* cut = caster->GetAuraEffect(SPELL_HOT_HANDS_AURA, EFFECT_0);
        return MasteryFactor(true, cut ? cut->GetAmount() : DEFAULT_MASTERY_CUT_PCT);
    }
}
