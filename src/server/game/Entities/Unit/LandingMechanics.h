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

#ifndef __LANDINGMECHANICS_H
#define __LANDINGMECHANICS_H

#include <cmath>

class Creature;
class WorldObject;
struct Position;

/*
 * Per-creature "land in front of me" marker (dungeon-test-pass HEROIC-8 fix B, user ruling 2026-12-04): a boss that
 * hangs over an edge (Crowd Pummeler in the Gnomeregan glass; later bosses over a drop) has open air at its back, so a
 * teleport or leap to its back strands the player there. A boss script sets the marker at spawn or pull; the spell
 * and script effects below that land behind a target then land in front of a marked one (the collision walk to that
 * point runs from the caster, so a wall between them shortens the hop):
 *   - Spell::SelectImplicitTargetDestTargets, the rear target directions (TARGET_DEST_TARGET_BACK, _BACK_LEFT,
 *     _BACK_RIGHT): Shadowstep and the reworked Ambush teleport 203726, Kill Command's 201704, Warp Strike 201634,
 *     Feral Charge - Cat's leap 49376 and any other rear dest (MoveRearDestInFront);
 *   - the scripted fallbacks that place a unit behind a target by hand (RearAngle, NearPositionBehind).
 * Not covered (walks, not landings): PetAI's chase angle to the target's back and playerbots' "behind" stances and
 * set-behind moves; a marked boss handles those itself (Crowd Pummeler: KeepPetsOffTheGlass and its rescue sweep).
 * The marker lives in the creature's CustomData (no Creature.h edit) and stays until cleared or the creature is gone.
 * The pure angle rules below take no engine headers (host-tested by mod-dungeon-bosses tests/landing_marker_test.cpp).
 * Append-only.
 */
namespace LandingMechanics
{
    // ---- pure rules -------------------------------------------------------------------------------------------------

    constexpr float PI_F = 3.14159265358979323846f;

    // A direction relative to the target's facing that points behind it (back, back-left, back-right).
    inline bool IsRearAngle(float relAngle)
    {
        return std::cos(relAngle) < -1e-3f;
    }

    // The same direction mirrored to the front (back -> front, back-left -> front-left, back-right -> front-right);
    // a front or side direction is returned as is.
    inline float FrontAngle(float relAngle)
    {
        return IsRearAngle(relAngle) ? PI_F - relAngle : relAngle;
    }

    // The relative direction an effect that aims at `relAngle` uses on a target with (`landInFront`) or without the
    // marker.
    inline float LandingAngle(float relAngle, bool landInFront)
    {
        return landInFront ? FrontAngle(relAngle) : relAngle;
    }

    // The 2D point `dist` yards from (x, y) along the target's facing `o` turned by the landing angle.
    inline void LandingPoint(float x, float y, float o, float dist, float relAngle, bool landInFront, float& outX,
        float& outY)
    {
        float const a = o + LandingAngle(relAngle, landInFront);
        outX = x + dist * std::cos(a);
        outY = y + dist * std::sin(a);
    }

    // ---- the marker -------------------------------------------------------------------------------------------------

    // Marks (`on`) or unmarks `creature`. No-op on a null creature.
    void SetLandInFront(Creature* creature, bool on = true);

    // True when `target` is a marked creature (false for a null target, a player, a gameobject).
    bool LandsInFront(WorldObject const* target);

    // "Behind `target`" as a direction relative to its facing: pi, or 0 (in front) on a marked target.
    float RearAngle(WorldObject const* target);

    // A rear dest on a marked target (Spell.cpp's one line): when `target` is marked and `relAngle` points behind it,
    // writes into `pos` the point `dist` yards in front of it (FrontAngle), facing the target, and returns true. The
    // collision walk to that point runs from `caster`, not from the target, so a target standing in a wall or over
    // the drop never pulls the landing off the floor (no valid point: the caster's own spot). False (pos untouched):
    // the stock placement applies.
    bool MoveRearDestInFront(WorldObject const* caster, WorldObject const* target, Position& pos, float dist,
        float relAngle);

    // A scripted "behind the target" spot for `mover` (Kill Command's fallback): MoveRearDestInFront on a marked
    // target, the stock target->GetNearPosition(dist, pi) otherwise.
    Position NearPositionBehind(WorldObject const* mover, WorldObject* target, float dist);
}

#endif
