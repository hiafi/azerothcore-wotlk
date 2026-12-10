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

        data.Initialize(SMSG_EXT_SPELLMODS, 1 + 1 + 2 + count * 21);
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
        }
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

    _familySpellModsClient = (features & ClientExtensions::FEATURE_FAMILY_SPELLMODS)
        && sWorld->getBoolConfig(CONFIG_CLIENT_EXT_FAMILY_SPELLMODS);

    LOG_DEBUG("network", "CMSG_EXT_HELLO from account {}: version {}, features {:#x}, family spellmods {}",
        GetAccountId(), extVersion, features, _familySpellModsClient);

    if (_familySpellModsClient && _player)
        ClientExtensions::SendFullSpellMods(_player);
}
