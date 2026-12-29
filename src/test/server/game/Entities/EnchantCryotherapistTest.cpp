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

// Custom: classless enchants W8, Cryotherapist - pins the pure rules (EnchantCryotherapist.h). No Player or world is
// needed.

#include "EnchantAllyHeal.h"
#include "EnchantCryotherapist.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantCryotherapistTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(Cryotherapist::SPELL_CRYOTHERAPIST_AURA,
              227780u + 20u * (ENCHANT_CRYOTHERAPIST - ENCHANT_CAUTERIZING_FLAMES));
}

TEST(EnchantCryotherapistTest, TheClausesCountFromOne)
{
    EXPECT_EQ(Cryotherapist::CLAUSE_CRYOTHERAPY, 1);
    EXPECT_EQ(Cryotherapist::CLAUSE_ICY_PENANCE, 2);
}

TEST(EnchantCryotherapistTest, OnlyTheThreeSourcesHeal)
{
    EXPECT_EQ(Cryotherapist::ClauseOfDamage(116), Cryotherapist::CLAUSE_CRYOTHERAPY);
    EXPECT_EQ(Cryotherapist::ClauseOfDamage(30455), Cryotherapist::CLAUSE_CRYOTHERAPY);
    EXPECT_EQ(Cryotherapist::ClauseOfDamage(227802), Cryotherapist::CLAUSE_ICY_PENANCE);
    // Icy Penance's channel, Cone of Cold, Blizzard's tick, Penance's bolt, Cryotherapy itself, nothing.
    for (uint32 other : { 227801u, 120u, 42208u, 47666u, 227803u, 0u })
        EXPECT_EQ(Cryotherapist::ClauseOfDamage(other), 0) << other;
}

// Frostbolt, Ice Lance and an Icy Penance bolt inside one second on one ally: the cap holds each heal, the roll-over
// adds them up, and the ally gets all three.
TEST(EnchantCryotherapistTest, HitsInQuickSuccessionAreCappedOneByOneAndAddUp)
{
    using namespace AllyHeal;
    constexpr uint32 maxHealth = 1000;
    constexpr int32 ticks = 2;
    int32 perTick = 0;
    for (uint32 share : { 2000u, 100u, 600u })
        perTick = PerTick(AmountFor(share, 0, maxHealth, 45), Unpaid(perTick, ticks, 0), HotMode::RollOver, ticks);

    EXPECT_EQ(perTick * ticks, 450 + 100 + 450);
}

// A hit after every tick: the healing settles at one share per second and never grows past it.
TEST(EnchantCryotherapistTest, SteadyHitsNeverSnowball)
{
    using namespace AllyHeal;
    int32 perTick = 0;
    for (int hit = 0; hit < 50; ++hit)
    {
        perTick = PerTick(200, Unpaid(perTick, 2, 1), HotMode::RollOver, 2);
        EXPECT_LE(perTick, 200);
    }

    EXPECT_GE(perTick, 198);
}
}
