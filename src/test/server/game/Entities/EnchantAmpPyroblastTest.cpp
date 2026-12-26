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
// Custom: classless enchants W2, Spreading Flame - pins the pure rules (EnchantAmpPyroblast.h). No Player or world is
// needed.

#include "EnchantAmpPyroblast.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAmpPyroblastTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(AmpPyroblast::SPELL_AMP_PYROBLAST_AURA,
              226980u + 10u * (ENCHANT_AMP_PYROBLAST - ENCHANT_AMP_ICE_LANCE));
}

TEST(EnchantAmpPyroblastTest, OnlyPyroblastSpreads)
{
    EXPECT_TRUE(AmpPyroblast::Spreads(11366));
    EXPECT_FALSE(AmpPyroblast::Spreads(133));   // Fireball
    EXPECT_FALSE(AmpPyroblast::Spreads(0));
}

TEST(EnchantAmpPyroblastTest, AtMostTwoEnemiesGetTheBurn)
{
    EXPECT_EQ(AmpPyroblast::SpreadCount(0), 0u);
    EXPECT_EQ(AmpPyroblast::SpreadCount(1), 1u);
    EXPECT_EQ(AmpPyroblast::SpreadCount(2), 2u);
    EXPECT_EQ(AmpPyroblast::SpreadCount(7), 2u);
}
}
