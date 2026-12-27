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

// Custom: classless enchants W4, Fury of the Titans - pins the pure rules (EnchantFuryOfTheTitans.h). No Player or
// world is needed.

#include "EnchantFuryOfTheTitans.h"
#include "EnchantWarriorPoints.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;
using namespace MysticEnchants::FuryOfTheTitans;

constexpr uint32 FAMILY_WARRIOR = 4;
constexpr uint32 FAMILY_ROGUE = 8;

TEST(EnchantFuryOfTheTitansTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(FuryOfTheTitans::SPELL_FURY_OF_THE_TITANS_AURA,
              227030u + 20u * (ENCHANT_FURY_OF_THE_TITANS - ENCHANT_MASTER_OF_SHADOWS));
}

TEST(EnchantFuryOfTheTitansTest, TheSpellsAreInTheBlock)
{
    for (uint32 spellId : { uint32(SPELL_TITANIC_STRIKE), uint32(SPELL_TITANIC_STRIKE_OFF_HAND),
             uint32(SPELL_TITANIC_MOMENTUM), uint32(SPELL_TITANIC_MOMENTUM_PRESS) })
    {
        EXPECT_GT(spellId, uint32(SPELL_FURY_OF_THE_TITANS_AURA));
        EXPECT_LT(spellId, uint32(SPELL_FURY_OF_THE_TITANS_AURA) + 20u);
    }
}

TEST(EnchantFuryOfTheTitansTest, EachPointAddsTwentyPercentWeaponDamage)
{
    // 80% weapon damage plus 20% per point: 100, 120, 140, 160, 180.
    EXPECT_EQ(StrikePct(1), 100);
    EXPECT_EQ(StrikePct(3), 140);
    EXPECT_EQ(StrikePct(5), 180);

    // An 80% hit of 800 is 1,000 at 1 point and 1,800 at 5.
    EXPECT_EQ(StrikeAmount(800, 1), 1000);
    EXPECT_EQ(StrikeAmount(800, 2), 1200);
    EXPECT_EQ(StrikeAmount(800, 5), 1800);
}

TEST(EnchantFuryOfTheTitansTest, PointsAreOneToFive)
{
    EXPECT_EQ(StrikeAmount(800, 0), StrikeAmount(800, 1));
    EXPECT_EQ(StrikeAmount(800, 7), StrikeAmount(800, 5));
    EXPECT_EQ(StrikePct(0), 100);
    EXPECT_EQ(StrikePct(9), 180);
}

TEST(EnchantFuryOfTheTitansTest, TitanicStrikeIsNoBuilder)
{
    // Its own hit must never award the builder point (EnchantWarriorPoints.h).
    EXPECT_FALSE(WarriorPoints::IsBuilder(SPELL_TITANIC_STRIKE));
    EXPECT_FALSE(WarriorPoints::IsBuilder(SPELL_TITANIC_STRIKE_OFF_HAND));
}

TEST(EnchantFuryOfTheTitansTest, OnlyAnotherPressedWarriorStrikeSpendsAStack)
{
    constexpr uint32 MORTAL_STRIKE = 12294;
    EXPECT_TRUE(SpendsStack(FAMILY_WARRIOR, false, true, MORTAL_STRIKE));
    EXPECT_FALSE(SpendsStack(FAMILY_WARRIOR, true, true, MORTAL_STRIKE));       // triggered
    EXPECT_FALSE(SpendsStack(FAMILY_WARRIOR, false, false, 1719));              // Recklessness: not direct
    EXPECT_FALSE(SpendsStack(FAMILY_ROGUE, false, true, 1752));                 // Sinister Strike: not warrior
    EXPECT_FALSE(SpendsStack(FAMILY_WARRIOR, false, true, SPELL_TITANIC_STRIKE));
    EXPECT_FALSE(SpendsStack(FAMILY_WARRIOR, false, true, SPELL_TITANIC_STRIKE_OFF_HAND));
}

TEST(EnchantFuryOfTheTitansTest, OnlyAnotherDirectAbilityEndsThePress)
{
    EXPECT_TRUE(EndsPress(FAMILY_WARRIOR, false, true));       // Mortal Strike, Titanic Strike
    EXPECT_FALSE(EndsPress(FAMILY_WARRIOR, false, false));     // a shout, a stance, Recklessness
    EXPECT_FALSE(EndsPress(FAMILY_WARRIOR, true, true));       // Execute's 20647, a Rampage strike
    EXPECT_FALSE(EndsPress(FAMILY_ROGUE, false, true));
}

TEST(EnchantFuryOfTheTitansTest, ThePressCoversItsOwnHitsAndItsDamageSpells)
{
    // Execute 5308 (d0 0x20000000) and its damage 20647 (the same bit plus the d2 b3 group).
    EXPECT_TRUE(IsPressHit(FAMILY_WARRIOR, 20647, 0x20000000, 0, 0x8, 5308, 0x20000000, 0, 0));
    // Whirlwind 1680 and its off hand 44949 (d1 0x4).
    EXPECT_TRUE(IsPressHit(FAMILY_WARRIOR, 44949, 0, 0x4, 0x8, 1680, 0, 0x4, 0x8));
    EXPECT_TRUE(IsPressHit(FAMILY_WARRIOR, 1680, 0, 0x4, 0x8, 1680, 0, 0x4, 0x8));
    // Rampage 204630 and a strike 204631 (d2 0x4).
    EXPECT_TRUE(IsPressHit(FAMILY_WARRIOR, 204631, 0, 0, 0x4, 204630, 0, 0, 0x4));
    // Heroic Leap's landing 204401 and the button 204400 (d2 0x1).
    EXPECT_TRUE(IsPressHit(FAMILY_WARRIOR, 204401, 0, 0, 0x1, 204400, 0, 0, 0x1));
}

TEST(EnchantFuryOfTheTitansTest, TheGroupBitAndUnflaggedSharesAreNoPressHit)
{
    // Mortal Strike pressed; Slam shares only the d2 b3 group.
    EXPECT_FALSE(IsPressHit(FAMILY_WARRIOR, 1464, 0x200000, 0, 0x8, 12294, 0x2000000, 0, 0x8));
    // Deep Wounds 204497 and Sweeping Strikes' copy 204494 carry no class bit.
    EXPECT_FALSE(IsPressHit(FAMILY_WARRIOR, 204497, 0, 0, 0, 12294, 0x2000000, 0, 0x8));
    EXPECT_FALSE(IsPressHit(FAMILY_WARRIOR, 204494, 0, 0, 0, 12294, 0x2000000, 0, 0x8));
    // Titanic Strike's strikes never take the 15%, and nothing without a press does.
    EXPECT_FALSE(IsPressHit(FAMILY_WARRIOR, SPELL_TITANIC_STRIKE_OFF_HAND, 0, 0, 0x100000, SPELL_TITANIC_STRIKE, 0,
        0, 0x100000));
    EXPECT_FALSE(IsPressHit(FAMILY_WARRIOR, 12294, 0x2000000, 0, 0x8, 0, 0, 0, 0));
    // Another family's spell with the same bits.
    EXPECT_FALSE(IsPressHit(FAMILY_ROGUE, 12294, 0x2000000, 0, 0x8, 12294, 0x2000000, 0, 0x8));
}

TEST(EnchantFuryOfTheTitansTest, OnlyThePressingCastsHitIsStackPaid)
{
    EXPECT_TRUE(IsStackPaidHit(78, 78));            // Heroic Strike spent the stack: its hit gives no builder point
    EXPECT_TRUE(IsStackPaidHit(12294, 12294));
    EXPECT_FALSE(IsStackPaidHit(12294, 1464));      // a Slam after a Mortal Strike press
    EXPECT_FALSE(IsStackPaidHit(0, 78));            // no press: the builder point as usual
}

TEST(EnchantFuryOfTheTitansTest, ThePressDealsFifteenPercentMore)
{
    EXPECT_EQ(MomentumAmount(1000), 1150);
    EXPECT_EQ(MomentumAmount(0), 0);
    EXPECT_EQ(MOMENTUM_STACKS, 3);
}
}
