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

// Custom: classless enchants W4, Glacial Fury - pins the pure rules (EnchantFuryFrost.h). No Player or world is needed.

#include "EnchantFuryFrost.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantFuryFrostTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(FuryFrost::SPELL_FURY_FROST_AURA,
              227030u + 20u * (ENCHANT_FURY_FROST - ENCHANT_MASTER_OF_SHADOWS));
}

TEST(EnchantFuryFrostTest, TheSpellsAreTheStockOnes)
{
    EXPECT_EQ(FuryFrost::SPELL_BLOODTHIRST, 23881u);
    EXPECT_EQ(FuryFrost::SPELL_WHIRLWIND, 1680u);
    EXPECT_EQ(FuryFrost::SPELL_ICE_LANCE, 30455u);
    EXPECT_EQ(FuryFrost::SPELL_FINGERS_OF_FROST, 74396u);
    EXPECT_EQ(FuryFrost::SPELL_FINGERS_OF_FROST_R1, 44543u);
    EXPECT_EQ(FuryFrost::CLAUSE_FINGERS, 1);
    EXPECT_EQ(FuryFrost::CLAUSE_ENRAGE, 2);
    EXPECT_FLOAT_EQ(FuryFrost::FINGERS_CHANCE_PCT, 20.0f);
}

TEST(EnchantFuryFrostTest, AFingersOfFrostIceLanceCreditsFifteenRage)
{
    // Warrior::AddRagePaid takes power units: 15 rage is 150.
    EXPECT_EQ(FuryFrost::EnrageCreditPower(true, false), 150);
    EXPECT_EQ(FuryFrost::EnrageCreditPower(false, false), 0);
    // A triggered Ice Lance is no cast of yours.
    EXPECT_EQ(FuryFrost::EnrageCreditPower(true, true), 0);
    EXPECT_EQ(FuryFrost::EnrageCreditPower(false, true), 0);
}

TEST(EnchantFuryFrostTest, AnEnragedIceLanceGainsTheEnrageBonus)
{
    EXPECT_EQ(FuryFrost::EnragedHit(1000, 10.0f), 1100);
    EXPECT_EQ(FuryFrost::EnragedHit(1000, 15.0f), 1150);
    EXPECT_EQ(FuryFrost::EnragedHit(999, 12.5f), 1124);    // 1123.875 rounds up
    EXPECT_EQ(FuryFrost::EnragedHit(1000, 0.0f), 1000);
    EXPECT_EQ(FuryFrost::EnragedHit(1000, -5.0f), 1000);
    EXPECT_EQ(FuryFrost::EnragedHit(0, 10.0f), 0);
}
}
