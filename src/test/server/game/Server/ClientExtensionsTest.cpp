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
#include "Opcodes.h"
#include "Player.h"
#include "WorldPacket.h"
#include "gtest/gtest.h"

using namespace ClientExtensions;

TEST(ClientExtensionsTest, OpcodesAreAboveTheTC9Range)
{
    EXPECT_EQ(uint32(SMSG_EXT_SPELLMODS), 0x521u);
    EXPECT_EQ(uint32(CMSG_EXT_HELLO), 0x522u);
    EXPECT_EQ(uint32(NUM_MSG_TYPES), 0x523u);
}

TEST(ClientExtensionsTest, ResetPacketIsOneByte)
{
    WorldPacket data;
    BuildSpellModsReset(data);

    EXPECT_EQ(data.GetOpcode(), uint16(SMSG_EXT_SPELLMODS));
    ASSERT_EQ(data.size(), 1u);
    EXPECT_EQ(data.read<uint8>(), uint8(SPELLMODS_CMD_RESET));
}

TEST(ClientExtensionsTest, OpPacketLayout)
{
    std::vector<SpellModEntry> entries(2);
    entries[0].Family = 3;
    entries[0].Mask[0] = 0x00000010;
    entries[0].Mask[1] = 0x20000000;
    entries[0].Mask[2] = 0x80000001;
    entries[0].Type = 0;
    entries[0].Value = -150;
    entries[0].SpellId = 200100;
    entries[1].Family = 0;
    entries[1].Type = 1;
    entries[1].Value = 25;
    entries[1].SpellId = 54277;

    WorldPacket data;
    BuildSpellModsOp(data, SPELLMOD_COST, entries);

    EXPECT_EQ(data.GetOpcode(), uint16(SMSG_EXT_SPELLMODS));
    ASSERT_EQ(SPELLMODS_ENTRY_WIRE_SIZE, 25u);
    ASSERT_EQ(data.size(), size_t(1 + 1 + 2 + 2 * 25));

    EXPECT_EQ(data.read<uint8>(), uint8(SPELLMODS_CMD_SET_OP));
    EXPECT_EQ(data.read<uint8>(), uint8(SPELLMOD_COST));
    EXPECT_EQ(data.read<uint16>(), uint16(2));

    EXPECT_EQ(data.read<uint32>(), 3u);
    EXPECT_EQ(data.read<uint32>(), 0x00000010u);
    EXPECT_EQ(data.read<uint32>(), 0x20000000u);
    EXPECT_EQ(data.read<uint32>(), 0x80000001u);
    EXPECT_EQ(data.read<uint8>(), uint8(0));
    EXPECT_EQ(data.read<int32>(), -150);
    EXPECT_EQ(data.read<uint32>(), 200100u);

    EXPECT_EQ(data.read<uint32>(), 0u);
    EXPECT_EQ(data.read<uint32>(), 0u);
    EXPECT_EQ(data.read<uint32>(), 0u);
    EXPECT_EQ(data.read<uint32>(), 0u);
    EXPECT_EQ(data.read<uint8>(), uint8(1));
    EXPECT_EQ(data.read<int32>(), 25);
    EXPECT_EQ(data.read<uint32>(), 54277u);
}

TEST(ClientExtensionsTest, AdvertisePacketLayout)
{
    WorldPacket data;
    BuildSpellModsAdvertise(data, SERVER_EXT_VERSION, FEATURE_FAMILY_SPELLMODS);

    EXPECT_EQ(data.GetOpcode(), uint16(SMSG_EXT_SPELLMODS));
    ASSERT_EQ(data.size(), 9u);
    EXPECT_EQ(data.read<uint8>(), uint8(SPELLMODS_CMD_ADVERTISE));
    EXPECT_EQ(data.read<uint32>(), 1u);
    EXPECT_EQ(data.read<uint32>(), uint32(FEATURE_FAMILY_SPELLMODS));
}

TEST(ClientExtensionsTest, EmptyOpListIsStillAValidReplace)
{
    WorldPacket data;
    BuildSpellModsOp(data, SPELLMOD_DAMAGE, {});

    ASSERT_EQ(data.size(), 4u);
    EXPECT_EQ(data.read<uint8>(), uint8(SPELLMODS_CMD_SET_OP));
    EXPECT_EQ(data.read<uint8>(), uint8(SPELLMOD_DAMAGE));
    EXPECT_EQ(data.read<uint16>(), uint16(0));
}

TEST(ClientExtensionsTest, MakeSpellModEntryMapsTypeAndMask)
{
    SpellModifier mod;
    mod.op = SPELLMOD_CASTING_TIME;
    mod.type = SPELLMOD_PCT;
    mod.value = -30;
    mod.mask = flag96(1, 2, 3);
    mod.spellId = 54274;

    SpellModEntry pct = MakeSpellModEntry(mod, 8);
    EXPECT_EQ(pct.Family, 8u);
    EXPECT_EQ(pct.Mask[0], 1u);
    EXPECT_EQ(pct.Mask[1], 2u);
    EXPECT_EQ(pct.Mask[2], 3u);
    EXPECT_EQ(pct.Type, 1);
    EXPECT_EQ(pct.Value, -30);
    EXPECT_EQ(pct.SpellId, 54274u);

    mod.type = SPELLMOD_FLAT;
    EXPECT_EQ(MakeSpellModEntry(mod, 8).Type, 0);
}
