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

// Custom: classless enchants W1, Frost Bomb - pins the pure rules (EnchantFrostBomb.h). No Player or world is needed.

#include "EnchantFrostBomb.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;
using namespace MysticEnchants::FrostBomb;

TEST(EnchantFrostBombTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(FrostBomb::SPELL_FROST_BOMB_AURA,
              226400u + 20u * (ENCHANT_FROST_BOMB - ENCHANT_MIDNIGHT_FLAMES));
}

TEST(EnchantFrostBombTest, TheSpellsFollowTheAura)
{
    EXPECT_EQ(SPELL_FROST_BOMB, SPELL_FROST_BOMB_AURA + 1);
    EXPECT_EQ(SPELL_FROST_BOMB_WAVE, SPELL_FROST_BOMB_AURA + 2);
    EXPECT_EQ(SPELL_FROST_BOMB_BLAST, SPELL_FROST_BOMB_AURA + 3);
    EXPECT_EQ(SPELL_FROST_BOMB_HASTE, SPELL_FROST_BOMB_AURA + 4);
}

TEST(EnchantFrostBombTest, OnlyFrostboltConeOfColdAndDeepFreezeSendWaves)
{
    EXPECT_TRUE(SendsWave(SPELL_FROSTBOLT));
    EXPECT_TRUE(SendsWave(SPELL_CONE_OF_COLD));
    EXPECT_TRUE(SendsWave(SPELL_DEEP_FREEZE));
    EXPECT_FALSE(SendsWave(30455));             // Ice Lance
    EXPECT_FALSE(SendsWave(44614));             // Frostfire Bolt
    EXPECT_FALSE(SendsWave(SPELL_FROST_BOMB));
    EXPECT_FALSE(SendsWave(SPELL_FROST_BOMB_WAVE));
}

TEST(EnchantFrostBombTest, OnlyDeepFreezeSendsAWaveWhenTheTargetIsImmune)
{
    EXPECT_TRUE(WaveDespiteMiss(SPELL_DEEP_FREEZE, true));
    EXPECT_FALSE(WaveDespiteMiss(SPELL_DEEP_FREEZE, false));
    EXPECT_FALSE(WaveDespiteMiss(SPELL_FROSTBOLT, true));
    EXPECT_FALSE(WaveDespiteMiss(SPELL_CONE_OF_COLD, true));
}

TEST(EnchantFrostBombTest, TheBombExplodesOnExpiryDispelAndDeathOnly)
{
    EXPECT_TRUE(Explodes(AURA_REMOVE_BY_EXPIRE));
    EXPECT_TRUE(Explodes(AURA_REMOVE_BY_ENEMY_SPELL));
    EXPECT_TRUE(Explodes(AURA_REMOVE_BY_DEATH));
    // A recast explodes the old bomb itself and removes it this way; evade, despawn and map leave do too.
    EXPECT_FALSE(Explodes(AURA_REMOVE_BY_DEFAULT));
    EXPECT_FALSE(Explodes(AURA_REMOVE_BY_CANCEL));
    EXPECT_FALSE(Explodes(AURA_REMOVE_NONE));
}

TEST(EnchantFrostBombTest, ABombCutsTheWaterElementalTenTimesAtMost)
{
    EXPECT_EQ(WATER_ELEMENTAL_CUT_MS * WATER_ELEMENTAL_MAX_CUTS, 10000);
    EXPECT_EQ(CutsLeft(0), 10);
    EXPECT_EQ(CutsLeft(7), 3);
    EXPECT_EQ(CutsLeft(10), 0);
    EXPECT_EQ(CutsLeft(12), 0);
    EXPECT_EQ(CutsLeft(-1), 10);
}
}
