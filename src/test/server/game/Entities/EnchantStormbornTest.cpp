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

// Custom: classless enchants W6, Stormborn - pins the pure rules (EnchantStormborn.h). No Player or world is needed.

#include "EnchantStormborn.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantStormbornTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(Stormborn::SPELL_STORMBORN_AURA,
              227350u + 20u * (ENCHANT_STORMBORN - ENCHANT_TEMPLAR_OF_FLAME));
}

TEST(EnchantStormbornTest, IdsAndClauses)
{
    EXPECT_EQ(Stormborn::SPELL_STORMBORN_COOLDOWN, Stormborn::SPELL_STORMBORN_AURA + 1);
    EXPECT_EQ(Stormborn::SPELL_STORMBORN_HASTE, Stormborn::SPELL_STORMBORN_AURA + 2);
    EXPECT_EQ(Stormborn::SPELL_RAGING_GALE, Stormborn::SPELL_STORMBORN_AURA + 3);
    EXPECT_EQ(Stormborn::SPELL_SHAMANISTIC_RAGE, 30823u);
    EXPECT_EQ(Stormborn::SPELL_MAELSTROM_WEAPON_BUFF, 53817u);
    EXPECT_EQ(Stormborn::CLAUSE_COOLDOWN, 1);
    EXPECT_EQ(Stormborn::CLAUSE_HASTE, 2);
    EXPECT_EQ(Stormborn::CLAUSE_CONE, 3);
    EXPECT_EQ(Stormborn::CLAUSE_SHIELD_CUT, 4);
    EXPECT_EQ(Stormborn::CLAUSE_MAELSTROM_CUT, 5);
    EXPECT_EQ(Stormborn::CLAUSE_MAELSTROM_DAMAGE, 6);
}

TEST(EnchantStormbornTest, TheConeIsFullUpToFiveTargetsThenFiveOverN)
{
    for (uint32 targets = 0; targets <= 5; ++targets)
        EXPECT_EQ(Stormborn::ConeTargetPct(targets), 100) << targets;
    EXPECT_EQ(Stormborn::ConeTargetPct(6), 83);
    EXPECT_EQ(Stormborn::ConeTargetPct(8), 62);
    EXPECT_EQ(Stormborn::ConeTargetPct(10), 50);
    EXPECT_EQ(Stormborn::ConeTargetPct(20), 25);
    // The total never grows past five targets' worth.
    for (uint32 targets = 6; targets <= 40; ++targets)
        EXPECT_LE(Stormborn::ConeTargetPct(targets) * int32(targets), 500) << targets;
    EXPECT_EQ(Stormborn::ScalePct(1000, Stormborn::ConeTargetPct(10)), 500);
    EXPECT_EQ(Stormborn::ScalePct(0, 100), 0);
    EXPECT_EQ(Stormborn::ScalePct(1000, 0), 0);
}

TEST(EnchantStormbornTest, MaelstromAddsTenPercentPerStackSpent)
{
    EXPECT_EQ(Stormborn::MaelstromBonusPct(0), 0);
    EXPECT_EQ(Stormborn::MaelstromBonusPct(1), 10);
    EXPECT_EQ(Stormborn::MaelstromBonusPct(5), 50);
    EXPECT_EQ(Stormborn::MaelstromBoosted(1000, 0), 1000);
    EXPECT_EQ(Stormborn::MaelstromBoosted(1000, 3), 1300);
    EXPECT_EQ(Stormborn::MaelstromBoosted(1000, 5), 1500);
    EXPECT_EQ(Stormborn::MaelstromBoosted(0, 5), 0);
}

TEST(EnchantStormbornTest, TheCutsAndTheirLimits)
{
    EXPECT_EQ(Stormborn::SHIELD_CUT_MS, 5000);
    EXPECT_EQ(Stormborn::MAELSTROM_CUT_MS, 3000);
    EXPECT_FALSE(Stormborn::MaelstromCastCuts(0));
    EXPECT_FALSE(Stormborn::MaelstromCastCuts(2));
    EXPECT_TRUE(Stormborn::MaelstromCastCuts(3));
    EXPECT_TRUE(Stormborn::MaelstromCastCuts(5));

    EXPECT_TRUE(Stormborn::ShieldCutReady(false, 0, 0));
    EXPECT_TRUE(Stormborn::ShieldCutReady(false, 0, 100));
    EXPECT_FALSE(Stormborn::ShieldCutReady(true, 10000, 10000));
    EXPECT_FALSE(Stormborn::ShieldCutReady(true, 10000, 14999));
    EXPECT_TRUE(Stormborn::ShieldCutReady(true, 10000, 15000));
    // The game clock wrapping past 2^32 ms.
    EXPECT_TRUE(Stormborn::ShieldCutReady(true, 0xFFFFF000u, 0x00001000u));
}
}
