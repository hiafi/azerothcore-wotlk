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

// Custom: classless enchants W2, Astral Bomber: the hook functions called from other files (EnchantAstralBomber.h).

#include "EnchantAstralBomber.h"
#include "DruidMechanics.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellHistory.h"

namespace MysticEnchants::AstralBomber
{
    void OnFuryOfElune(Player* caster)
    {
        if (!caster || !IsClauseActive(caster, ENCHANT_ASTRAL_BOMBER, CLAUSE_PLASMA))
            return;

        if (uint32 remaining = caster->GetSpellHistory()->GetRemainingCooldown(SPELL_ASTRAL_PLASMA))
            Druid::ReduceSpellCooldown(caster, SPELL_ASTRAL_PLASMA, FuryOfEluneCut(remaining));
    }
}
