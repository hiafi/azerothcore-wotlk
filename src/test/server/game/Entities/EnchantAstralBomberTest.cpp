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

// Custom: classless enchants W2, Astral Bomber - pins the pure rules (EnchantAstralBomber.h). No Player or world is
// needed.

#include "EnchantAstralBomber.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAstralBomberTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(AstralBomber::SPELL_ASTRAL_BOMBER_AURA,
              226600u + 20u * (ENCHANT_ASTRAL_BOMBER - ENCHANT_ASTRAL_BOMBER));
}

TEST(EnchantAstralBomberTest, TheSpellsStayInTheBlock)
{
    for (uint32 spell : { AstralBomber::SPELL_ASTRAL_FLARE, AstralBomber::SPELL_ASTRAL_PLASMA,
                          AstralBomber::SPELL_ASTRAL_FLARE_CLEAVE, AstralBomber::SPELL_ASTRAL_BOMBER_LUNAR_AURA })
    {
        EXPECT_GT(spell, AstralBomber::SPELL_ASTRAL_BOMBER_AURA);
        EXPECT_LE(spell, AstralBomber::SPELL_ASTRAL_BOMBER_AURA + 19u);
    }
}

TEST(EnchantAstralBomberTest, OnlyFireballAndFireBlastEnterLunar)
{
    EXPECT_TRUE(AstralBomber::EntersLunar(133));        // Fireball
    EXPECT_TRUE(AstralBomber::EntersLunar(2136));       // Fire Blast
    EXPECT_FALSE(AstralBomber::EntersLunar(11366));     // Pyroblast
    EXPECT_FALSE(AstralBomber::EntersLunar(2948));      // Scorch
    EXPECT_FALSE(AstralBomber::EntersLunar(AstralBomber::SPELL_ASTRAL_FLARE));
    EXPECT_FALSE(AstralBomber::EntersLunar(AstralBomber::SPELL_ASTRAL_PLASMA));
}

TEST(EnchantAstralBomberTest, EachTaughtSpellNeedsItsOwnClause)
{
    EXPECT_EQ(AstralBomber::ClauseOfTaught(AstralBomber::SPELL_ASTRAL_FLARE), AstralBomber::CLAUSE_FLARE);
    EXPECT_EQ(AstralBomber::ClauseOfTaught(AstralBomber::SPELL_ASTRAL_PLASMA), AstralBomber::CLAUSE_PLASMA);
    EXPECT_EQ(AstralBomber::ClauseOfTaught(AstralBomber::SPELL_ASTRAL_FLARE_CLEAVE), 0);
    EXPECT_EQ(AstralBomber::ClauseOfTaught(2912), 0);
    EXPECT_NE(AstralBomber::CLAUSE_FLARE, AstralBomber::CLAUSE_PLASMA);
    EXPECT_NE(AstralBomber::CLAUSE_PLASMA, AstralBomber::CLAUSE_LUNAR);
}

TEST(EnchantAstralBomberTest, FuryOfEluneHalvesTheRunningCooldown)
{
    EXPECT_EQ(AstralBomber::FuryOfEluneCut(10000), 5000u);
    EXPECT_EQ(AstralBomber::FuryOfEluneCut(3001), 1500u);
    EXPECT_EQ(AstralBomber::FuryOfEluneCut(0), 0u);
}
}
