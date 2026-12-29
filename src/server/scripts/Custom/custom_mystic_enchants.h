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

// Custom: the links between the saved builds script (custom_saved_builds.cpp, H5) and the enchants script
// (custom_mystic_enchants.cpp, H4): an H4 enchant slot is part of the build on (183A).

#ifndef CUSTOM_MYSTIC_ENCHANTS_H
#define CUSTOM_MYSTIC_ENCHANTS_H

#include "SavedBuilds.h"
#include <optional>
#include <string>
#include <string_view>

class Player;

namespace CustomSavedBuilds
{
    // The enchant slots text of the build on (the active row's enchants column is their only copy), reading the
    // player's builds first if they are not read yet. Null for a player without a client (no builds).
    std::string const* ActiveEnchants(Player* player);

    // The same text straight from the characters database, for the load (OnPlayerLoadFromDB), when the talents and
    // purchases a first build is made from are not read yet: nothing is created, repaired or kept. Nothing for a player
    // without a client or a character with no builds.
    std::optional<std::string> PeekActiveEnchants(Player const* player);

    // Stores `enchants` as the build on's slots and writes them to its row. False for a player without a client.
    bool SetActiveEnchants(Player* player, std::string const& enchants);

    // The H5 swap rules for an edit of the build on (SavedBuilds::CheckEdit): busy, dead, combat, flying, battleground,
    // boss dead.
    SavedBuilds::Code CheckEdit(Player const* player);
}

namespace CustomMysticEnchants
{
    // The reserved step of a build load (after the talents and purchases, before focus and glyphs): the loaded build's
    // enchant auras replace the old build's, and the window gets the new slots and clause masks.
    void ApplyLoadedBuild(Player* player, std::string_view enchants);

    // After a focus change (Hero::ApplyFocus has already moved the clause auras): the window gets the new clause masks.
    void SendClauseMasks(Player* player);
}

#endif
