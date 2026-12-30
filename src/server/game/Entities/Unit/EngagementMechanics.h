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

#ifndef __ENGAGEMENTMECHANICS_H
#define __ENGAGEMENTMECHANICS_H

#include "ObjectGuid.h"
#include <list>

class Creature;
class Player;
class Unit;
class WorldObject;
struct Position;

/*
 * Class-neutral "in combat with the owner or the owner's group" helpers for summons that must never pull idle
 * mobs (shaman-rework SH0b; T0b section 5). Append-only.
 *
 * Extra targets of an ability the player uses follow the splash rule below, so the ability can open a fight. Summons
 * that pick their own targets, damage over time that spreads by itself and auras that pulse around a moving player
 * keep to IsEngagedWithOwnerOrGroup.
 */
namespace Engagement
{
    // True when `hostile` is in combat with `owner` or any member of the owner's group. A unit hit by the owner's
    // totem, guardian or pet counts: Unit::AtTargetAttacked also engages the attacker's owner. False on null input.
    bool IsEngagedWithOwnerOrGroup(Unit const* hostile, Player const* owner);

    // Every candidate must be alive, on the summon's map, a valid attack target for `summon`, within `range` of it
    // and engaged with the owner or group. Order: the preferred target, else the owner's current target, else the
    // nearest such hostile in line of sight of `summon`. Never pulls; nullptr when nothing qualifies (or on null
    // input).
    Unit* SelectEngagedTarget(Creature* summon, Player* owner, ObjectGuid preferred, float range);

    // How far from the main target (or the spot) an enemy outside combat may stand and still be an extra target.
    constexpr float OPENING_RADIUS_YD = 8.0f;

    // The facts the splash rule reads about an enemy outside combat.
    struct OpeningSigns
    {
        bool attackable = false;
        bool playerSide = false;    // a player, or a unit a player controls
        bool critterOrTotem = false;
        bool evading = false;
        bool hostile = false;       // red to the attacker
        bool mainIsNeutral = false; // the main target is not red either, e.g. a training dummy
        bool breakableControl = false;
        bool inReach = false;       // within OPENING_RADIUS_YD and in line of sight
    };

    constexpr bool MayOpenOn(OpeningSigns const& signs)
    {
        return signs.attackable && !signs.playerSide && !signs.critterOrTotem && !signs.evading &&
            (signs.hostile || signs.mainIsNeutral) && !signs.breakableControl && signs.inReach;
    }

    // The splash rule: true when `target` is in combat with the attacker's player or the group, or is outside combat
    // and MayOpenOn allows it. The reach is measured from `main`, the ability's main target; null means the attacker.
    // `main` itself always passes. The caller still checks the ability's own range and that the target is alive and
    // attackable. An attacker without a player falls back to "in combat with the attacker".
    bool IsSplashTarget(Unit const* target, Unit const* attacker, Unit const* main);

    // The same for an ability placed on the ground, or one whose main target may be gone: reach and line of sight are
    // measured from `center`.
    bool IsSplashTargetAt(Unit const* target, Unit const* attacker, Position const& center);

    // Puts a living target that is not yet in combat with the attacker into it, as a landed hostile spell does. For
    // what does not do so itself: Unit::AddAura, and spells with SPELL_ATTR1_NO_THREAT.
    void StartFight(Unit* attacker, Unit* target);

    // Drops everything from `targets` that is not a splash target.
    void KeepSplashTargets(std::list<WorldObject*>& targets, Unit const* attacker, Unit const* main);
    void KeepSplashTargetsAt(std::list<WorldObject*>& targets, Unit const* attacker, Position const& center);
}

#endif
