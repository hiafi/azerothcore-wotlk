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

// Custom: classless enchants W1, Warden of Demonreach - pins the pure rules (EnchantWarden.h). No Player or world is
// needed.

#include "EnchantWarden.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"
#include <limits>

namespace
{
using namespace MysticEnchants;
using namespace MysticEnchants::Warden;

TEST(EnchantWardenTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(Warden::SPELL_WARDEN_AURA,
              226400u + 20u * (ENCHANT_WARDEN - ENCHANT_MIDNIGHT_FLAMES));
}

TEST(EnchantWardenTest, TheSpellsAreInTheBlock)
{
    for (uint32 spell : { SPELL_ARCTIS, SPELL_FUEGO, SPELL_EMPOWERED_ARCTIS, SPELL_EMPOWERED_FUEGO })
    {
        EXPECT_GT(spell, uint32(SPELL_WARDEN_AURA));
        EXPECT_LT(spell, uint32(SPELL_WARDEN_AURA) + 20u);
    }
}

TEST(EnchantWardenTest, EachBoltEmpowersTheOther)
{
    EXPECT_EQ(EmpowerGrantedBy(SPELL_ARCTIS), uint32(SPELL_EMPOWERED_FUEGO));
    EXPECT_EQ(EmpowerGrantedBy(SPELL_FUEGO), uint32(SPELL_EMPOWERED_ARCTIS));
    EXPECT_EQ(EmpowerOf(SPELL_ARCTIS), uint32(SPELL_EMPOWERED_ARCTIS));
    EXPECT_EQ(EmpowerOf(SPELL_FUEGO), uint32(SPELL_EMPOWERED_FUEGO));
}

TEST(EnchantWardenTest, OtherSpellsGetNoEmpower)
{
    for (uint32 spell : { 0u, 116u, 133u, 11366u, uint32(SPELL_WARDEN_AURA), uint32(SPELL_EMPOWERED_ARCTIS) })
    {
        EXPECT_EQ(EmpowerOf(spell), 0u) << spell;
        EXPECT_EQ(EmpowerGrantedBy(spell), 0u) << spell;
    }
}

TEST(EnchantWardenTest, AnEmpowerReachesItsOwnBoltOnly)
{
    EXPECT_TRUE(EmpowerReaches(SPELL_EMPOWERED_ARCTIS, SPELL_ARCTIS));
    EXPECT_TRUE(EmpowerReaches(SPELL_EMPOWERED_FUEGO, SPELL_FUEGO));
    EXPECT_FALSE(EmpowerReaches(SPELL_EMPOWERED_ARCTIS, SPELL_FUEGO));
    EXPECT_FALSE(EmpowerReaches(SPELL_EMPOWERED_FUEGO, SPELL_ARCTIS));
    // Frostbolt, Fireball, Pyroblast and a spell with no empower: nothing else is reached, and no other modifier is
    // forced onto the bolts.
    for (uint32 spell : { 116u, 133u, 11366u, 0u })
    {
        EXPECT_FALSE(EmpowerReaches(SPELL_EMPOWERED_ARCTIS, spell)) << spell;
        EXPECT_FALSE(EmpowerReaches(SPELL_EMPOWERED_FUEGO, spell)) << spell;
    }
    EXPECT_FALSE(EmpowerReaches(0u, SPELL_ARCTIS));
    EXPECT_FALSE(EmpowerReaches(12345u, SPELL_FUEGO));
}

TEST(EnchantWardenTest, TheDotIsRaisedByThePercent)
{
    EXPECT_EQ(RaisedDot(400, 25), 500);
    EXPECT_EQ(RaisedDot(3, 25), 3);
    EXPECT_EQ(RaisedDot(400, 0), 400);
    EXPECT_EQ(RaisedDot(400, -10), 400);
    EXPECT_EQ(RaisedDot(0, 25), 0);
    EXPECT_EQ(RaisedDot(2000000000, 25), std::numeric_limits<int32>::max());
}

TEST(EnchantWardenTest, TheHotStreakClauseComesSecond)
{
    EXPECT_EQ(CLAUSE_BOLTS, 1);
    EXPECT_EQ(CLAUSE_NO_HOT_STREAK, 2);
}
}
