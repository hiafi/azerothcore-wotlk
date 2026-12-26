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

// Custom: classless enchants W3, Elemental Destruction - pins the pure rules (EnchantElementalDestruction.h). No Player
// or world is needed.

#include "EnchantElementalDestruction.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantElementalDestructionTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(ElementalDestruction::SPELL_ELEMENTAL_DESTRUCTION_AURA,
              226740u + 20u * (ENCHANT_ELEMENTAL_DESTRUCTION - ENCHANT_ARCANE_THUNDER_SEER));
    EXPECT_EQ(ElementalDestruction::SPELL_ENERGY_BOLT, ElementalDestruction::SPELL_ELEMENTAL_DESTRUCTION_AURA + 1);
    EXPECT_EQ(ElementalDestruction::SPELL_ELEMENTAL_IMMOLATION,
              ElementalDestruction::SPELL_ELEMENTAL_DESTRUCTION_AURA + 2);
}

TEST(EnchantElementalDestructionTest, EachTaughtSpellNeedsItsOwnClause)
{
    EXPECT_EQ(ElementalDestruction::ClauseOfTaught(ElementalDestruction::SPELL_ENERGY_BOLT),
              ElementalDestruction::CLAUSE_ENERGY_BOLT);
    EXPECT_EQ(ElementalDestruction::ClauseOfTaught(ElementalDestruction::SPELL_ELEMENTAL_IMMOLATION),
              ElementalDestruction::CLAUSE_IMMOLATION);
    EXPECT_EQ(ElementalDestruction::ClauseOfTaught(ElementalDestruction::SPELL_LIGHTNING_BOLT), 0);
    EXPECT_EQ(ElementalDestruction::ClauseOfTaught(ElementalDestruction::SPELL_IMMOLATE), 0);
    EXPECT_EQ(ElementalDestruction::ClauseOfTaught(ElementalDestruction::SPELL_ELEMENTAL_DESTRUCTION_AURA), 0);
}

TEST(EnchantElementalDestructionTest, TheFinisherScalesByThePointsSpent)
{
    // 20% per point now and 20% over 15 s: one point's worth times the points.
    EXPECT_EQ(ElementalDestruction::FinisherAmount(100, 1), 100);
    EXPECT_EQ(ElementalDestruction::FinisherAmount(100, 3), 300);
    EXPECT_EQ(ElementalDestruction::FinisherAmount(100, 5), 500);
    EXPECT_EQ(ElementalDestruction::FinisherAmount(37, 4), 148);
}

TEST(EnchantElementalDestructionTest, ThePointsCountOneToFive)
{
    EXPECT_EQ(ElementalDestruction::FinisherAmount(100, 0), 100);   // no points (a GM aura): one point's worth
    EXPECT_EQ(ElementalDestruction::FinisherAmount(100, 6), 500);
    EXPECT_EQ(ElementalDestruction::FinisherAmount(100, 255), 500);
    EXPECT_EQ(ElementalDestruction::FinisherAmount(0, 5), 0);
}
}
