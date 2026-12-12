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

// Custom: Classless Hero HC2 - fork file, not upstream.

#include "HeroMechanics.h"
#include "Player.h"
#include "SpellMgr.h"

namespace Hero
{
    bool IsHero(Unit const* unit)
    {
        return unit && unit->IsPlayer() && IsHeroClass(unit->getClass());
    }

    bool IsRunelessPlayer(Unit const* unit)
    {
        Player const* player = unit ? unit->ToPlayer() : nullptr;
        return player && !player->IsClass(CLASS_DEATH_KNIGHT, CLASS_CONTEXT_ABILITY);
    }

    bool KnowsKit(Player const* player, Kit kit)
    {
        // A higher rank learned alone (a GM .learn) leaves the first rank out of the spell map, so walk each chain.
        for (uint32 firstRank : GetKitKeySpells(kit))
            for (uint32 spellId = firstRank; spellId; spellId = sSpellMgr->GetNextSpellInChain(spellId))
                if (player->HasSpell(spellId))
                    return true;

        return false;
    }

    Optional<bool> AnswerIsClass(Player const* hero, Classes playerClass, ClassContext context)
    {
        return AnswerIsClass(playerClass, context, hero->GetShapeshiftForm(),
            [hero](Kit kit) { return KnowsKit(hero, kit); });
    }

    bool GetsRangedWeaponAttackPower(Player const* player)
    {
        return IsHero(player) || player->IsClass(CLASS_HUNTER, CLASS_CONTEXT_STATS);
    }
}
