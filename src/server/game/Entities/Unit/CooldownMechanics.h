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

#ifndef __COOLDOWNMECHANICS_H
#define __COOLDOWNMECHANICS_H

#include "SpellHistory.h"

class Player;

/*
 * Fork helpers on top of SpellHistory (upstream #28578) for the class rework scripts, keeping what the old
 * Player cooldown API did where SpellHistory's own calls differ. SpellHistory stores a category cooldown once, on the
 * spell that started it; the old API wrote an entry on every spell of the category.
 */
namespace CooldownMechanics
{
    // Game-time ms (GameTime::GetGameTimeMS) at which a cooldown entry ends; in the past once it has ended. Both clocks
    // advance together in GameTime::UpdateGameTimers.
    uint32 GetCooldownEndMs(SpellHistory::CooldownEntry const& entry);

    // spellId is ready now and the client is told, even when nothing was stored (the old
    // RemoveSpellCooldown(id, true)). A category lock another spell of its family holds (another rank, Explosive Shot
    // for Arcane Shot) stops locking the category; that spell keeps its own cooldown.
    void ResetSpellCooldown(Player* player, uint32 spellId);

    // Every stored cooldown of the category is dropped and the client clears every spell of it (the old
    // RemoveCategoryCooldown).
    void ResetCategoryCooldown(Player* player, uint32 categoryId);
}

#endif
