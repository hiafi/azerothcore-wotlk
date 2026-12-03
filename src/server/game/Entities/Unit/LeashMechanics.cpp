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

// Custom: world-bosses-t1-build CORE-L (handoff section 3.2.4; user ruling 2026-12-02) - fork file, not upstream.

#include "LeashMechanics.h"
#include "Creature.h"
#include "DataMap.h"
#include "Position.h"
#include <string>

namespace LeashMechanics
{
    namespace
    {
        // One string for the process: DataMap takes std::string const&, and Resolve runs on every open-world
        // CanCreatureAttack, so a char const* key would build a heap temporary (23 chars, past SSO) each call.
        std::string const KEY = "LeashMechanics.Override";

        struct Override : DataMap::Base
        {
            Override(float x, float y, float z, float radius) : X(x), Y(y), Z(z), Radius(radius) { }

            float X;
            float Y;
            float Z;
            float Radius;
        };
    }

    void Set(Creature* creature, Position const& anchor, float radius)
    {
        if (!creature)
            return;

        if (radius <= 0.0f)
        {
            Clear(creature);
            return;
        }

        creature->CustomData.Set(KEY,
            new Override(anchor.GetPositionX(), anchor.GetPositionY(), anchor.GetPositionZ(), radius));
    }

    void Clear(Creature* creature)
    {
        if (creature)
            creature->CustomData.Erase(KEY);
    }

    bool Resolve(Creature const* creature, float& x, float& y, float& z, float& radius)
    {
        if (!creature)
            return false;

        Override const* data = creature->CustomData.Get<Override>(KEY);
        if (!data)
            return false;

        x = data->X;
        y = data->Y;
        z = data->Z;
        radius = data->Radius;
        return true;
    }
}
