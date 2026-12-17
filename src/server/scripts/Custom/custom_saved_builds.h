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

// Custom: the link between the talent window (custom_talent_ui.cpp) and the saved builds script
// (custom_saved_builds.cpp), Class Advancement UI H6: a plan changes the build on with the talent steps of a build
// load.

#ifndef CUSTOM_SAVED_BUILDS_H
#define CUSTOM_SAVED_BUILDS_H

#include "SavedBuilds.h"
#include <vector>

class Player;

namespace CustomSavedBuilds
{
    // The active talent group's talents become `talents` (target ranks; with `reset`, resetTalents first, every point
    // refunded, as a load does), then `purchases` (one member spell each) are bought: the load's fixpoint loop, so a
    // talent ability is bought once its tree has the points and a talent depending on it is learned after. Then the
    // sweeps of a load (with `reset`), the free talent points and, after a reset or a purchase, the post-swap refreshes
    // (OnPlayerAfterSpecSlotChanged, the CABL state too). Returns what could not be learned or bought; nothing is
    // undone here.
    // A respec of the build on (a Reset, a talent removal): the edit rules (CheckEdit, custom_mystic_enchants.h), and
    // not while a spell is being cast (the cast would finish with a spell the respec took away).
    SavedBuilds::Code CheckRespec(Player const* player);

    SavedBuilds::Leftovers ApplyTalentChange(Player* player, std::vector<SavedBuilds::TalentRank> talents,
                                             std::vector<uint32> const& purchases, bool reset);
}

#endif
