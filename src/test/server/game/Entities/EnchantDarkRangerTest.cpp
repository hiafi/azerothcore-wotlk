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

// Custom: classless enchants W5, Dark Ranger - pins the pure rules (EnchantDarkRanger.h). No Player or world is needed.

#include "EnchantDarkRanger.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantDarkRangerTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(DarkRanger::SPELL_DARK_RANGER_AURA,
              227210u + 20u * (ENCHANT_DARK_RANGER - ENCHANT_ARCANE_GUNSLINGER));
    EXPECT_EQ(DarkRanger::SPELL_SHADOW_ARROW, 227251u);
    EXPECT_EQ(DarkRanger::SPELL_BLOOD_ARROW, 227252u);
    EXPECT_EQ(DarkRanger::SPELL_SHADOW_ARTILLERY, 227253u);
    EXPECT_EQ(DarkRanger::SPELL_SHADOW_SHELLS, 227254u);
}

TEST(EnchantDarkRangerTest, EachTaughtSpellHasItsClause)
{
    EXPECT_EQ(DarkRanger::ClauseOfTaught(227251), DarkRanger::CLAUSE_SHADOW_ARROW);
    EXPECT_EQ(DarkRanger::ClauseOfTaught(227252), DarkRanger::CLAUSE_BLOOD_ARROW);
    EXPECT_EQ(DarkRanger::ClauseOfTaught(227253), DarkRanger::CLAUSE_ARTILLERY);
    // The originals, the enchant aura and the Shells are not taught spells of this enchant.
    for (uint32 other : { 172u, 689u, 227250u, 227254u, 0u })
        EXPECT_EQ(DarkRanger::ClauseOfTaught(other), 0) << other;
}

TEST(EnchantDarkRangerTest, AHunterShotIsTheHunterFamilyWithAShotBit)
{
    // Arcane Shot d0 0x800, Aimed Shot d0 0x20000, Chimera Shot d2 0x1, Steady Shot d2 0x20000000.
    EXPECT_TRUE(DarkRanger::IsHunterShot(9, 0x800, 0, 0));
    EXPECT_TRUE(DarkRanger::IsHunterShot(9, 0x20000, 0, 0));
    EXPECT_TRUE(DarkRanger::IsHunterShot(9, 0, 0, 0x1));
    EXPECT_TRUE(DarkRanger::IsHunterShot(9, 0, 0, 0x20000000));
    // Every HUNTER_SHOTS bit counts, so shots added to the mask later count too.
    EXPECT_TRUE(DarkRanger::IsHunterShot(9, HunterData::HUNTER_SHOTS_MASK_0, 0, 0));
    // The same bits in another family, Auto Shot's d0 0x1 and the pet bit d1 b28 are not hunter shots.
    EXPECT_FALSE(DarkRanger::IsHunterShot(5, 0x800, 0, 0));
    EXPECT_FALSE(DarkRanger::IsHunterShot(0, 0x20000, 0, 0x1));
    EXPECT_FALSE(DarkRanger::IsHunterShot(9, 0x1, 0, 0));
    EXPECT_FALSE(DarkRanger::IsHunterShot(9, 0, 0x10000000, 0));
    EXPECT_FALSE(DarkRanger::IsHunterShot(9, 0, 0, 0));
}

TEST(EnchantDarkRangerTest, HunterShotsAndBothArrowsGrantAShellWhenCast)
{
    EXPECT_TRUE(DarkRanger::GrantsShell(true, 3044, 3044, false));
    // The arrows by their own id (OriginalOf turns them into Corruption and Drain Life).
    EXPECT_TRUE(DarkRanger::GrantsShell(false, 227251, 172, false));
    EXPECT_TRUE(DarkRanger::GrantsShell(false, 227252, 689, false));
    // A triggered cast never does (a Wild Quiver shot, a ricochet), nor Artillery, Corruption or Drain Life.
    EXPECT_FALSE(DarkRanger::GrantsShell(true, 53254, 53254, true));
    EXPECT_FALSE(DarkRanger::GrantsShell(false, 227251, 172, true));
    for (uint32 other : { 227253u, 172u, 689u, 686u, 75u })
        EXPECT_FALSE(DarkRanger::GrantsShell(false, other, other, false)) << other;
}

TEST(EnchantDarkRangerTest, ExplosiveShotAndSerpentStingGrantAShellWhenCast)
{
    // Any rank or twin: the caller passes the first rank through OriginalOf (60053 -> 53301, 49001 -> 1978).
    EXPECT_TRUE(DarkRanger::GrantsShell(false, 60053, DarkRanger::SPELL_EXPLOSIVE_SHOT, false));
    EXPECT_TRUE(DarkRanger::GrantsShell(false, 53301, 53301, false));
    EXPECT_TRUE(DarkRanger::GrantsShell(false, 49001, DarkRanger::SPELL_SERPENT_STING, false));
    EXPECT_TRUE(DarkRanger::GrantsShell(false, 1978, 1978, false));
    // Not triggered (a Serpent Sting spread by another effect).
    EXPECT_FALSE(DarkRanger::GrantsShell(false, 53301, 53301, true));
    EXPECT_FALSE(DarkRanger::GrantsShell(false, 1978, 1978, true));
    // Volley and Glaive Toss stay out.
    for (uint32 other : { 1510u, 201600u })
        EXPECT_FALSE(DarkRanger::GrantsShell(false, other, other, false)) << other;
}

TEST(EnchantDarkRangerTest, ArtilleryNeedsThreeShells)
{
    EXPECT_FALSE(DarkRanger::CanLaunch(0));
    EXPECT_FALSE(DarkRanger::CanLaunch(1));
    EXPECT_FALSE(DarkRanger::CanLaunch(2));
    EXPECT_TRUE(DarkRanger::CanLaunch(3));
}

TEST(EnchantDarkRangerTest, EachEnemyPastTheFirstLowersEveryShare)
{
    // 1 / (1 + 25% per enemy past the first), in hundredths of a percent.
    EXPECT_EQ(DarkRanger::FalloffBasisPoints(0), 10000);
    EXPECT_EQ(DarkRanger::FalloffBasisPoints(1), 10000);
    EXPECT_EQ(DarkRanger::FalloffBasisPoints(2), 8000);
    EXPECT_EQ(DarkRanger::FalloffBasisPoints(3), 6666);
    EXPECT_EQ(DarkRanger::FalloffBasisPoints(5), 5000);
    EXPECT_EQ(DarkRanger::FalloffBasisPoints(10), 3076);

    EXPECT_EQ(DarkRanger::FalloffAmount(1000, 1), 1000);
    EXPECT_EQ(DarkRanger::FalloffAmount(1000, 2), 800);
    EXPECT_EQ(DarkRanger::FalloffAmount(1000, 5), 500);
    EXPECT_EQ(DarkRanger::FalloffAmount(0, 3), 0);
    EXPECT_EQ(DarkRanger::FalloffAmount(-5, 3), 0);

    // Each share falls, but the blast's total still grows with every enemy.
    int32 lastShare = DarkRanger::FalloffAmount(10000, 1);
    int32 lastTotal = lastShare;
    for (uint32 enemies = 2; enemies <= 20; ++enemies)
    {
        int32 const share = DarkRanger::FalloffAmount(10000, enemies);
        int32 const total = share * int32(enemies);
        EXPECT_LT(share, lastShare) << enemies;
        EXPECT_GT(total, lastTotal) << enemies;
        lastShare = share;
        lastTotal = total;
    }
}

TEST(EnchantDarkRangerTest, ArtilleryRestores35PercentOfBaseMana)
{
    EXPECT_EQ(DarkRanger::ManaRestore(1000), 350u);
    EXPECT_EQ(DarkRanger::ManaRestore(0), 0u);
    EXPECT_EQ(DarkRanger::ManaRestore(2953), 1033u);
}
}
