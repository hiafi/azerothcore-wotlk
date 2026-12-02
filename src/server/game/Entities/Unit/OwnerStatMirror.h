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

#ifndef __OWNERSTATMIRROR_H
#define __OWNERSTATMIRROR_H

#include "Define.h"

class Player;
class Unit;

// Custom: gear-scaling S6 (docs/Systems.md section 5, "What they inherit"). The owner's crit, spell haste and
// Versatility as the amounts of a summon's hidden mirror auras (warlock demons, Balance treants, shaman elementals).
// The hunter pet (HunterMechanics.cpp) and DK minion (DeathKnightMechanics.cpp) mirrors keep their own copies.
namespace OwnerStatMirror
{
    // Aura 290 amount: the owner's crit (the higher of the best magic-school spell crit and the melee crit) minus
    // the creature base crit and the crit auras the summon already shares with the owner (raid buffs on a pet).
    // `mirrorSpellId` is the aura that carries the result, left out of the shared sum. Never negative.
    int32 GetCritAmount(Player const* owner, Unit const* summon, uint32 mirrorSpellId);

    // Aura 193 amount: the owner's spell haste (UNIT_MOD_CAST_SPEED, haste rating and casting speed auras) divided by
    // the casting speed auras the summon already shares with the owner (Bloodlust on a pet). Never negative.
    int32 GetHasteAmount(Player const* owner, Unit const* summon, uint32 mirrorSpellId);

    // The owner's Versatility percent: +V damage and healing done, -V/2 damage taken (Systems.md section 2).
    float GetVersatilityPct(Player const* owner);
}

#endif
