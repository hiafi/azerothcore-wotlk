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

// Custom: classless enchants W5, Marked for Judgement - pins the pure rules (EnchantMmRet.h). No Player or world is
// needed.

#include "EnchantMmRet.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantMmRetTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(MmRet::SPELL_MM_RET_AURA,
              227210u + 20u * (ENCHANT_MM_RET - ENCHANT_ARCANE_GUNSLINGER));
}

TEST(EnchantMmRetTest, TheSpellsAndClauses)
{
    EXPECT_EQ(MmRet::SPELL_AIMED_SHOT, 19434u);
    EXPECT_EQ(MmRet::SPELL_JUDGEMENT, 201060u);
    EXPECT_EQ(MmRet::CLAUSE_SEALS, 1);
    EXPECT_EQ(MmRet::CLAUSE_JUDGEMENT, 2);
}

TEST(EnchantMmRetTest, OneSealStackPerTwoMarkStacksSpentRoundedDown)
{
    EXPECT_EQ(MmRet::SealStacksForMarksSpent(0), 0);
    EXPECT_EQ(MmRet::SealStacksForMarksSpent(1), 0);
    EXPECT_EQ(MmRet::SealStacksForMarksSpent(2), 1);
    EXPECT_EQ(MmRet::SealStacksForMarksSpent(3), 1);
    EXPECT_EQ(MmRet::SealStacksForMarksSpent(4), 2);
    EXPECT_EQ(MmRet::SealStacksForMarksSpent(10), 5);   // one mark at its cap
    EXPECT_EQ(MmRet::SealStacksForMarksSpent(30), 15);  // three marks at their cap; AddSealStacks caps the seal at 10
}

TEST(EnchantMmRetTest, TheSealStacksNeverWrap)
{
    EXPECT_EQ(MmRet::SealStacksForMarksSpent(100000), 255);
}

TEST(EnchantMmRetTest, JudgementAddsTwoStacksToAMarkThatIsThere)
{
    EXPECT_EQ(MmRet::JudgementMarkGain(true), 2);
    EXPECT_EQ(MmRet::JudgementMarkGain(false), 0);
}
}
