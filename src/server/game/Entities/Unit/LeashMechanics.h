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

#ifndef __LEASHMECHANICS_H
#define __LEASHMECHANICS_H

class Creature;
struct Position;

/*
 * Per-creature leash override for open-world raid bosses (world-bosses-t1-build CORE-L, handoff section 3.2.4; leash
 * anchored on the pull point, user ruling 2026-12-02). Stock Creature::CanCreatureAttack leashes a creature on its own
 * 2D distance to the idle slot's reset position (the waypoint node it walks toward) or its home position, within
 * CONFIG_CREATURE_LEASH_RADIUS. An override replaces that anchor and radius for one creature; with no override every
 * creature behaves as stock. The override lives in the creature's CustomData, so it needs no Creature.h edit.
 * The owner (a boss script) sets it at the pull and clears it on evade, death and reset. Open world only: the hook
 * sits after CanCreatureAttack's dungeon early return, so an override set in an instance has no effect. Append-only.
 */
namespace LeashMechanics
{
    // Anchors `creature`'s leash on `anchor` (2D; z is kept for callers) with `radius` yards, replacing any earlier
    // override. A radius <= 0 clears the override instead. No-op on a null creature.
    void Set(Creature* creature, Position const& anchor, float radius);

    // Removes the override; the creature leashes as stock again. No-op on a null creature or with no override.
    void Clear(Creature* creature);

    // True when `creature` has an override: writes its anchor to x, y, z and its radius to `radius`. False (outputs
    // untouched) on a null creature or with no override. Read by one line in Creature::CanCreatureAttack.
    bool Resolve(Creature const* creature, float& x, float& y, float& z, float& radius);
}

#endif
