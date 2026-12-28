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

// Custom: classless enchants W5, the shared pet special attack hook - pins the pure rules (EnchantPetSpecials.h).

#include "EnchantPetSpecials.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants::PetSpecials;

constexpr uint32 HUNTER = 9;
constexpr uint32 D2_STOMP = 0x01000000;

TEST(EnchantPetSpecialsTest, BasicAndCommandedAttacksAreSpecials)
{
    EXPECT_EQ(Classify(HUNTER, BASIC_D2, 16827), Kind::Basic);            // Claw
    EXPECT_EQ(Classify(HUNTER, BASIC_D2, 17253), Kind::Basic);            // Bite
    EXPECT_EQ(Classify(HUNTER, COMMANDED_D2, 201606), Kind::Commanded);   // a commanded attack
    EXPECT_EQ(Classify(HUNTER, COMMANDED_D2 | 0x1, 201667), Kind::Commanded);
    EXPECT_EQ(Classify(HUNTER, BASIC_D2 | COMMANDED_D2, 1), Kind::Basic);
}

TEST(EnchantPetSpecialsTest, KillCommandStompAndOtherFamiliesAreNot)
{
    EXPECT_EQ(Classify(HUNTER, COMMANDED_D2, SPELL_KILL_COMMAND), Kind::None);
    EXPECT_EQ(Classify(HUNTER, BASIC_D2, SPELL_KILL_COMMAND_STRIKE), Kind::None);
    EXPECT_EQ(Classify(HUNTER, D2_STOMP, 201999), Kind::None);
    EXPECT_EQ(Classify(HUNTER, 0, 16827), Kind::None);
    EXPECT_EQ(Classify(8, BASIC_D2, 16827), Kind::None);                  // a rogue spell with the same bit
    EXPECT_EQ(Classify(0, COMMANDED_D2, 201606), Kind::None);
}

TEST(EnchantPetSpecialsTest, OneAttackPerBasicCastOrSlottedCommand)
{
    EXPECT_TRUE(CountsAsAttack(Kind::Basic, false));
    EXPECT_TRUE(CountsAsAttack(Kind::Commanded, true));
    EXPECT_FALSE(CountsAsAttack(Kind::Commanded, false));                 // a splash, pulse or multi-hit helper
    EXPECT_FALSE(CountsAsAttack(Kind::None, true));
}
}
