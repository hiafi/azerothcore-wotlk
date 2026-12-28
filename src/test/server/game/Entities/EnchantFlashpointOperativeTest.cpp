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

// Custom: classless enchants W5, Flashpoint Operative - pins the pure rules (EnchantFlashpointOperative.h). No Player
// or world is needed.

#include "EnchantFlashpointOperative.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantFlashpointOperativeTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(FlashpointOperative::SPELL_FLASHPOINT_OPERATIVE_AURA,
              227210u + 20u * (ENCHANT_FLASHPOINT_OPERATIVE - ENCHANT_ARCANE_GUNSLINGER));
    EXPECT_EQ(FlashpointOperative::SPELL_BURST_SHOT, 227231u);
    EXPECT_EQ(FlashpointOperative::SPELL_POWDER_BURN, 227232u);
    EXPECT_EQ(FlashpointOperative::SPELL_FLASHPOINT_HUNTER, 227233u);
    EXPECT_EQ(FlashpointOperative::SPELL_FLASHPOINT_MAGE, 227234u);
}

TEST(EnchantFlashpointOperativeTest, OnlyExplosiveShotAndAimedShotCastsFireABurstShot)
{
    EXPECT_TRUE(FlashpointOperative::FiresBurstShot(53301, false));
    EXPECT_TRUE(FlashpointOperative::FiresBurstShot(19434, false));
    // A triggered copy never fires one.
    EXPECT_FALSE(FlashpointOperative::FiresBurstShot(53301, true));
    EXPECT_FALSE(FlashpointOperative::FiresBurstShot(19434, true));
    // Arcane Shot (shares Explosive Shot's category), the Explosive Shot blast 53352, Steady Shot, Chimera Shot,
    // Auto Shot, Burst Shot itself and Pyroblast do not.
    for (uint32 other : { 3044u, 53352u, 56641u, 53209u, 75u, 227231u, 11366u, 0u })
        EXPECT_FALSE(FlashpointOperative::FiresBurstShot(other, false)) << other;
}

TEST(EnchantFlashpointOperativeTest, APyroblastSpendsAnyStacksWhenNotTriggered)
{
    EXPECT_FALSE(FlashpointOperative::SpendsPowderBurn(11366, false, 0));
    for (uint8 stacks = 1; stacks <= 5; ++stacks)
    {
        EXPECT_TRUE(FlashpointOperative::SpendsPowderBurn(11366, false, stacks)) << int(stacks);
        EXPECT_FALSE(FlashpointOperative::SpendsPowderBurn(11366, true, stacks)) << int(stacks);
    }
    // Fireball, Fire Blast, Living Bomb and the shots never spend them.
    for (uint32 other : { 133u, 2136u, 44457u, 53301u, 19434u, 0u })
        EXPECT_FALSE(FlashpointOperative::SpendsPowderBurn(other, false, 5)) << other;
}

TEST(EnchantFlashpointOperativeTest, EachStackRaisesThePyroblastByTen)
{
    EXPECT_EQ(FlashpointOperative::POWDER_BURN_MAX_STACKS, 5);
    EXPECT_EQ(FlashpointOperative::PyroblastBonusPct(0), 0);
    EXPECT_EQ(FlashpointOperative::PyroblastBonusPct(1), 10);
    EXPECT_EQ(FlashpointOperative::PyroblastBonusPct(3), 30);
    EXPECT_EQ(FlashpointOperative::PyroblastBonusPct(5), 50);
    EXPECT_EQ(FlashpointOperative::PyroblastBonusPct(9), 50);
}

TEST(EnchantFlashpointOperativeTest, TheRaiseIsRelativeAndNeverNegative)
{
    EXPECT_EQ(FlashpointOperative::Raised(1000, 50), 1500);
    EXPECT_EQ(FlashpointOperative::Raised(1000, 10), 1100);
    EXPECT_EQ(FlashpointOperative::Raised(999, 10), 1098);
    EXPECT_EQ(FlashpointOperative::Raised(1000, 0), 1000);
    EXPECT_EQ(FlashpointOperative::Raised(0, 50), 0);
    EXPECT_EQ(FlashpointOperative::Raised(-5, 50), 0);
}
}
