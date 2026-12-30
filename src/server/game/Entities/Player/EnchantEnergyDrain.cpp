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

// Custom: classless enchants W10, the energy drain: the world side (EnchantEnergyDrain.h).

#include "EnchantEnergyDrain.h"
#include "Unit.h"

namespace MysticEnchants::EnergyDrain
{
    int32 Drain(Unit* unit, int32 cost)
    {
        int32 const taken = Taken(int32(unit->GetPower(POWER_ENERGY)), cost);
        return taken ? -unit->ModifyPower(POWER_ENERGY, -taken) : 0;
    }
}
