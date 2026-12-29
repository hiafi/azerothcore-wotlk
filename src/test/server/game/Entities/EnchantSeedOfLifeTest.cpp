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

// Custom: classless enchants W9, Seed of Life - pins the pure rules (EnchantSeedOfLife.h). No Player or world is
// needed.

#include "EnchantAmpLavaLash.h"
#include "EnchantSeedOfLife.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"
#include <chrono>

namespace
{
using namespace MysticEnchants;

TEST(EnchantSeedOfLifeTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(SeedOfLife::SPELL_SEED_OF_LIFE_AURA,
              227920u + 20u * (ENCHANT_SEED_OF_LIFE - ENCHANT_ORACLE_OF_THE_ECLIPSE));
}

// Clauses count from 1, in the order of lib/mystic_enchants_w9/seed_of_life.py.
TEST(EnchantSeedOfLifeTest, TheClauseNumbers)
{
    EXPECT_EQ(SeedOfLife::CLAUSE_PLANT, 1);
    EXPECT_EQ(SeedOfLife::CLAUSE_BLOOM, 2);
}

TEST(EnchantSeedOfLifeTest, BloomHealsMorePerSeed)
{
    EXPECT_EQ(SeedOfLife::BloomHeal(1000, 1, 10), 1100);
    EXPECT_EQ(SeedOfLife::BloomHeal(1000, 8, 10), 1800);
    // No seeds, or no number on the aura: the heal stays.
    EXPECT_EQ(SeedOfLife::BloomHeal(1000, 0, 10), 1000);
    EXPECT_EQ(SeedOfLife::BloomHeal(1000, 8, 0), 1000);
    EXPECT_EQ(SeedOfLife::BloomHeal(0, 8, 10), 0);
    EXPECT_EQ(SeedOfLife::BloomHeal(2000000000, 8, 10), 0x7FFFFFFF);
}

TEST(EnchantSeedOfLifeTest, EachSeedTakesASecondOffBloom)
{
    EXPECT_EQ(SeedOfLife::CooldownCutMs(0, 1), 0u);
    EXPECT_EQ(SeedOfLife::CooldownCutMs(1, 1), 1000u);
    EXPECT_EQ(SeedOfLife::CooldownCutMs(8, 1), 8000u);
    EXPECT_EQ(SeedOfLife::CooldownCutMs(8, 0), 0u);
}

// Bloom and four jumps land inside one global cooldown: every cut waits with the same end in view, and each one applied
// moves the end closer. The next must still count as the same cooldown, or its seeds would be lost. A cut that Cooldown
// Haste's own correction overtakes counts too.
TEST(EnchantSeedOfLifeTest, QueuedCutsAddUp)
{
    using Clock = std::chrono::system_clock;
    Clock::time_point const start{};
    Clock::time_point const seen = start + std::chrono::seconds(90);
    Clock::time_point end = seen - std::chrono::seconds(15);    // Cooldown Haste's correction came first
    for (int i = 0; i < 5; ++i)
        if (AmpLavaLash::IsSameCooldown(seen, end))
            end -= std::chrono::milliseconds(SeedOfLife::CooldownCutMs(8, 1));

    EXPECT_EQ(end, start + std::chrono::seconds(90 - 15 - 40));
    // Bloom cast again meanwhile: a cut from before does not reach the new cooldown.
    EXPECT_FALSE(AmpLavaLash::IsSameCooldown(seen, start + std::chrono::seconds(20 + 90)));
}
}
