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

// Custom: classless enchants W6, Templar of Flame - pins the pure rules (EnchantTemplarOfFlame.h). No Player or world
// is needed.

#include "EnchantTemplarOfFlame.h"
#include "MysticEnchants.h"
#include "PaladinMechanics.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantTemplarOfFlameTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(TemplarOfFlame::SPELL_TEMPLAR_OF_FLAME_AURA,
              227350u + 20u * (ENCHANT_TEMPLAR_OF_FLAME - ENCHANT_TEMPLAR_OF_FLAME));
}

// The seventh seal type (W6 WP1): after the six stock types, before Count, so the stock values are unchanged.
TEST(EnchantTemplarOfFlameTest, FervorIsTheSeventhSealType)
{
    EXPECT_EQ(uint8(Paladin::SealType::Righteousness), 0);
    EXPECT_EQ(uint8(Paladin::SealType::Wisdom), 5);
    EXPECT_EQ(uint8(Paladin::SealType::Fervor), 6);
    EXPECT_EQ(uint8(Paladin::SealType::Count), 7);
    EXPECT_EQ(Paladin::SealType::None, Paladin::SealType::Count);
}

TEST(EnchantTemplarOfFlameTest, TheFervorSpellsFollowTheAura)
{
    EXPECT_EQ(TemplarOfFlame::SPELL_SEAL_OF_FERVOR, TemplarOfFlame::SPELL_TEMPLAR_OF_FLAME_AURA + 1);
    EXPECT_EQ(TemplarOfFlame::SPELL_SEAL_OF_FERVOR_HIT, 227352u);
    EXPECT_EQ(TemplarOfFlame::SPELL_SEAL_OF_FERVOR_HIT_NORMALIZED, 227353u);
    EXPECT_EQ(TemplarOfFlame::SPELL_PRIMED_FERVOR, 227354u);
    EXPECT_EQ(TemplarOfFlame::SPELL_UNLEASH_FERVOR, 227355u);
    EXPECT_EQ(TemplarOfFlame::SPELL_UNLEASH_FERVOR_AOE, 227356u);
    EXPECT_EQ(TemplarOfFlame::SPELL_FERVOR_BURN, 227357u);
    EXPECT_EQ(TemplarOfFlame::SPELL_FERVOR_ECHO, 227358u);
}

TEST(EnchantTemplarOfFlameTest, TheClausesAreSealThenSpread)
{
    EXPECT_EQ(TemplarOfFlame::CLAUSE_SEAL, 1);
    EXPECT_EQ(TemplarOfFlame::CLAUSE_SPREAD, 2);
    EXPECT_EQ(TemplarOfFlame::SPELL_FLAMESTRIKE, 2120u);
}

// Deliverance's burn takes the stock AoE share (Deliverance of Righteousness 30 / Judgement of Righteousness 81.2175);
// Judgement's burn takes the unleash's own multiplier only.
TEST(EnchantTemplarOfFlameTest, TheBurnScalesLikeTheUnleash)
{
    EXPECT_FLOAT_EQ(TemplarOfFlame::BurnMultiplier(1.0f, false), 1.0f);
    EXPECT_FLOAT_EQ(TemplarOfFlame::BurnMultiplier(2.0f, false), 2.0f);     // 10 stacks: x2
    EXPECT_NEAR(TemplarOfFlame::DELIVERANCE_BURN_RATIO, 0.36938f, 1e-4f);
    EXPECT_FLOAT_EQ(TemplarOfFlame::BurnMultiplier(2.0f, true), 2.0f * 30.0f / 81.2175f);
}

TEST(EnchantTemplarOfFlameTest, TheBurnSpreadsOnlyFromYourOwnFlamestrike)
{
    EXPECT_TRUE(TemplarOfFlame::SpreadsFrom(true, true));
    EXPECT_FALSE(TemplarOfFlame::SpreadsFrom(true, false));    // not in your Flamestrike (another mage's or none)
    EXPECT_FALSE(TemplarOfFlame::SpreadsFrom(false, true));    // died to the unleash
}

TEST(EnchantTemplarOfFlameTest, TheSpreadReachesEnemiesInAnyFlamestrikeWithin8Yards)
{
    EXPECT_FLOAT_EQ(TemplarOfFlame::SPREAD_RADIUS, 8.0f);
    EXPECT_TRUE(TemplarOfFlame::TakesSpread(true, true, true, false, 8.0f));
    EXPECT_FALSE(TemplarOfFlame::TakesSpread(true, true, true, false, 8.1f));   // too far
    EXPECT_FALSE(TemplarOfFlame::TakesSpread(true, true, false, false, 2.0f));  // in no Flamestrike
    EXPECT_FALSE(TemplarOfFlame::TakesSpread(true, true, true, true, 2.0f));    // already burned by this unleash
    EXPECT_FALSE(TemplarOfFlame::TakesSpread(true, false, true, false, 2.0f));  // not an enemy
    EXPECT_FALSE(TemplarOfFlame::TakesSpread(false, true, true, false, 2.0f));  // dead
}
}
