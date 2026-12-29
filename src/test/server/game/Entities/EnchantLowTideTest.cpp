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

// Custom: classless enchants W9, Low Tide - pins the pure rules (EnchantLowTide.h). No Player or world is needed.

#include "EnchantLowTide.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantLowTideTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(LowTide::SPELL_LOW_TIDE_AURA, 227920u + 20u * (ENCHANT_LOW_TIDE - ENCHANT_ORACLE_OF_THE_ECLIPSE));
}

TEST(EnchantLowTideTest, TheClausesCountFromOne)
{
    EXPECT_EQ(LowTide::CLAUSE_CRIT, 1);
    EXPECT_EQ(LowTide::CLAUSE_SPREAD, 2);
    EXPECT_EQ(LowTide::CLAUSE_EXTENSION, 3);
}

TEST(EnchantLowTideTest, HealingWaveSpreadsAndARiptideTickExtends)
{
    using LowTide::CritEffect;
    using LowTide::EffectOf;
    EXPECT_EQ(EffectOf(LowTide::SPELL_HEALING_WAVE, false), CritEffect::Spread);
    EXPECT_EQ(EffectOf(LowTide::SPELL_RIPTIDE, true), CritEffect::Extend);
    // Riptide's direct heal is let through by the proc row's mask, but does nothing
    EXPECT_EQ(EffectOf(LowTide::SPELL_RIPTIDE, false), CritEffect::None);
    EXPECT_EQ(EffectOf(LowTide::SPELL_HEALING_WAVE, true), CritEffect::None);
    EXPECT_EQ(EffectOf(8004, false), CritEffect::None);
}

TEST(EnchantLowTideTest, RiptidesOwnHealOverTimeAlwaysCounts)
{
    using LowTide::CountsAsRiptideTarget;
    EXPECT_TRUE(CountsAsRiptideTarget(true, false, false));     // any Nature heal on a Riptide target
    EXPECT_TRUE(CountsAsRiptideTarget(true, false, true));
    EXPECT_TRUE(CountsAsRiptideTarget(false, true, true));      // a first or spread Riptide: its ticks
    EXPECT_FALSE(CountsAsRiptideTarget(false, true, false));    // but not its direct heal
    EXPECT_FALSE(CountsAsRiptideTarget(false, false, true));    // nor another heal over time
    EXPECT_FALSE(CountsAsRiptideTarget(false, false, false));
}
}
