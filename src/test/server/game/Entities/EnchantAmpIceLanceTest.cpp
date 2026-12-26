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
// Custom: classless enchants W2, Splintering Ice - pins the pure rules (EnchantAmpIceLance.h). No Player or world is
// needed.

#include "EnchantAmpIceLance.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAmpIceLanceTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(AmpIceLance::SPELL_AMP_ICE_LANCE_AURA,
              226980u + 10u * (ENCHANT_AMP_ICE_LANCE - ENCHANT_AMP_ICE_LANCE));
    EXPECT_EQ(AmpIceLance::SPELL_SPLINTER, AmpIceLance::SPELL_AMP_ICE_LANCE_AURA + 1u);
}

TEST(EnchantAmpIceLanceTest, OnlyIceLanceSplinters)
{
    EXPECT_TRUE(AmpIceLance::Splinters(30455));
    EXPECT_FALSE(AmpIceLance::Splinters(AmpIceLance::SPELL_SPLINTER)); // the copy never splinters
    EXPECT_FALSE(AmpIceLance::Splinters(116));                         // Frostbolt
    EXPECT_FALSE(AmpIceLance::Splinters(0));
}

TEST(EnchantAmpIceLanceTest, TheSplinterIsTripledOnlyOnAFrozenTarget)
{
    EXPECT_FLOAT_EQ(AmpIceLance::FrozenMultiplier(false, false, false), 1.0f);
    EXPECT_FLOAT_EQ(AmpIceLance::FrozenMultiplier(false, true, true), 1.0f);
    EXPECT_FLOAT_EQ(AmpIceLance::FrozenMultiplier(true, false, false), 3.0f);
    EXPECT_FLOAT_EQ(AmpIceLance::FrozenMultiplier(true, false, true), 3.0f);
    EXPECT_FLOAT_EQ(AmpIceLance::FrozenMultiplier(true, true, false), 3.0f);
    EXPECT_FLOAT_EQ(AmpIceLance::FrozenMultiplier(true, true, true), 4.0f);
}

TEST(EnchantAmpIceLanceTest, TheSplinterIsHalfTheLancesHitWithoutTheLancesOwnTriple)
{
    EXPECT_EQ(AmpIceLance::SplinterDamage(1000, 1.0f), 500);
    EXPECT_EQ(AmpIceLance::SplinterDamage(3000, 3.0f), 500);   // the Lance was tripled on a frozen target
    EXPECT_EQ(AmpIceLance::SplinterDamage(4000, 4.0f), 500);   // Glyph of Ice Lance
    EXPECT_EQ(AmpIceLance::SplinterDamage(1, 1.0f), 1);
    EXPECT_EQ(AmpIceLance::SplinterDamage(0, 1.0f), 0);
    EXPECT_EQ(AmpIceLance::SplinterDamage(-5, 3.0f), 0);
}

TEST(EnchantAmpIceLanceTest, TheSplinterDropsTheLanceTargetsTakenModifiers)
{
    EXPECT_EQ(AmpIceLance::SplinterDamage(1250, 1.0f, 1.25f), 500); // the Lance's target took 25% more
    EXPECT_EQ(AmpIceLance::SplinterDamage(3750, 3.0f, 1.25f), 500); // and was frozen
    EXPECT_EQ(AmpIceLance::SplinterDamage(500, 1.0f, 0.5f), 500);   // the Lance's target took half
    EXPECT_EQ(AmpIceLance::SplinterDamage(1000, 1.0f, 0.0f), 500);  // a factor of 0 counts as 1
}
}
