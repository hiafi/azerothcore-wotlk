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

// Custom: classless enchants W1, Consumed by Fire - pins the pure rules (EnchantConsumedByFire.h). No Player or world
// is needed.

#include "EnchantConsumedByFire.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantConsumedByFireTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(ConsumedByFire::SPELL_CONSUMED_BY_FIRE_AURA,
              226400u + 20u * (ENCHANT_CONSUMED_BY_FIRE - ENCHANT_MIDNIGHT_FLAMES));
}

TEST(EnchantConsumedByFireTest, EachClauseReadsOnlyItsSpell)
{
    using namespace ConsumedByFire;
    EXPECT_TRUE(TriggersBackdraft(348));
    EXPECT_FALSE(TriggersBackdraft(6353));
    EXPECT_FALSE(TriggersBackdraft(47249));     // "Copy of Immolate" shares the class bit
    EXPECT_TRUE(CountsTowardHotStreak(6353));
    EXPECT_FALSE(CountsTowardHotStreak(17924)); // an old rank
    EXPECT_TRUE(RollsKeep(6353));
    EXPECT_FALSE(RollsKeep(348));
    EXPECT_TRUE(RefreshesCorruption(11366));
    EXPECT_FALSE(RefreshesCorruption(133));
    EXPECT_TRUE(IsCorruption(172));
    EXPECT_FALSE(IsCorruption(47206));          // Atrocity shares Corruption's class bit
}

TEST(EnchantConsumedByFireTest, ABackdraftChargeIsKeptOnlyUnderTheBuffWithTheClauseOn)
{
    using namespace ConsumedByFire;
    EXPECT_TRUE(SpendsBackdraftCharge(false, false));
    EXPECT_TRUE(SpendsBackdraftCharge(false, true));
    EXPECT_TRUE(SpendsBackdraftCharge(true, false));
    EXPECT_FALSE(SpendsBackdraftCharge(true, true));
}

TEST(EnchantConsumedByFireTest, TheIdsAndClausesFollowTheDefinition)
{
    using namespace ConsumedByFire;
    EXPECT_EQ(SPELL_CONSUMED_BY_FIRE_HOT_STREAK_AURA, SPELL_CONSUMED_BY_FIRE_AURA + 1);
    EXPECT_EQ(SPELL_CONSUMED_BY_FIRE_KEEP_AURA, SPELL_CONSUMED_BY_FIRE_AURA + 2);
    EXPECT_EQ(SPELL_CONSUMED_BY_FIRE_KEEP, SPELL_CONSUMED_BY_FIRE_AURA + 3);
    EXPECT_EQ(CLAUSE_IMMOLATE_BACKDRAFT, 1);
    EXPECT_EQ(CLAUSE_HOT_STREAK, 2);
    EXPECT_EQ(CLAUSE_CORRUPTION, 3);
    EXPECT_EQ(CLAUSE_KEEP_BACKDRAFT, 4);
}
}
