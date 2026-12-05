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

// Custom: dungeon-test-pass HEROIC-8 fix B (user ruling 2026-12-04) - fork file, not upstream.

#include "LandingMechanics.h"
#include "Creature.h"
#include "DataMap.h"
#include "Map.h"
#include "Object.h"
#include "Position.h"
#include <string>

namespace LandingMechanics
{
    namespace
    {
        // One string for the process (DataMap takes std::string const&; read on every rear dest).
        std::string const KEY = "LandingMechanics.LandInFront";

        struct Marker : DataMap::Base
        {
        };
    }

    void SetLandInFront(Creature* creature, bool on)
    {
        if (!creature)
            return;

        if (on)
            creature->CustomData.Set(KEY, new Marker());
        else
            creature->CustomData.Erase(KEY);
    }

    bool LandsInFront(WorldObject const* target)
    {
        if (!target || !target->IsCreature())
            return false;

        return target->CustomData.Get<Marker>(KEY) != nullptr;
    }

    float RearAngle(WorldObject const* target)
    {
        return LandingAngle(PI_F, LandsInFront(target));
    }

    bool MoveRearDestInFront(WorldObject const* caster, WorldObject const* target, Position& pos, float dist,
        float relAngle)
    {
        if (!caster || !target || !IsRearAngle(relAngle) || !LandsInFront(target) || !caster->IsInWorld()
            || caster->GetMap() != target->GetMap())
            return false;

        float destX = 0.0f;
        float destY = 0.0f;
        LandingPoint(target->GetPositionX(), target->GetPositionY(), target->GetOrientation(), dist, relAngle, true,
            destX, destY);
        float destZ = target->GetPositionZ();

        // The collision walk runs from the caster: the target may float in a wall face or over the drop, so a walk
        // from the target could stop at once or never touch the floor.
        if (caster->GetMap()->CheckCollisionAndGetValidCoords(caster, caster->GetPositionX(), caster->GetPositionY(),
            caster->GetPositionZ(), destX, destY, destZ, false))
            pos.Relocate(destX, destY, destZ);
        else
            pos.Relocate(caster->GetPositionX(), caster->GetPositionY(), caster->GetPositionZ());

        pos.SetOrientation(pos.GetAbsoluteAngle(target->GetPositionX(), target->GetPositionY()));
        return true;
    }

    Position NearPositionBehind(WorldObject const* mover, WorldObject* target, float dist)
    {
        Position pos = target->GetPosition();
        if (MoveRearDestInFront(mover, target, pos, dist, PI_F))
            return pos;

        return target->GetNearPosition(dist, PI_F);
    }
}
