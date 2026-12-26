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

// Custom: classless enchants W2, Verdant Convergence - pins the pure rules (EnchantVerdantConvergence.h). No Player or
// world is needed.

#include "EnchantVerdantConvergence.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;
using namespace MysticEnchants::VerdantConvergence;

TEST(EnchantVerdantConvergenceTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(VerdantConvergence::SPELL_VERDANT_CONVERGENCE_AURA,
              226600u + 20u * (ENCHANT_VERDANT_CONVERGENCE - ENCHANT_ASTRAL_BOMBER));
    EXPECT_EQ(SPELL_DAWN, SPELL_VERDANT_CONVERGENCE_AURA + 4u);
}

TEST(EnchantVerdantConvergenceTest, ALunarOwesOneDawnPerFourSeconds)
{
    EXPECT_EQ(DawnsDue(0, 0), 0);
    EXPECT_EQ(DawnsDue(3999, 0), 0);
    EXPECT_EQ(DawnsDue(4000, 0), 1);
    EXPECT_EQ(DawnsDue(8000, 1), 1);
    EXPECT_EQ(DawnsDue(12000, 2), 1);
    // a 15 s Lunar gives three: nothing more after 12 s
    EXPECT_EQ(DawnsDue(14999, 3), 0);
}

TEST(EnchantVerdantConvergenceTest, ALateLookGrantsWhatWasMissed)
{
    // the enchant slotted 9 s into a Lunar: two at once, then the third at 12 s
    EXPECT_EQ(DawnsDue(9000, 0), 2);
    EXPECT_EQ(DawnsDue(12000, 2), 1);
    // never a negative count
    EXPECT_EQ(DawnsDue(4000, 3), 0);
}

TEST(EnchantVerdantConvergenceTest, ChargesStopAtThree)
{
    EXPECT_EQ(DawnChargesAfter(0, 1), 1);
    EXPECT_EQ(DawnChargesAfter(2, 1), 3);
    EXPECT_EQ(DawnChargesAfter(3, 1), 3);
    EXPECT_EQ(DawnChargesAfter(1, 5), 3);
    EXPECT_EQ(DAWN_MAX, 3);
}

TEST(EnchantVerdantConvergenceTest, ElapsedReadsTheAurasDurations)
{
    EXPECT_EQ(ElapsedMs(15000, 15000), 0u);
    EXPECT_EQ(ElapsedMs(15000, 11000), 4000u);
    EXPECT_EQ(ElapsedMs(15000, 0), 15000u);
    // a permanent aura, or a remaining time out of range, counts as just begun
    EXPECT_EQ(ElapsedMs(-1, -1), 0u);
    EXPECT_EQ(ElapsedMs(15000, 16000), 0u);
    EXPECT_EQ(ElapsedMs(15000, -5), 0u);
}

TEST(EnchantVerdantConvergenceTest, TheClausesAndTheSplash)
{
    EXPECT_EQ(CLAUSE_SOLAR, 1);
    EXPECT_EQ(CLAUSE_SUNBURST, 2);
    EXPECT_EQ(CLAUSE_DAWN, 3);
    EXPECT_EQ(SPLASH_TARGETS, 4u);
    EXPECT_EQ(DAWN_INTERVAL_MS, 4000u);
}
}
