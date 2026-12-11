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

#include "ClientExtensions.h"
#include "Log.h"
#include "Opcodes.h"
#include "Player.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "World.h"
#include "WorldConfig.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>
#include <limits>

namespace ClientExtensions
{
    SpellModEntry MakeSpellModEntry(SpellModifier const& mod, uint32 family)
    {
        flag96 mask = mod.mask; // flag96 only has a non-const operator[]

        SpellModEntry entry;
        entry.Family = family;
        entry.Mask[0] = mask[0];
        entry.Mask[1] = mask[1];
        entry.Mask[2] = mask[2];
        entry.Type = mod.type == SPELLMOD_PCT ? 1 : 0;
        entry.Value = mod.value;
        entry.SpellId = mod.spellId;
        return entry;
    }

    void BuildSpellModsReset(WorldPacket& data)
    {
        data.Initialize(SMSG_EXT_SPELLMODS, 1);
        data << uint8(SPELLMODS_CMD_RESET);
    }

    void BuildSpellModsOp(WorldPacket& data, uint8 op, std::vector<SpellModEntry> const& entries)
    {
        uint16 const count = uint16(std::min<std::size_t>(entries.size(), std::numeric_limits<uint16>::max()));

        data.Initialize(SMSG_EXT_SPELLMODS, 1 + 1 + 2 + count * SPELLMODS_ENTRY_WIRE_SIZE);
        data << uint8(SPELLMODS_CMD_SET_OP);
        data << uint8(op);
        data << uint16(count);

        for (uint16 i = 0; i < count; ++i)
        {
            SpellModEntry const& entry = entries[i];
            data << uint32(entry.Family);
            data << uint32(entry.Mask[0]);
            data << uint32(entry.Mask[1]);
            data << uint32(entry.Mask[2]);
            data << uint8(entry.Type);
            data << int32(entry.Value);
            data << uint32(entry.SpellId);
        }
    }

    void BuildSpellModsAdvertise(WorldPacket& data, uint32 version, uint32 features)
    {
        data.Initialize(SMSG_EXT_SPELLMODS, 1 + 4 + 4);
        data << uint8(SPELLMODS_CMD_ADVERTISE);
        data << uint32(version);
        data << uint32(features);
    }

    void SendAdvertise(Player* player)
    {
        WorldSession* session = player->GetSession();

        // bots have no socket; a player not in world (a transfer started during login) gets it after the worldport ack
        if (!sWorld->getBoolConfig(CONFIG_CLIENT_EXT_FAMILY_SPELLMODS) || session->IsSocketClosed() ||
            !player->IsInWorld())
            return;

        WorldPacket data;
        BuildSpellModsAdvertise(data, SERVER_EXT_VERSION, FEATURE_FAMILY_SPELLMODS);
        session->SendPacket(&data);
    }

    static void SendOp(Player* player, uint8 op)
    {
        std::vector<SpellModEntry> entries;

        for (SpellModifier const* mod : player->GetSpellModList(op))
        {
            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(mod->spellId);
            if (!spellInfo)
                continue;

            entries.push_back(MakeSpellModEntry(*mod, spellInfo->SpellFamilyName));
        }

        WorldPacket data;
        BuildSpellModsOp(data, op, entries);
        player->SendDirectMessage(&data);
    }

    void SendSpellModsForOp(Player* player, uint32 op)
    {
        WorldSession* session = player->GetSession();
        if (!session || !session->HasFamilySpellModsClient() || op >= SPELLMODS_MAX_OPS)
            return;

        SendOp(player, uint8(op));
    }

    void SendFullSpellMods(Player* player)
    {
        WorldPacket reset;
        BuildSpellModsReset(reset);
        player->SendDirectMessage(&reset);

        for (uint8 op = 0; op < SPELLMODS_MAX_OPS; ++op)
            if (!player->GetSpellModList(op).empty())
                SendOp(player, op);
    }
}

void WorldSession::HandleClientExtHelloOpcode(WorldPacket& recvData)
{
    // Guard short packets: {uint32 extVersion, uint32 features}
    if (recvData.size() < sizeof(uint32) * 2)
        return;

    uint32 extVersion;
    uint32 features;
    recvData >> extVersion >> features;

    LOG_DEBUG("network", "CMSG_EXT_HELLO from account {}: version {}, features {:#x}", GetAccountId(), extVersion,
        features);

    // Switched off by a config reload: leave the session as it is. A marked session keeps its updates until logout, so
    // the client never sits in family mode with a list that stopped updating.
    if (!sWorld->getBoolConfig(CONFIG_CLIENT_EXT_FAMILY_SPELLMODS))
        return;

    // Only protocol version 1 is spoken. A client of another version gets stock packets, as if it never said hello.
    if (extVersion != ClientExtensions::SERVER_EXT_VERSION)
    {
        LOG_INFO("network", "CMSG_EXT_HELLO from account {}: unsupported extension version {}, ignored", GetAccountId(),
            extVersion);
        return;
    }

    // Every loading screen says hello again. A marked session already has the full state and has mirrored every change
    // since (the client only drops its state at login, which starts an unmarked session), so a repeat sends nothing and
    // can never unmark the session.
    if (_familySpellModsClient)
        return;

    if (!(features & ClientExtensions::FEATURE_FAMILY_SPELLMODS))
        return;

    _familySpellModsClient = true;
    ClientExtensions::SendFullSpellMods(_player);
}
