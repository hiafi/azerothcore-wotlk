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
}
