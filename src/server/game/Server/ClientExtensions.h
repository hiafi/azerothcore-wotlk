/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef ACORE_CLIENT_EXTENSIONS_H
#define ACORE_CLIENT_EXTENSIONS_H

#include "Define.h"
#include <cstddef>
#include <vector>

class Player;
class WorldPacket;
struct SpellModifier;

// Server side of the client extension DLL: family-aware spell modifiers.
//
// The stock 0x266/0x267 packets carry one summed value per (spell family bit, op) and the 3.3.5a client cannot tell
// which class a modifier belongs to. A client that says CMSG_EXT_HELLO with FEATURE_FAMILY_SPELLMODS receives the
// individual modifiers instead, so it can mirror Player::ApplySpellMod. Stock packets are always sent unchanged.
//
// The handshake is server-first: each time the player enters the world the server advertises (cmd 2), and only a DLL
// client that received it says hello. A stock client drops the unknown opcode, and a DLL client never sends 0x522 to a
// server that does not know it.
namespace ClientExtensions
{
    constexpr uint32 SERVER_EXT_VERSION = 1;

    enum Feature : uint32
    {
        FEATURE_FAMILY_SPELLMODS = 0x00000001
    };

    enum SpellModsCommand : uint8
    {
        SPELLMODS_CMD_RESET     = 0, // clear all modifiers and switch the client to family mode
        SPELLMODS_CMD_SET_OP    = 1, // replace the modifier list of one op
        SPELLMODS_CMD_ADVERTISE = 2  // the server speaks the extension protocol: {uint32 version, uint32 features}
    };

    // Ops the client reads. Server ops at or above this are never sent.
    constexpr uint8 SPELLMODS_MAX_OPS = 31;

    // One modifier as it goes on the wire. Type: 0 = flat, 1 = pct. SpellId is the owning aura's spell, so the client
    // can tell which entries of different ops come from the same aura (HasSpellModApplied for pct GLOBAL_COOLDOWN).
    struct SpellModEntry
    {
        uint32 Family = 0;
        uint32 Mask[3] = { 0, 0, 0 };
        uint8 Type = 0;
        int32 Value = 0;
        uint32 SpellId = 0;
    };

    constexpr std::size_t SPELLMODS_ENTRY_WIRE_SIZE = 4 + 12 + 1 + 4 + 4;

    SpellModEntry MakeSpellModEntry(SpellModifier const& mod, uint32 family);

    // SMSG_EXT_SPELLMODS builders
    void BuildSpellModsReset(WorldPacket& data);
    void BuildSpellModsOp(WorldPacket& data, uint8 op, std::vector<SpellModEntry> const& entries);
    void BuildSpellModsAdvertise(WorldPacket& data, uint32 version, uint32 features);

    // Sends cmd 2 when the feature is enabled and the session has a client. Called each time the player is added to a
    // map (login, far teleport, reconnect).
    void SendAdvertise(Player* player);

    // Sends cmd 1 for one op with the player's current modifier list, if the session opted in.
    void SendSpellModsForOp(Player* player, uint32 op);

    // Sends cmd 0, then cmd 1 for every non-empty op.
    void SendFullSpellMods(Player* player);
}

#endif
