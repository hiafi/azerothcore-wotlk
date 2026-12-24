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

// Custom: classless enchants P1, Atonement - pins the pure rules (EnchantAtonement.h). No Player or world is needed.

#include "EnchantAtonement.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"
#include <array>

namespace
{
using namespace MysticEnchants;

TEST(EnchantAtonementTest, TheAurasStartTheirIdBlocks)
{
    EXPECT_EQ(Atonement::SPELL_ATONEMENT_AURA, 226220u + 20u * (ENCHANT_ATONEMENT - ENCHANT_PURE_SHADOW));
}

TEST(EnchantAtonementTest, OnlyTheThreeGraceBuffsLiftTheLimit)
{
    for (uint32 buff : { 200164u, 200165u, 47930u })
        EXPECT_TRUE(Atonement::IsGraceBuff(buff));

    // The talent ranks and another single-target priest aura (Devouring Plague's family) keep their rules.
    for (uint32 other : { 47516u, 47517u, 200163u, 2944u, 0u })
        EXPECT_FALSE(Atonement::IsGraceBuff(other));
}

TEST(EnchantAtonementTest, OnlySmiteHolyFireAndThePenanceBoltAtone)
{
    for (uint32 spell : { 585u, 14914u, 47666u })
        EXPECT_TRUE(Atonement::IsAtoningSpell(spell));

    // Penance's cast, its damage channel and its heal bolt, a creature's Holy Fire, the Atonement heal itself.
    for (uint32 other : { 47540u, 47758u, 47750u, 17140u, uint32(Atonement::SPELL_ATONEMENT_HEAL) })
        EXPECT_FALSE(Atonement::IsAtoningSpell(other));
}

TEST(EnchantAtonementTest, UpToFiveAlliesHealInFull)
{
    EXPECT_EQ(Atonement::HealPerAlly(1000, 50, 5, 0), 0u);
    for (uint32 allies = 1; allies <= 5; ++allies)
        EXPECT_EQ(Atonement::HealPerAlly(1000, 50, 5, allies), 500u);
}

TEST(EnchantAtonementTest, MoreAlliesShareTheHealOfFive)
{
    EXPECT_EQ(Atonement::HealPerAlly(1000, 50, 5, 6), 416u);
    EXPECT_EQ(Atonement::HealPerAlly(1000, 50, 5, 10), 250u);
    EXPECT_EQ(Atonement::HealPerAlly(1000, 50, 5, 20), 125u);
    EXPECT_EQ(Atonement::HealPerAlly(1000, 50, 5, 40), 62u);
    for (uint32 allies = 5; allies <= 40; ++allies)
        EXPECT_LE(Atonement::HealPerAlly(1000, 50, 5, allies) * allies, 2500u);
}

TEST(EnchantAtonementTest, TheShareHoldsAtTheEdges)
{
    EXPECT_EQ(Atonement::HealPerAlly(0, 50, 5, 3), 0u);
    EXPECT_EQ(Atonement::HealPerAlly(1, 50, 5, 1), 0u);
    EXPECT_EQ(Atonement::HealPerAlly(1000, 0, 5, 1), 0u);
    EXPECT_EQ(Atonement::HealPerAlly(1000, -50, 5, 1), 0u);
    EXPECT_EQ(Atonement::HealPerAlly(4000000000u, 50, 5, 40), 250000000u); // no 32 bit overflow
}

TEST(EnchantAtonementTest, TheUnslotKeepsTheGraceWithTheMostTimeLeft)
{
    EXPECT_EQ(Atonement::KeptGrace(std::array<int32, 1>{ 4000 }), 0u);
    EXPECT_EQ(Atonement::KeptGrace(std::array<int32, 3>{ 4000, 11000, 7000 }), 1u);
    EXPECT_EQ(Atonement::KeptGrace(std::array<int32, 3>{ 9000, 9000, 2000 }), 0u);
}
}
